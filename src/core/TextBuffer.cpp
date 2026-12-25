#include "TextBuffer.hpp"

#include "AddChunk.hpp"
#include "LineLengths.hpp"
#include "Utf8.hpp"
#include "VirtualColumnIndex.hpp"
#include "VirtualColumnsFailure.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
constexpr char carriage_return = '\r';
constexpr char line_feed = '\n';
// add の chunk の大きさ（ADR 0044 の決定 2 / 7）。これより大きい 1 回の挿入はその 1 本だけの chunk
// になる。
constexpr std::size_t chunk_bytes = std::size_t{64} * 1024U;

using Chunks = std::vector<std::shared_ptr<AddChunk>>;

// UTF-8 の継続 byte（10xxxxxx）でない byte はコードポイントの先頭。
[[nodiscard]] constexpr bool starts_code_point(char byte) noexcept
{
    constexpr unsigned char mask = 0xC0U;
    constexpr unsigned char continuation = 0x80U;
    return (static_cast<unsigned char>(byte) & mask) != continuation;
}

// 本文の半開範囲と各 piece の非空の交差だけを、その呼び出し中に読む（Issue #338）。
// offset / length は piece 内の位置。借用を保存せず、本文外の end で容量も取らない。
// pieces は begin を含む piece から始まる列の尾（TextBuffer::pieces_from）で、piece の本文の中の
// 位置は累積の prefix_bytes から読む（0 番目から足さない・ADR 0183 の決定 3）。
template <typename Visitor>
void visit_text_range(std::span<const Piece> pieces, Offset begin, Offset end, Visitor &&visitor)
{
    if (begin.value >= end.value)
    {
        return;
    }
    for (const auto &piece : pieces)
    {
        const std::size_t absolute = piece.prefix_bytes;
        if (absolute >= end.value)
        {
            break;
        }
        const std::size_t from = std::max(absolute, begin.value);
        const std::size_t to = std::min(absolute + piece.length, end.value);
        if (from < to && !visitor(piece, from - absolute, to - from))
        {
            return;
        }
    }
}

// 末尾の chunk をその場で伸ばせるか（ADR 0044 の決定 2）。bytes.size() が自分の知る長さと違えば
// 別の値が先に伸ばしたしるしで、上書きせず新しい chunk を始める。確保した容量は超えない。
[[nodiscard]] bool extends_in_place(const Chunks &chunks, std::size_t fill,
                                    std::size_t length) noexcept
{
    return !chunks.empty() && chunks.back()->bytes.size() == fill && fill <= chunk_bytes &&
           length <= chunk_bytes - fill;
}

// 列の末尾に piece を置き、手前までのバイト数と改行の数を直前の piece の累積から埋める。列を作る
// 道（構築・collect・挿入）はどれもここを通り、累積を埋めるのはこの 1 か所だけ（ADR 0183 の決定
// 2）。列を作る周がそのまま累積を埋めるので、合計のための周も累積のための周も回さない。
void placed(std::vector<Piece> &out, Piece piece)
{
    piece.prefix_bytes = 0;
    piece.prefix_newlines = 0;
    if (!out.empty())
    {
        const Piece &last = out.back();
        piece.prefix_bytes = last.prefix_bytes + last.length;
        piece.prefix_newlines = last.prefix_newlines + (last.newline_end - last.newline_begin);
    }
    out.push_back(piece);
}

// 末尾の add piece に続く入力は piece を増やさずに伸ばす。連続した入力で列が膨らまない。
// 続くのは同じ chunk の中だけで、chunk が変われば新しい piece になる（ADR 0044 の決定 3）。
// 伸ばすのは末尾の piece なので、後ろの累積は無い。
void append_insertion(std::vector<Piece> &out, Piece piece)
{
    const bool continues = !out.empty() && out.back().source == PieceSource::add &&
                           out.back().chunk == piece.chunk &&
                           out.back().start.value + out.back().length == piece.start.value;
    if (!continues)
    {
        placed(out, piece);
        return;
    }
    // 同じ chunk の索引で窓が隣り合うので、窓の端を進めるだけで済む（ADR 0047 の決定 4）。
    Piece &last = out.back();
    last.length += piece.length;
    last.newline_end = piece.newline_end;
}

