// Vim の `:[range]sor[t][!] [b][f][i][n][o][r][u][x] [/{pattern}/]`（#2435・Vim の ex_sort）。
// 比べの鍵は行ごとに 1 回だけ作り（パターンの当たり・数の読み）、行の番号の列を鍵と元の位置で
// 並べる（同じ鍵の行は元の順・Vim の sort_compare の最後の比べ）。`std::stable_sort` は core の外へ
// シンボルを出すので使わず、元の位置を副キーにした std::ranges::sort で安定にする（ARC-003）。
// 本文は範囲の行を 1 回だけ組み直した 1 つの置き換え（undo 1 単位）で、マークは行の番号に残る
// （Vim は行を足してから消すので mark_adjust を呼ばない・`u` で落とした行だけを直す）。
#include "VimStepDetail.hpp"

#include "Column.hpp"
#include "EditBoundary.hpp"
#include "ExLinesRequest.hpp"
#include "ExSortKey.hpp"
#include "ExSortOptions.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "TextPosition.hpp"
#include "VimCaret.hpp"
#include "VimChange.hpp"
#include "VimChangeMark.hpp"
#include "VimLineMarks.hpp"
#include "VimMarkEdits.hpp"
#include "VimMarkPosition.hpp"
#include "VimMoveTo.hpp"
#include "VimNoEffect.hpp"
#include "VimPattern.hpp"
#include "VimPatternCase.hpp"
#include "VimRepeatFailure.hpp"
#include "VimReplaceRange.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchNotice.hpp"
#include "VimSearchNoticeKind.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
using detail::ex_landing_column;
using detail::ex_lines_resolved;
using detail::ex_noticed;
using detail::ex_rested;
using detail::ExLineSpan;

// 'report' の既定（Vim の p_report）。これを超える行数のときだけ報せる。
constexpr std::size_t report_lines = 2;

// 比べる区間（行の頭からのバイト・半開・Vim の start_col_nr と end_col_nr）。
using KeySpan = std::pair<std::size_t, std::size_t>;
// 整数の鍵（数があるか・値）。数の無い行は数のある行より前（Vim の is_number）。
using IntegerKey = std::pair<bool, std::int64_t>;

[[nodiscard]] VimSearchNotice notice_of(VimSearchNoticeKind kind)
{
    return VimSearchNotice{kind, std::string{}, std::nullopt};
}

// 比べる 1 バイト。Vim の行は NUL を NL で持つので NUL は NL として比べ、`i` は ASCII の大文字
// だけを小文字に畳む（Windows の Vim の STRICMP・実測 ex-sort-i-folds-ascii-only）。
[[nodiscard]] unsigned char compared_byte(char letter, bool ignore_case) noexcept
{
    auto byte = static_cast<unsigned char>(letter);
    if (byte == 0)
    {
        byte = '\n';
    }
    if (ignore_case && byte >= 'A' && byte <= 'Z')
    {
        byte = static_cast<unsigned char>(byte - 'A' + 'a');
    }
    return byte;
}

// Vim の string_compare（STRCMP か STRICMP・符号なしのバイトの辞書順）。
[[nodiscard]] int compared_text(std::string_view left, std::string_view right,
                                bool ignore_case) noexcept
{
    const std::size_t common = std::min(left.size(), right.size());
    for (std::size_t at = 0; at < common; ++at)
    {
        const unsigned char first = compared_byte(left[at], ignore_case);
        const unsigned char second = compared_byte(right[at], ignore_case);
        if (first != second)
        {
            return first < second ? -1 : 1;
        }
    }
    if (left.size() == right.size())
    {
        return 0;
    }
    return left.size() < right.size() ? -1 : 1;
}

// 行の比べる区間（Vim の ex_sort）。パターンが無ければ行の全体、当たれば `r` は当たりそのもの・
// ほかは当たりの後ろ、当たらなければ空。
[[nodiscard]] KeySpan key_span(std::string_view line, const std::optional<VimPattern> &pattern,
                               bool on_match)
{
    if (!pattern.has_value())
    {
        return KeySpan{0, line.size()};
    }
    const auto match = pattern.value().matched(line, 0);
    if (!match.has_value())
    {
        return KeySpan{0, 0};
    }
    const VimPatternMatch &found = match.value();
    return on_match ? KeySpan{found.begin, std::max(found.begin, found.end)}
                    : KeySpan{found.end, line.size()};
}

