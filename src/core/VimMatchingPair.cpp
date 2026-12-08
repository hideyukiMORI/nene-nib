#include "VimMatchingPair.hpp"

#include "LineNumber.hpp"
#include "MatchPairs.hpp"
#include "VimPairScan.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>

namespace nenenib::core
{
namespace
{
constexpr char no_character = '\0';
constexpr unsigned char continuation_mask = 0xC0;
constexpr unsigned char continuation_bits = 0x80;
constexpr std::size_t one_byte = 1;
constexpr std::size_t literal_span = 2;
constexpr std::size_t escaped_literal_span = 3;
// 走査が本文から 1 回に写すバイト数（#2194 のレビュー m2）。
constexpr std::size_t chunk_bytes = 4096;

[[nodiscard]] bool continues(char byte) noexcept
{
    return (static_cast<unsigned char>(byte) & continuation_mask) == continuation_bits;
}

// 行の中の index のバイト（行の内容の終わりから先は NUL）。index が持っている塊の外なら、index を
// 含む chunk_bytes 刻みの塊を本文から写し直す（行の全体は写さない・#2194 のレビュー m2）。
[[nodiscard]] char scan_byte(const TextBuffer &text, VimPairScan &scan, std::size_t index)
{
    if (index >= scan.length)
    {
        return no_character;
    }
    if (index < scan.chunk_begin || index >= scan.chunk_begin + scan.chunk.size())
    {
        const std::size_t begin = index - index % chunk_bytes;
        const std::size_t end = std::min(scan.length, begin + chunk_bytes);
        scan.chunk = text.text_range(Offset{scan.start + begin}, Offset{scan.start + end});
        scan.chunk_begin = begin;
        ++scan.reads;
        scan.widest = std::max(scan.widest, end - begin);
    }
    return scan.chunk[index - scan.chunk_begin];
}

// index の前に続く `\` の数（Vim の check_prevcol の数え方）。
[[nodiscard]] std::size_t backslashes_before(const TextBuffer &text, VimPairScan &scan,
                                             std::size_t index)
{
    std::size_t count = 0;
    while (index > count && scan_byte(text, scan, index - count - 1) == '\\')
    {
        ++count;
    }
    return count;
}

[[nodiscard]] bool odd_backslashes(const TextBuffer &text, VimPairScan &scan, std::size_t index)
{
    return backslashes_before(text, scan, index) % 2 == 1;
}

// 行の `"` が偶数個か（Vim の do_quotes）。`'"'` と `\` の次の文字は数えない。0 個も偶数。走査が
// `"` に着いたときに 1 回だけ数える（着かなければ行を読まない）。
[[nodiscard]] bool even_quotes(const TextBuffer &text, VimPairScan &scan)
{
    if (scan.quotes.has_value())
    {
        return scan.quotes.value();
    }
    std::size_t quotes = 0;
    for (std::size_t index = 0; index < scan.length; ++index)
    {
        const char byte = scan_byte(text, scan, index);
        const bool quoted = index > 0 && scan_byte(text, scan, index - 1) == '\'' &&
                            scan_byte(text, scan, index + one_byte) == '\'';
        quotes += static_cast<std::size_t>(byte == '"' && !quoted);
        index += static_cast<std::size_t>(byte == '\\' && index + one_byte < scan.length);
    }
    scan.quotes = quotes % 2 == 0;
    return scan.quotes.value();
}

// 走査を line の行へ移す。後ろ向きなら行の内容の終わり、前向きなら行頭に立つ。引用符の内側と
// 入れ子の数と写した回数は持ち越す。
void entered_line(const TextBuffer &text, VimPairScan &scan, LineNumber line, bool backwards)
{
    scan.line = line;
    scan.start = text.line_start(line).value;
    scan.length = text.line_end(line).value - scan.start;
    scan.chunk.clear();
    scan.chunk_begin = 0;
    scan.index = backwards ? scan.length : 0;
    scan.quotes = std::nullopt;
}

[[nodiscard]] VimPairScan scan_at(const TextBuffer &text, LineNumber line, bool backwards)
{
    VimPairScan scan{line, 0, 0, std::string{}, 0, 0, std::nullopt, false, 0, 0, 0};
    entered_line(text, scan, line, backwards);
    return scan;
}

// 行の中の index から右の最初の括弧の桁。行末を越えた桁は最後の文字から探す。
[[nodiscard]] std::optional<std::size_t> first_bracket(const TextBuffer &text, VimPairScan &scan,
                                                       std::size_t index)
{
    std::size_t at = index >= scan.length && index > 0 ? scan.length - one_byte : index;
    for (; at < scan.length; ++at)
    {
        if (bracket_of(scan_byte(text, scan, at)).has_value())
        {
            return at;
        }
    }
    return std::nullopt;
}

// 走査の今の位置の本文のバイト位置。
[[nodiscard]] std::size_t offset_of(const VimPairScan &scan) noexcept
{
    return scan.start + scan.index;
}

// 1 文字戻る。本文の先頭か窓の始まりなら false。前の行へ渡ったら行の内容の終わりに立つ。
[[nodiscard]] bool stepped_back(const TextBuffer &text, VimPairScan &scan, std::size_t begin)
{
    if (offset_of(scan) <= begin)
    {
        return false;
    }
    if (scan.index > 0)
    {
        --scan.index;
        while (scan.index > 0 && continues(scan_byte(text, scan, scan.index)))
        {
            --scan.index;
        }
        return true;
    }
    if (scan.line.value <= 1 || text.line_end(LineNumber{scan.line.value - 1}).value < begin)
    {
        return false;
    }
    entered_line(text, scan, LineNumber{scan.line.value - 1}, true);
    return true;
}

// 1 文字進む。本文の末尾か窓の終わりなら false。行の内容の終わりから次の行の行頭へ渡る。
[[nodiscard]] bool stepped_forward(const TextBuffer &text, VimPairScan &scan, std::size_t end)
{
    if (scan.index < scan.length)
    {
        ++scan.index;
        while (scan.index < scan.length && continues(scan_byte(text, scan, scan.index)))
        {
            ++scan.index;
        }
        return offset_of(scan) < end;
    }
    if (scan.line.value >= text.line_count() ||
        text.line_start(LineNumber{scan.line.value + 1}).value >= end)
    {
        return false;
    }
    entered_line(text, scan, LineNumber{scan.line.value + 1}, false);
    return true;
}

// 後ろ向きの走査が `'` に着いたとき、`'x'` `'\x'` の文字を飛ばした桁。
[[nodiscard]] std::size_t skipped_literal_back(const TextBuffer &text, VimPairScan &scan,
                                               std::size_t index)
{
    if (index >= literal_span && scan_byte(text, scan, index - literal_span) == '\'')
    {
        return index - literal_span;
    }
    const bool escaped = index >= escaped_literal_span &&
                         scan_byte(text, scan, index - literal_span) == '\\' &&
                         scan_byte(text, scan, index - escaped_literal_span) == '\'';
    return escaped ? index - escaped_literal_span : index;
}

// `'x'` `'\x'` の文字を飛ばした桁（Vim の findmatchlimit の `'` の分岐）。
[[nodiscard]] std::size_t skipped_literal(const TextBuffer &text, VimPairScan &scan, bool backwards)
{
    const std::size_t index = scan.index;
    if (backwards)
    {
        return skipped_literal_back(text, scan, index);
    }
    if (scan_byte(text, scan, index + one_byte) == '\\' &&
        scan_byte(text, scan, index + literal_span) != no_character &&
        scan_byte(text, scan, index + escaped_literal_span) == '\'')
    {
        return index + escaped_literal_span;
    }
    const bool literal = scan_byte(text, scan, index + one_byte) != no_character &&
                         scan_byte(text, scan, index + literal_span) == '\'';
    return literal ? index + literal_span : index;
}

// 引用符と文字の印の扱い。括弧として数えない文字なら true（走査を続ける）。
[[nodiscard]] bool passed_quoting(const TextBuffer &text, VimPairScan &scan, bool backwards)
{
    if (scan.index >= scan.length)
    {
        // 行末に `\` が無ければ引用符の内側を閉じる。
        scan.inside =
            scan.inside && scan.index > 0 && scan_byte(text, scan, scan.index - 1) == '\\';
        return true;
    }
    const char byte = scan_byte(text, scan, scan.index);
    if (byte == '"')
    {
        const bool counts = even_quotes(text, scan) && !odd_backslashes(text, scan, scan.index);
        scan.inside = scan.inside != counts;
        return true;
    }
    if (byte == '\'')
    {
        scan.index = skipped_literal(text, scan, backwards);
        return true;
    }
    return scan.inside;
}

// 本文の位置 at が除く区間のどれかの中か。区間は昇順で重ならない。
[[nodiscard]] bool skipped_at(std::span<const OffsetRange> skipped, std::size_t at)
{
    const auto after = std::ranges::upper_bound(skipped, at, {}, [](const OffsetRange &range)
                                                { return range.begin.value; });
    return after != skipped.begin() && at < std::prev(after)->end.value;
}

// 走査の向き・`\` の付いた括弧を数えるか・窓・除く区間（scanned_match の引数を 1 つにまとめる）。
using ScanBounds = std::tuple<bool, bool, OffsetRange, std::span<const OffsetRange>>;

// 括弧を数える。相手が見つかれば true。除く区間の中の括弧は数えない（ADR 0164 の決定 3）。
[[nodiscard]] bool counted(const TextBuffer &text, VimPairScan &scan, const BracketPair &pair,
                           const ScanBounds &bounds)
{
    const auto &[backwards, escaped, window, skipped] = bounds;
    const char byte = scan_byte(text, scan, scan.index);
    if ((byte != pair.first && byte != pair.second) ||
        odd_backslashes(text, scan, scan.index) != escaped || skipped_at(skipped, offset_of(scan)))
    {
        return false;
    }
    if (byte == pair.first)
    {
        ++scan.depth;
        return false;
    }
    if (scan.depth == 0)
    {
        return true;
    }
    --scan.depth;
    return false;
}

// scan の位置から 1 文字ずつ歩いて、pair の相手を入れ子を数えて探す（Vim の findmatchlimit の
// 歩き）。始めの位置の文字は数えない。
[[nodiscard]] std::optional<Offset> scanned_match(const TextBuffer &text, VimPairScan &scan,
                                                  const BracketPair &pair, const ScanBounds &bounds)
{
    const auto &[backwards, escaped, window, skipped] = bounds;
    while (backwards ? stepped_back(text, scan, window.begin.value)
                     : stepped_forward(text, scan, window.end.value))
    {
        if (!passed_quoting(text, scan, backwards) && counted(text, scan, pair, bounds))
        {
            return Offset{offset_of(scan)};
        }
    }
    return std::nullopt;
}

// unmatched_open_before の走査の本体。答えと、走査の終わりの状態（写した回数と大きさ）。
using OpenScan = std::pair<std::optional<Offset>, VimPairScan>;
[[nodiscard]] OpenScan unmatched_open_scan(const TextBuffer &text, Offset at, char open)
{
    const LineNumber line = text.position_of(at).line;
    VimPairScan scan = scan_at(text, line, false);
    const auto pair = bracket_of(open);
    if (!pair.has_value() || !bracket_opens(open) || at.value > text.size_bytes())
    {
        return {std::nullopt, std::move(scan)};
    }
    scan.index = at.value - scan.start;
    // 閉じから後ろへ探す形（始まり, 相手）= （閉じ, 開き）。探す括弧は `\` の付かないものだけ。
    const BracketPair backward{pair.value().second, open};
    auto found = scanned_match(
        text, scan, backward,
        ScanBounds{true, false, OffsetRange{Offset{0}, Offset{text.size_bytes()}}, {}});
    return {found, std::move(scan)};
}
} // namespace

std::optional<Offset> vim_matching_pair(const TextBuffer &text, Offset caret)
{
    const LineNumber line = text.position_of(caret).line;
    VimPairScan scan = scan_at(text, line, false);
    const auto found = first_bracket(text, scan, caret.value - scan.start);
    if (!found.has_value())
    {
        return std::nullopt;
    }
    return matched_bracket(text, Offset{scan.start + found.value()},
                           OffsetRange{Offset{0}, Offset{text.size_bytes()}}, {});
}

std::optional<Offset> matched_bracket(const TextBuffer &text, Offset bracket, OffsetRange window,
                                      std::span<const OffsetRange> skipped)
{
    if (bracket.value < window.begin.value || bracket.value >= window.end.value ||
        bracket.value >= text.size_bytes())
    {
        return std::nullopt;
    }
    const LineNumber line = text.position_of(bracket).line;
    VimPairScan scan = scan_at(text, line, false);
    scan.index = bracket.value - scan.start;
    const auto found = bracket_of(scan_byte(text, scan, scan.index));
    if (!found.has_value())
    {
        return std::nullopt;
    }
    const BracketPair pair = found.value();
    const bool backwards = !bracket_opens(pair.first);
    const bool escaped = odd_backslashes(text, scan, scan.index);
    return scanned_match(text, scan, pair, ScanBounds{backwards, escaped, window, skipped});
}

std::optional<Offset> unmatched_open_before(const TextBuffer &text, Offset at, char open)
{
    return unmatched_open_scan(text, at, open).first;
}

PairScanReads unmatched_open_reads(const TextBuffer &text, Offset at, char open)
{
    const VimPairScan scan = unmatched_open_scan(text, at, open).second;
    return {scan.reads, scan.widest};
}
} // namespace nenenib::core