// 合計は最後の piece の累積と自分の分で読む（合計のための周を回さない・ADR 0183 の決定 2）。
[[nodiscard]] std::size_t total_length(const std::vector<Piece> &pieces) noexcept
{
    return pieces.empty() ? 0 : pieces.back().prefix_bytes + pieces.back().length;
}

[[nodiscard]] std::size_t total_newlines(const std::vector<Piece> &pieces) noexcept
{
    if (pieces.empty())
    {
        return 0;
    }
    const Piece &last = pieces.back();
    return last.prefix_newlines + (last.newline_end - last.newline_begin);
}
} // namespace

// 入力を add に書き、それを指す piece を返す。add の複製は起きない（ADR 0044 の決定 2）。
Piece TextBuffer::appended(Chunks &chunks, std::size_t &fill, std::string_view text)
{
    if (!extends_in_place(chunks, fill, text.size()))
    {
        auto chunk = std::make_shared<AddChunk>();
        chunk->bytes.reserve(std::max(chunk_bytes, text.size()));
        chunks.push_back(std::move(chunk));
        fill = 0;
    }
    // 索引は bytes と同じ先端の条件でだけ伸びるので、いつも bytes の '\n' と一致する（ADR 0047 の
    // 決定 1）。
    AddChunk &chunk = *chunks.back();
    const std::size_t start = fill;
    const std::size_t first = chunk.newlines.size();
    chunk.bytes.append(text);
    chunk.newlines.append(text);
    fill += text.size();
    const std::size_t last = chunk.newlines.size();
    return Piece{
        PieceSource::add, chunks.size() - 1, Offset{start}, text.size(), first, last, 0, 0};
}

// add は空の列で始まり、最初の挿入が 1 本目の chunk を作る（ADR 0044）。
TextBuffer::TextBuffer(Buffer original, Index original_newlines, Columns columns,
                       std::vector<Piece> pieces, LineEnding ending)
    : original_(std::move(original)), original_newlines_(std::move(original_newlines)),
      columns_(std::move(columns)), column_rebuilds_(0), add_fill_(0),
      pieces_(std::make_shared<const std::vector<Piece>>(std::move(pieces))),
      size_bytes_(total_length(*pieces_)), newline_count_(total_newlines(*pieces_)), ending_(ending)
{
}

TextBuffer TextBuffer::empty()
{
    return TextBuffer(std::make_shared<const std::string>(),
                      std::make_shared<const NewlineIndex>(NewlineIndex::empty()), nullptr,
                      std::vector<Piece>{}, LineEnding::crlf);
}

std::expected<TextBuffer, TextFailure> TextBuffer::from_utf8(std::string_view text)
{
    std::string owned(text);
    const auto validated = validate_utf8(owned);
    if (!validated)
    {
        return std::unexpected(validated.error());
    }
    return from_validated_utf8(std::move(owned));
}

std::expected<TextBuffer, TextFailure> TextBuffer::from_utf8(std::string_view text,
                                                             LineEnding ending)
{
    auto buffer = from_utf8(text);
    if (buffer)
    {
        buffer.value().ending_ = ending;
    }
    return buffer;
}

std::expected<TextBuffer, TextFailure> TextBuffer::from_utf8(DetectedText text)
{
    switch (text.encoding_)
    {
    case TextEncoding::utf8:
        break;
    case TextEncoding::utf8_bom:
        // BOM は列から消さず、最初の piece の開始を BOM の後ろへずらす（1 GiB の memmove をしない・
        // ADR 0159 の決定 8）。
        return from_validated_utf8(std::move(text.bytes_), byte_order_mark().size());
    case TextEncoding::utf16_le:
    case TextEncoding::utf16_be:
        // DetectedText が判定のときに UTF-8 へ写して BOM を外してある（ADR 0149 の決定 2）。
        break;
    case TextEncoding::shift_jis:
        return std::unexpected(TextFailure::invalid_utf8);
    }
    return from_validated_utf8(std::move(text.bytes_));
}