[[nodiscard]] bool is_decimal(char letter) noexcept
{
    return letter >= '0' && letter <= '9';
}

[[nodiscard]] std::optional<unsigned> hex_value(char letter) noexcept
{
    if (is_decimal(letter))
    {
        return static_cast<unsigned>(letter - '0');
    }
    constexpr unsigned ten = 10;
    if (letter >= 'a' && letter <= 'f')
    {
        return static_cast<unsigned>(letter - 'a') + ten;
    }
    if (letter >= 'A' && letter <= 'F')
    {
        return static_cast<unsigned>(letter - 'A') + ten;
    }
    return std::nullopt;
}

// 数の基数（`n` `o` は 10 進の字から探し始め、`o` は 8 進で読む）。
[[nodiscard]] unsigned base_of(ExSortKey key) noexcept
{
    constexpr unsigned binary = 2;
    constexpr unsigned octal = 8;
    constexpr unsigned decimal = 10;
    constexpr unsigned hexadecimal = 16;
    switch (key)
    {
    case ExSortKey::binary:
        return binary;
    case ExSortKey::octal:
        return octal;
    case ExSortKey::hexadecimal:
        return hexadecimal;
    case ExSortKey::text:
    case ExSortKey::decimal:
    case ExSortKey::floating:
        break;
    }
    return decimal;
}

// 数の始まりの字か（Vim の skiptodigit・skiptohex・skiptobin）。
[[nodiscard]] bool starts_number(char letter, ExSortKey key) noexcept
{
    switch (key)
    {
    case ExSortKey::hexadecimal:
        return hex_value(letter).has_value();
    case ExSortKey::binary:
        return letter == '0' || letter == '1';
    case ExSortKey::text:
    case ExSortKey::decimal:
    case ExSortKey::octal:
    case ExSortKey::floating:
        break;
    }
    return is_decimal(letter);
}

// `0x` `0b` の頭を飛ばした数字の列（Vim の vim_str2nr: 頭の後ろに数字があるときだけ）。
[[nodiscard]] std::string_view without_prefix(std::string_view digits, ExSortKey key) noexcept
{
    constexpr std::size_t prefixed = 3;
    if (digits.size() < prefixed || digits[0] != '0')
    {
        return digits;
    }
    const char mark = digits[1];
    if (key == ExSortKey::hexadecimal && (mark == 'x' || mark == 'X') &&
        hex_value(digits[2]).has_value())
    {
        return digits.substr(2);
    }
    if (key == ExSortKey::binary && (mark == 'b' || mark == 'B') &&
        (digits[2] == '0' || digits[2] == '1'))
    {
        return digits.substr(2);
    }
    return digits;
}

// 符号の無い値を数字の列から読む。int64 を超えたら上限に飽和する（Vim の vim_str2nr は
// UVARNUM_MAX に飽和し、最後に VARNUM_MAX と VARNUM_MIN に寄せる・答えは同じ）。
[[nodiscard]] std::uint64_t magnitude_of(std::string_view digits, unsigned base) noexcept
{
    constexpr std::uint64_t ceiling = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t value = 0;
    for (const char letter : digits)
    {
        const auto digit = hex_value(letter);
        if (!digit.has_value() || digit.value() >= base)
        {
            break;
        }
        value = value > (ceiling - digit.value()) / base ? ceiling : value * base + digit.value();
    }
    return value;
}

// `n` `x` `o` `b` の鍵（Vim の ex_sort と vim_str2nr）。数の始まりの字の直前の `-` は負の数。
[[nodiscard]] IntegerKey integer_key(std::string_view text, ExSortKey key) noexcept
{
    std::size_t at = 0;
    while (at < text.size() && !starts_number(text[at], key))
    {
        ++at;
    }
    // 数字の無い行でも、行の終わりが `-` なら Vim は 1 字戻って `-` から読むので「数 0 の行」になる
    // （`x-` は数の無い行より後ろ・#2436 のレビュー 1）。
    if (at == text.size())
    {
        return IntegerKey{text.ends_with('-'), 0};
    }
    const bool negative = at > 0 && text[at - 1] == '-';
    const std::uint64_t magnitude =
        magnitude_of(without_prefix(text.substr(at), key), base_of(key));
    constexpr auto most = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    if (negative)
    {
        return IntegerKey{true, magnitude > most ? std::numeric_limits<std::int64_t>::min()
                                                 : -static_cast<std::int64_t>(magnitude)};
    }
    return IntegerKey{true, static_cast<std::int64_t>(std::min(magnitude, most))};
}

[[nodiscard]] bool is_c_space(char letter) noexcept
{
    // NUL は Vim のメモリでは NL なので、strtod は空白として飛ばす（#2436 のレビュー）。
    return letter == ' ' || letter == '\t' || letter == '\n' || letter == '\v' || letter == '\f' ||
           letter == '\r' || letter == '\0';
}

[[nodiscard]] std::string_view skipped_blanks(std::string_view text) noexcept
{
    std::size_t at = 0;
    while (at < text.size() && (text[at] == ' ' || text[at] == '\t'))
    {
        ++at;
    }
    return text.substr(at);
}

// from_chars が範囲の外と答えた数の向き（桁あふれなら true）。指数があればその符号、無ければ
// 整数の部分に 0 でない数字があるか。
[[nodiscard]] bool overflows(std::string_view number, bool hex) noexcept
{
    const char exponent = hex ? 'p' : 'e';
    for (std::size_t at = 0; at + 1 < number.size(); ++at)
    {
        if (compared_byte(number[at], true) == static_cast<unsigned char>(exponent))
        {
            return number[at + 1] != '-';
        }
    }
    for (const char letter : number)
    {
        if (letter == '.' || !hex_value(letter).has_value())
        {
            return false;
        }
        if (letter != '0')
        {
            return true;
        }
    }
    return false;
}

// C の strtod の答え（ロケールに依らない std::from_chars で読む・ARC-007）。読めない字は 0、
// 範囲の外は ±無限か 0。
[[nodiscard]] double unsigned_value(std::string_view number) noexcept
{
    const bool hex =
        number.size() > 2 && number[0] == '0' && (number[1] == 'x' || number[1] == 'X');
    if (hex)
    {
        number.remove_prefix(2);
    }
    // strtod は符号の後（と 0x の後）にもう 1 つの符号を読まないので 0。from_chars は先頭の `-` を
    // 読むので、ここで断つ（`--5` `0x-5` は 0・#2436 のレビュー 4）。
    if (number.starts_with('-'))
    {
        return 0.0;
    }
    double value = 0.0;
    const auto [end, failure] =
        std::from_chars(number.data(), number.data() + number.size(), value,
                        hex ? std::chars_format::hex : std::chars_format::general);
    if (failure == std::errc::result_out_of_range)
    {
        const auto read = static_cast<std::size_t>(end - number.data());
        return overflows(number.substr(0, read), hex) ? std::numeric_limits<double>::infinity()
                                                      : 0.0;
    }
    return failure == std::errc{} ? value : 0.0;
}

[[nodiscard]] double strtod_value(std::string_view text) noexcept
{
    std::size_t at = 0;
    while (at < text.size() && is_c_space(text[at]))
    {
        ++at;
    }
    const bool negative = at < text.size() && text[at] == '-';
    if (at < text.size() && (text[at] == '-' || text[at] == '+'))
    {
        ++at;
    }
    const double value = unsigned_value(text.substr(at));
    return negative ? -value : value;
}

// NaN か（指数が全部 1 で仮数が 0 でない・<cmath> の isnan は core の外へシンボルを出しうる）。
[[nodiscard]] bool is_nan(double value) noexcept
{
    constexpr std::uint64_t exponent = 0x7FF0000000000000ULL;
    constexpr std::uint64_t mantissa = 0x000FFFFFFFFFFFFFULL;
    const auto bits = std::bit_cast<std::uint64_t>(value);
    return (bits & exponent) == exponent && (bits & mantissa) != 0;
}

// `f` の鍵（Vim の ex_sort: 空白と `+` を飛ばし、空なら最小の値、ほかは strtod）。NaN は順序を
// 持たないので -無限として並べる（Vim の比べは NaN で矛盾し、qsort の並びが決まらない）。
[[nodiscard]] double float_key(std::string_view text) noexcept
{
    std::string_view rest = skipped_blanks(text);
    if (rest.starts_with('+'))
    {
        rest = skipped_blanks(rest.substr(1));
    }
    if (rest.empty())
    {
        return std::numeric_limits<double>::lowest();
    }
    const double value = strtod_value(rest);
    return is_nan(value) ? -std::numeric_limits<double>::infinity() : value;
}