TextBuffer TextBuffer::from_validated_utf8(std::string text, std::size_t skip)
{
    auto original = std::make_shared<const std::string>(std::move(text));
    // original の索引はここでだけ作り、以後の値はこれを共有する（ADR 0047 / 0080）。索引は skip
    // を含む original の全体の bit のまま（ADR 0121）。
    auto newlines = std::make_shared<const NewlineIndex>(NewlineIndex::from_text(*original));
    const std::size_t start = std::min(skip, original->size());
    std::vector<Piece> pieces;
    if (original->size() > start)
    {
        placed(pieces, Piece{PieceSource::original, 0, Offset{start}, original->size() - start,
                             newlines->count_before(start), newlines->size(), 0, 0});
    }
    // 改行の形はここで 1 度だけ判別する。以後は本文が持ち回り、開く経路は自分で判別しない
    // （ADR 0036 の決定 1 / ADR 0010 の決定 4）。
    const LineEnding ending = detect_line_ending(std::string_view(*original).substr(start));
    // 仮想桁の索引は要る文書だけが with_virtual_columns で持つ（ADR 0140 の決定 4）。
    return TextBuffer(std::move(original), std::move(newlines), nullptr, std::move(pieces), ending);
}

std::string_view TextBuffer::view_of(const Piece &piece) const noexcept
{
    return std::string_view(buffer_of(piece)).substr(piece.start.value, piece.length);
}

// piece が指すバッファ。add は piece の chunk の 1 本で、piece は chunk を跨がない（ADR 0044 の決定
// 4）。
const std::string &TextBuffer::buffer_of(const Piece &piece) const noexcept
{
    switch (piece.source)
    {
    case PieceSource::original:
        return *original_;
    case PieceSource::add:
        return add_.at(piece.chunk)->bytes;
    }
    std::unreachable();
}

const NewlineIndex &TextBuffer::index_of(const Piece &piece) const noexcept
{
    switch (piece.source)
    {
    case PieceSource::original:
        return *original_newlines_;
    case PieceSource::add:
        return add_.at(piece.chunk)->newlines;
    }
    std::unreachable();
}

// 切った側の窓はsource全体のbit索引で求める。本文は読まない（ADR 0121）。
Piece TextBuffer::clipped(const Piece &piece, std::size_t from, std::size_t length) const
{
    if (from == 0 && length == piece.length)
    {
        return piece;
    }
    const auto &index = index_of(piece);
    const std::size_t begin = piece.start.value + from;
    return Piece{piece.source,
                 piece.chunk,
                 Offset{begin},
                 length,
                 index.count_before(begin),
                 index.count_before(begin + length),
                 0,
                 0};
}

// at を含む piece の番号（手前までのバイト数が at 以下の最後の piece）。at が本文の末尾なら最後の
// piece、列が空なら 0。位置 → piece を引く唯一の口（ADR 0183 の決定 3）。piece は空でないので
// 累積は狭義に増える。比較は ceil(log2 P) 回で、P が 1 なら 0 回・2〜4 なら 1〜2 回。
std::size_t TextBuffer::piece_at(std::size_t at) const noexcept
{
    const auto &pieces = *pieces_;
    // 0 番目の累積は 0 で at 以下なので、答えはいつも [low, low + count) の中にある。
    std::size_t low = 0;
    std::size_t count = pieces.size();
    while (count > 1)
    {
        const std::size_t half = count / 2;
        if (pieces[low + half].prefix_bytes <= at)
        {
            low += half;
        }
        count -= half;
    }
    return low;
}