// 3 方向の比べ compare（負・0・正）で行の番号の列を並べる。同じ鍵は元の位置の順（安定）。
template <typename Compare> void sort_positions(std::vector<std::size_t> &order, Compare compare)
{
    std::ranges::sort(order,
                      [&compare](std::size_t left, std::size_t right)
                      {
                          const int compared = compare(left, right);
                          return compared != 0 ? compared < 0 : left < right;
                      });
}

template <typename Value> [[nodiscard]] int three_way(const Value &left, const Value &right)
{
    if (left < right)
    {
        return -1;
    }
    return right < left ? 1 : 0;
}

// 行の比べる部分（範囲の中の位置の順・行ごとにパターンを 1 回だけ当てる）。
[[nodiscard]] std::vector<std::string_view> keyed_texts(const std::vector<std::string> &lines,
                                                        const ExSortOptions &options,
                                                        const std::optional<VimPattern> &pattern)
{
    std::vector<std::string_view> keys;
    keys.reserve(lines.size());
    for (const std::string &line : lines)
    {
        const KeySpan span = key_span(line, pattern, options.on_match);
        keys.push_back(std::string_view{line}.substr(span.first, span.second - span.first));
    }
    return keys;
}

// 鍵を 1 行 1 回だけ作り、鍵の値と元の位置で並べる。
template <typename Key>
void sort_by_keys(std::vector<std::size_t> &order, const std::vector<std::string_view> &texts,
                  Key key)
{
    std::vector<decltype(key(std::string_view{}))> values;
    values.reserve(texts.size());
    for (const std::string_view text : texts)
    {
        values.push_back(key(text));
    }
    sort_positions(order, [&values](std::size_t left, std::size_t right)
                   { return three_way(values[left], values[right]); });
}

// 行（範囲の中の位置の順）を鍵で並べた位置の列（逆順の `!` の前）。
[[nodiscard]] std::vector<std::size_t> sorted_positions(const std::vector<std::string> &lines,
                                                        const ExSortOptions &options,
                                                        const std::optional<VimPattern> &pattern)
{
    const std::vector<std::string_view> texts = keyed_texts(lines, options, pattern);
    std::vector<std::size_t> order(lines.size());
    for (std::size_t at = 0; at < order.size(); ++at)
    {
        order[at] = at;
    }
    switch (options.key)
    {
    case ExSortKey::text:
        sort_positions(order, [&texts, &options](std::size_t left, std::size_t right)
                       { return compared_text(texts[left], texts[right], options.ignore_case); });
        return order;
    case ExSortKey::floating:
        sort_by_keys(order, texts, float_key);
        return order;
    case ExSortKey::decimal:
    case ExSortKey::hexadecimal:
    case ExSortKey::octal:
    case ExSortKey::binary:
        break;
    }
    sort_by_keys(order, texts,
                 [&options](std::string_view text) { return integer_key(text, options.key); });
    return order;
}

// 並べた後に残す行の位置（上から）と、Vim が本文を変えたと数えるか（Vim の ex_sort の
// change_occurred: 置いた行の元の位置が置く位置と違う）。`u` は残した直前の行と行の全体を比べる。
using SortPass = std::pair<std::vector<std::size_t>, bool>;

[[nodiscard]] SortPass kept_positions(const std::vector<std::string> &lines,
                                      const std::vector<std::size_t> &order,
                                      const ExSortOptions &options, bool reversed)
{
    SortPass pass;
    pass.first.reserve(order.size());
    for (std::size_t index = 0; index < order.size(); ++index)
    {
        const std::size_t from = reversed ? order[order.size() - 1 - index] : order[index];
        if (from != pass.first.size())
        {
            pass.second = true;
        }
        if (!options.unique || pass.first.empty() ||
            compared_text(lines[from], lines[pass.first.back()], options.ignore_case) != 0)
        {
            pass.first.push_back(from);
        }
    }
    return pass;
}

// `u` の戻り先（Vim の u_undoredo・塊は u_save(first - 1, last + 1) の 1 つ）。覚えたカーソルの行が
// 塊の上の行から「並べた後の行の数 + 1」までにあればそこ、無ければ本当に変わった最初の行（無ければ
// 範囲の最初の行）の最初の非空白。
[[nodiscard]] Offset sorted_restore(const VimEditorView &view, std::size_t first,
                                    const std::vector<std::string> &lines,
                                    const std::vector<std::size_t> &kept)
{
    const TextBuffer &text = view.text;
    const std::size_t caret = text.line_containing(view.selection.caret).value;
    // Vim の u_undoredo は戻した後の範囲（元の行の数）の中のキャレットを残し、外なら上から最初に
    // 違う行へ置く（比べるのは短い方の行の数まで・#2436 のレビュー 2）。
    if (caret + 1 >= first && caret <= first + lines.size())
    {
        return view.selection.caret;
    }
    std::size_t changed = 0;
    while (changed < kept.size() && lines[kept[changed]] == lines[changed])
    {
        ++changed;
    }
    const std::size_t line = changed < lines.size() ? first + changed : first;
    return vim_first_non_blank(text, text.line_start(LineNumber{line}));
}

// 並べる前の範囲の最初の行の番号と、範囲の行（上から・2 行以上）。
using RangeLines = std::pair<std::size_t, std::vector<std::string>>;

[[nodiscard]] RangeLines range_lines(const TextBuffer &text, ExLineSpan span)
{
    RangeLines range{span.first, {}};
    range.second.reserve(span.second - span.first + 1);
    for (std::size_t line = span.first; line <= span.second; ++line)
    {
        range.second.push_back(text.line_text(LineNumber{line}));
    }
    return range;
}

// パターンの前向きの字面（空ならその時の直前の検索・無ければ E35）。
[[nodiscard]] std::expected<std::string, VimSearchNoticeKind>
sort_pattern_text(const VimState &state, const std::string &pattern, char delimiter)
{
    if (!pattern.empty())
    {
        return detail::ex_forward_pattern(pattern, delimiter);
    }
    auto last = detail::ex_last_search(state);
    if (!last.has_value())
    {
        return std::unexpected(VimSearchNoticeKind::no_previous_pattern);
    }
    return std::move(last).value();
}

// パターン（無ければ値なしの値）。Vim は 'ignorecase' だけを読み、'smartcase' は読まない
// （vim_regcomp の rm_ic = p_ic・実測 ex-sort-pattern-ignores-smartcase）。
[[nodiscard]] std::expected<std::optional<VimPattern>, VimSearchNotice>
sort_pattern(const VimState &state, const VimEditorView &view, const ExSortOptions &options)
{
    if (!options.pattern.has_value())
    {
        return std::optional<VimPattern>{};
    }
    const auto text = sort_pattern_text(state, options.pattern.value(), options.delimiter);
    if (!text)
    {
        return std::unexpected(notice_of(text.error()));
    }
    const VimPatternCase letters = view.search_case == VimPatternCase::sensitive
                                       ? VimPatternCase::sensitive
                                       : VimPatternCase::ignore;
    auto parsed = VimPattern::parse(text.value(), VimSearchDirection::forward, letters);
    if (!parsed)
    {
        return std::unexpected(VimSearchNotice{VimSearchNoticeKind::unsupported_pattern,
                                               std::string{}, parsed.error()});
    }
    return std::optional<VimPattern>{std::move(parsed).value()};
}

// 残した行を LF でつないだ本文。
[[nodiscard]] std::string joined_lines(const std::vector<std::string> &lines,
                                       const std::vector<std::size_t> &kept)
{
    std::size_t size = 0;
    for (const std::size_t from : kept)
    {
        size += lines[from].size() + 1;
    }
    std::string body;
    body.reserve(size);
    for (std::size_t at = 0; at < kept.size(); ++at)
    {
        if (at > 0)
        {
            body.push_back('\n');
        }
        body += lines[kept[at]];
    }
    return body;
}

// 並べた本文が元と同じバイト列か（同じ行の入れ替えだけ）。
[[nodiscard]] bool same_bytes(const std::vector<std::string> &lines,
                              const std::vector<std::size_t> &kept)
{
    if (kept.size() != lines.size())
    {
        return false;
    }
    for (std::size_t at = 0; at < kept.size(); ++at)
    {
        if (lines[kept[at]] != lines[at])
        {
            return false;
        }
    }
    return true;
}