// index 番目（0 始まり）の改行を含む piece の番号（手前までの改行の数が index 以下の最後の
// piece）。呼ぶ側は index < newline_count_ を守る。行 → piece を引く唯一の口（ADR 0183 の決定 3）。
// 後ろの piece の累積は index を越えるので、改行を持たない piece には止まらない。
std::size_t TextBuffer::piece_of_newline(std::size_t index) const noexcept
{
    const auto &pieces = *pieces_;
    std::size_t low = 0;
    std::size_t count = pieces.size();
    while (count > 1)
    {
        const std::size_t half = count / 2;
        if (pieces[low + half].prefix_newlines <= index)
        {
            low += half;
        }
        count -= half;
    }
    return low;
}

// at を含む piece から始まる列の尾。範囲を歩く道（visit_text_range）はここから始める。
std::span<const Piece> TextBuffer::pieces_from(std::size_t at) const noexcept
{
    return std::span<const Piece>(*pieces_).subspan(piece_at(at));
}

void TextBuffer::collect(std::vector<Piece> &out, std::size_t from, std::size_t to) const
{
    visit_text_range(pieces_from(from), Offset{from}, Offset{to},
                     [this, &out](const Piece &piece, std::size_t offset, std::size_t length)
                     {
                         placed(out, clipped(piece, offset, length));
                         return true;
                     });
}

TextBuffer TextBuffer::replaced(Offset begin, Offset end, std::string_view text) const
{
    // 範囲は本文の中へ丸める（insert / erase が丸めていたのと同じ規則・#191）。
    const std::size_t from = std::min(begin.value, size_bytes_);
    const std::size_t to = std::clamp(end.value, from, size_bytes_);
    auto add = add_;
    std::size_t fill = add_fill_;
    std::vector<Piece> next;
    next.reserve(pieces_->size() + 2);
    collect(next, 0, from);
    if (!text.empty())
    {
        append_insertion(next, appended(add, fill, text));
    }
    collect(next, to, size_bytes_);
    // 編集はバイト列を変えても改行の形は変えない（ARC-009 / ADR 0036 の決定 1）。
    TextBuffer result(original_, original_newlines_, columns_, std::move(next), ending_);
    result.add_ = std::move(add);
    result.add_fill_ = fill;
    result.tab_stop_ = tab_stop_;
    // 索引を持つ本文だけが、触れた塊を作り直して後ろの塊を要約から足す（ADR 0140 の決定 4）。
    if (columns_ != nullptr)
    {
        result.columns_ = std::make_shared<const VirtualColumnIndex>(
            columns_->replaced(result, Offset{from}, Offset{to}, text));
        result.column_rebuilds_ = result.columns_->rebuilt_chunks();
    }
    return result;
}

TextBuffer TextBuffer::with_virtual_columns() const
{
    TextBuffer result = *this;
    result.column_rebuilds_ = 0;
    if (columns_ == nullptr)
    {
        result.columns_ =
            std::make_shared<const VirtualColumnIndex>(VirtualColumnIndex::from_text(result));
        result.column_rebuilds_ = result.columns_->rebuilt_chunks();
    }
    return result;
}

bool TextBuffer::has_virtual_columns() const noexcept
{
    return columns_ != nullptr;
}

std::expected<std::reference_wrapper<const VirtualColumnIndex>, VirtualColumnsFailure>
TextBuffer::virtual_columns() const &
{
    if (columns_ == nullptr)
    {
        return std::unexpected(VirtualColumnsFailure::not_held);
    }
    return std::cref(*columns_);
}

std::size_t TextBuffer::rebuilt_column_chunks() const noexcept
{
    return column_rebuilds_;
}

TextBuffer TextBuffer::insert(Offset at, std::string_view text) const
{
    return replaced(at, at, text);
}

TextBuffer TextBuffer::erase(Offset begin, Offset end) const
{
    return replaced(begin, end, std::string_view{});
}

LineEnding TextBuffer::line_ending() const noexcept
{
    return ending_;
}

TextBuffer TextBuffer::with_line_ending(LineEnding ending) const
{
    TextBuffer next(*this);
    next.ending_ = ending;
    return next;
}

TabStop TextBuffer::tab_stop() const noexcept
{
    return tab_stop_;
}

TextBuffer TextBuffer::with_tab_stop(TabStop stop) const
{
    TextBuffer next(*this);
    if (stop == tab_stop_)
    {
        return next;
    }
    next.tab_stop_ = stop;
    if (columns_ == nullptr)
    {
        return next;
    }
    next.columns_ = nullptr;
    return next.with_virtual_columns();
}

std::size_t TextBuffer::size_bytes() const noexcept
{
    return size_bytes_;
}

std::size_t TextBuffer::line_count() const noexcept
{
    return newline_count_ + 1;
}

std::size_t TextBuffer::final_line_break_bytes() const noexcept
{
    if (size_bytes_ == 0 || byte_at(Offset{size_bytes_ - 1}) != line_feed)
    {
        return 0;
    }
    const bool crlf = ending_ == LineEnding::crlf && size_bytes_ >= 2 &&
                      byte_at(Offset{size_bytes_ - 2}) == carriage_return;
    return crlf ? 2 : 1;
}

std::size_t TextBuffer::piece_count() const noexcept
{
    return pieces_->size();
}

// piece の窓の要約を本文の順に畳む。piece をまたぐ行は前の tail と後の head を足す（Issue #553）。
std::size_t TextBuffer::longest_line_bytes() const noexcept
{
    LineLengths lengths{};
    for (const auto &piece : *pieces_)
    {
        lengths = joined(
            lengths, index_of(piece).lengths(piece.start.value, piece.start.value + piece.length));
    }
    return longest_of(lengths);
}

std::vector<std::string_view> TextBuffer::segments() const &
{
    std::vector<std::string_view> result;
    result.reserve(pieces_->size());
    for (const auto &piece : *pieces_)
    {
        result.push_back(view_of(piece));
    }
    return result;
}

std::string TextBuffer::text_range(Offset begin, Offset end) const
{
    std::string result;
    visit_text_range(pieces_from(begin.value), begin, end,
                     [this, &result](const Piece &piece, std::size_t offset, std::size_t length)
                     {
                         result.append(view_of(piece).substr(offset, length));
                         return true;
                     });
    return result;
}

char TextBuffer::byte_at(Offset at) const noexcept
{
    char result = '\0';
    bool found = false;
    visit_text_range(pieces_from(at.value), at, Offset{at.value + 1},
                     [this, &result, &found](const Piece &piece, std::size_t offset, std::size_t)
                     {
                         result = view_of(piece)[offset];
                         found = true;
                         return true;
                     });
    // 唯一の caller は 0 <= stop-1 < size_bytes_ を満たす。範囲外の代替文字は返さない。
    if (!found)
    {
        std::unreachable();
    }
    return result;
}

std::string TextBuffer::text() const
{
    return text_range(Offset{0}, Offset{size_bytes_});
}

// 行 → piece を引いてから、その piece の窓で改行の索引を引く（ADR 0183 の決定 3・ADR 0047）。
std::size_t TextBuffer::newline_offset(std::size_t index) const noexcept
{
    if (index >= newline_count_)
    {
        return size_bytes_;
    }
    const Piece &piece = (*pieces_)[piece_of_newline(index)];
    const Offset entry = index_of(piece).at(piece.newline_begin + (index - piece.prefix_newlines));
    return piece.prefix_bytes + (entry.value - piece.start.value);
}

// at の手前の改行の数。本文の外の at は末尾として読む（末尾の piece の窓の全部）。
std::size_t TextBuffer::newlines_before(std::size_t at) const noexcept
{
    if (pieces_->empty())
    {
        return 0;
    }
    const std::size_t clamped = std::min(at, size_bytes_);
    const Piece &piece = (*pieces_)[piece_at(clamped)];
    return piece.prefix_newlines +
           index_of(piece).count_before(piece.start.value + (clamped - piece.prefix_bytes)) -
           piece.newline_begin;
}

Offset TextBuffer::line_start(LineNumber line) const noexcept
{
    if (line.value <= 1)
    {
        return Offset{0};
    }
    return Offset{std::min(newline_offset(line.value - 2) + 1, size_bytes_)};
}