// 行を落とした置き換えのマークと報せ。
[[nodiscard]] VimStep dropped_lines(VimStep step, const VimEditorView &view, ExLineSpan span,
                                    std::size_t dropped)
{
    if (dropped > 0)
    {
        // Vim の mark_adjust(line2 - deleted, line2, MAXLNUM, -deleted)（実測
        // ex-sort-unique-drops-mark-at-cut: 範囲の終わりから deleted + 1 行のマークが消える）。
        step.marks = marks_lines_dropped(*view.marks, LineNumber{span.second - dropped},
                                         LineNumber{span.second}, dropped);
    }
    if (dropped > report_lines)
    {
        VimSearchNotice notice = notice_of(VimSearchNoticeKind::fewer_lines);
        notice.count = dropped;
        step.notice = std::move(notice);
    }
    return step;
}

// 並べた 1 歩の効果。Vim が変えたと数えない（並び替えも落とした行も無い）なら単位だけを作る
// （u_save だけ・saved_only）。変えたと数えても本文が同じなら空の単位（ADR 0181 の決定 3）。
[[nodiscard]] VimStep sorted_effect(const VimState &state, const VimEditorView &view,
                                    const RangeLines &range_text, const SortPass &pass)
{
    const std::vector<std::string> &lines = range_text.second;
    const ExLineSpan span{range_text.first, range_text.first + lines.size() - 1};
    const TextBuffer &text = view.text;
    const std::vector<std::size_t> &kept = pass.first;
    const OffsetRange range{text.line_start(LineNumber{span.first}),
                            text.line_end(LineNumber{span.second})};
    // Vim の ex_sort の最後: 範囲の最初の行の最初の非空白（beginline(BL_WHITE | BL_FIX)）。
    const Offset caret{range.begin.value + ex_landing_column(lines[kept.front()])};
    const std::size_t dropped = lines.size() - kept.size();
    if (!pass.second && dropped == 0)
    {
        VimStep step{ex_rested(state), VimMoveTo{caret}};
        step.change = VimChangeMark{VimChange::saved_only, std::nullopt};
        return step;
    }
    if (same_bytes(lines, kept))
    {
        VimStep step{ex_rested(state), VimMoveTo{caret}};
        step.change =
            VimChangeMark{VimChange::changed, TextPosition{LineNumber{span.first}, Column{1}}};
        return step;
    }
    VimReplaceRange replaced{range,
                             joined_lines(lines, kept),
                             caret,
                             EditBoundary::separate,
                             VimLineMarks::kept,
                             VimMarkPosition{LineNumber{span.first}, 0}};
    VimStep step{ex_rested(state), std::move(replaced)};
    step.change =
        VimChangeMark{VimChange::changed, TextPosition{LineNumber{span.first}, Column{1}}};
    return dropped_lines(std::move(step), view, span, dropped);
}

} // namespace

namespace detail
{
VimStep ex_sorted(const VimState &state, const VimEditorView &view, const ExLinesRequest &request)
{
    const auto span =
        request.range.has_value()
            ? ex_lines_resolved(view, request.range)
            : std::expected<ExLineSpan, VimSearchNoticeKind>{ExLineSpan{1, view.text.line_count()}};
    if (!span)
    {
        return ex_noticed(state, notice_of(span.error()), VimRepeatFailure::refused);
    }
    // 1 行は並べない（Vim の ex_sort は u_save の前に返る・キャレットも動かない）。
    if (span.value().second <= span.value().first)
    {
        return VimStep{ex_rested(state), VimNoEffect{}};
    }
    const ExSortOptions options = request.sort.value_or(ExSortOptions{});
    // 旗の誤りは Vim が u_save の後に断るので、本文を変えない単位を作る（#2436 のレビュー 3）。
    if (options.invalid)
    {
        return change_noted(ex_noticed(state, notice_of(VimSearchNoticeKind::invalid_argument),
                                       VimRepeatFailure::refused),
                            VimChange::saved_only);
    }
    const auto pattern = sort_pattern(state, view, options);
    if (!pattern)
    {
        return ex_noticed(state, pattern.error(), VimRepeatFailure::refused);
    }
    const RangeLines range = range_lines(view.text, span.value());
    const std::vector<std::string> &lines = range.second;
    const SortPass pass = kept_positions(lines, sorted_positions(lines, options, pattern.value()),
                                         options, request.bang);
    VimStep step = sorted_effect(state, view, range, pass);
    step.restore = sorted_restore(view, span.value().first, lines, pass.first);
    return step;
}
} // namespace detail
} // namespace nenenib::core