Offset TextBuffer::line_terminator_end(LineNumber line) const noexcept
{
    if (line.value > newline_count_)
    {
        return Offset{size_bytes_};
    }
    // 行は 1 始まり。0 は line_start と同じく行 1 として読む（#971）。
    return Offset{newline_offset(std::max<std::size_t>(line.value, 1) - 1) + 1};
}

Offset TextBuffer::line_end(LineNumber line) const noexcept
{
    const std::size_t start = line_start(line).value;
    // 行は 1 始まり。0 は line_start と同じく行 1 として読む（本文の終わりを返さない・#971）。
    const std::size_t number = std::max<std::size_t>(line.value, 1);
    std::size_t stop = number > newline_count_ ? size_bytes_ : newline_offset(number - 1);
    // CRLF の '\r' は行の内容ではない。表示もキャレットもここで止める（ADR 0009 の決定 8）。
    // LF の本文では '\r' は 1 文字なので外さない。この 1 つの分岐が改行の模型の正本で、
    // line_terminator_end / line_text / position_of / offset_of はこれに従う（ADR 0036 の決定 2）。
    if (ending_ == LineEnding::crlf && stop > start && byte_at(Offset{stop - 1}) == carriage_return)
    {
        --stop;
    }
    return Offset{stop};
}

std::string TextBuffer::line_text(LineNumber line) const
{
    return text_range(line_start(line), line_end(line));
}

TextPosition TextBuffer::position_of(Offset at) const
{
    return position_read(at).first;
}

LineNumber TextBuffer::line_containing(Offset at) const noexcept
{
    return LineNumber{newlines_before(std::min(at.value, size_bytes_)) + 1};
}

Offset TextBuffer::offset_of(const TextPosition &position) const
{
    return offset_read(position).first;
}

std::pair<TextPosition, std::size_t> TextBuffer::position_read(Offset at) const
{
    const std::size_t clamped = std::min(at.value, size_bytes_);
    const LineNumber line{newlines_before(clamped) + 1};
    const Offset start = line_start(line);
    // 索引の序数はコードポイントの先頭で数える。途中の位置は先頭の byte を数える歩きに任せる。
    if (columns_ != nullptr &&
        (clamped == size_bytes_ || starts_code_point(byte_at(Offset{clamped}))))
    {
        const auto cursor = columns_->cursor_at(*this, Offset{clamped});
        return {TextPosition{line, Column{cursor.code_point + 1}}, cursor.copied};
    }
    std::size_t code_points = 0;
    // 非継続 byte の個数は任意の byte 分割で加法的。途中 offset / piece も丸めない。
    visit_text_range(
        pieces_from(start.value), start, Offset{clamped},
        [this, &code_points](const Piece &piece, std::size_t offset, std::size_t length)
        {
            code_points += code_point_count(view_of(piece).substr(offset, length));
            return true;
        });
    return {TextPosition{line, Column{code_points + 1}}, clamped - start.value};
}

std::pair<Offset, std::size_t> TextBuffer::offset_read(const TextPosition &position) const
{
    const Offset start = line_start(position.line);
    if (position.column.value <= 1)
    {
        return {start, 0};
    }
    if (columns_ != nullptr)
    {
        return columns_->reached_code_point(*this, position.line, position.column.value - 1);
    }
    std::size_t remaining = position.column.value - 1;
    std::size_t consumed = 0;
    visit_text_range(
        pieces_from(start.value), start, line_end(position.line),
        [this, &remaining, &consumed](const Piece &piece, std::size_t offset, std::size_t length)
        {
            const auto slice = view_of(piece).substr(offset, length);
            std::size_t byte = 0;
            if (consumed != 0 && !is_boundary(slice, Offset{0}))
            {
                byte = next_code_point(slice, Offset{0}).value;
            }
            while (remaining > 0 && byte < slice.size())
            {
                byte = next_code_point(slice, Offset{byte}).value;
                --remaining;
            }
            consumed += byte;
            return remaining > 0 || byte == slice.size();
        });
    return {Offset{start.value + consumed}, consumed};
}
} // namespace nenenib::core
