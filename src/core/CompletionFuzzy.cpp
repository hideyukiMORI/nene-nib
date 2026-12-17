#include "CompletionFuzzy.hpp"

#include "AsciiCase.hpp"
#include "Offset.hpp"
#include "Utf8.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
using Letters = std::span<const char32_t>;
using Row = std::span<std::int32_t>;
using TypedStore = std::array<char32_t, completion_fuzzy_typed_limit>;
using WordStore = std::array<char32_t, completion_fuzzy_word_limit>;
using RowStore = std::array<std::int32_t, completion_fuzzy_word_limit>;

// 当てた字ごとの点（ADR 0200 の 2026-12-17 の追補の決定 3 の表）。
constexpr std::int32_t matched_points = 1;
constexpr std::int32_t consecutive_points = 8;
constexpr std::int32_t same_case_points = 1;
constexpr std::int32_t word_start_points = 8;
constexpr std::int32_t separated_points = 6;
constexpr std::int32_t camel_points = 6;
// 表の中の「当てられない」。
constexpr std::int32_t unreachable = -1;
constexpr char32_t first_non_ascii = 0x80U;

[[nodiscard]] constexpr bool ascii_upper(char32_t value) noexcept
{
    return value >= U'A' && value <= U'Z';
}

[[nodiscard]] constexpr bool ascii_lower_or_digit(char32_t value) noexcept
{
    return (value >= U'a' && value <= U'z') || (value >= U'0' && value <= U'9');
}

[[nodiscard]] constexpr char32_t folded(char32_t value) noexcept
{
    return ascii_upper(value) ? value + (U'a' - U'A') : value;
}

// before の後の value が語の頭なら、その種類の点（区切りの後・CamelCase の頭）。頭でなければ 0。
// 候補の頭は呼ぶ側が見る。ASCII でない字の後の字は頭でない。
[[nodiscard]] constexpr std::int32_t after_points(char32_t before, char32_t value) noexcept
{
    if (before < first_non_ascii && !ascii_upper(before) && !ascii_lower_or_digit(before))
    {
        return separated_points;
    }
    return ascii_upper(value) && ascii_lower_or_digit(before) ? camel_points : 0;
}

// 候補の at 番目のコードポイントが語の頭なら、その種類の点。頭でなければ 0。
[[nodiscard]] std::int32_t head_points(Letters word, std::size_t at) noexcept
{
    return at == 0 ? word_start_points : after_points(word[at - 1], word[at]);
}

// 1 字目の最初のバイトを語の頭のバイトに置き、残りのバイトを順に当てられるか（ASCII の大小だけ
// 畳む）。コードポイントで当たれば必ずバイトでも当たる（ASCII でない字の後のバイトは継続バイト
// なので頭でない）ので、偽なら外れ。割る前の確保の無い判定。typed は空でない。
[[nodiscard]] bool bytes_in_order(std::string_view typed, std::string_view word) noexcept
{
    std::size_t at = 0;
    while (at < word.size() &&
           (ascii_folded(word[at]) != ascii_folded(typed.front()) ||
            (at != 0 && after_points(static_cast<unsigned char>(word[at - 1]),
                                     static_cast<unsigned char>(word[at])) == 0)))
    {
        ++at;
    }
    for (const char byte : typed.substr(1))
    {
        ++at;
        while (at < word.size() && ascii_folded(word[at]) != ascii_folded(byte))
        {
            ++at;
        }
    }
    return at < word.size();
}

// text のコードポイントの数（code_points_in と同じ歩き）。
[[nodiscard]] std::size_t walked_count(std::string_view text) noexcept
{
    std::size_t count = 0;
    for (Offset at{0}; at.value < text.size(); at = next_code_point(text, at))
    {
        ++count;
    }
    return count;
}

// text のコードポイントを store に書いた列。store の大きさを超えたら値なし。
template <std::size_t Size>
[[nodiscard]] std::optional<Letters> code_points_in(std::string_view text,
                                                    std::array<char32_t, Size> &store)
{
    std::size_t count = 0;
    for (Offset at{0}; at.value < text.size(); at = next_code_point(text, at))
    {
        if (count == Size)
        {
            return std::nullopt;
        }
        store.at(count++) = code_point_at(text, at);
    }
    return Letters{store}.first(count);
}

// text の各コードポイントの始まりのバイト位置と、最後に終わり。
[[nodiscard]] std::vector<std::size_t> starts_of(std::string_view text)
{
    std::vector<std::size_t> starts;
    for (Offset at{0}; at.value < text.size(); at = next_code_point(text, at))
    {
        starts.push_back(at.value);
    }
    starts.push_back(text.size());
    return starts;
}

// 打った字 letter を word の at 番目に当てたときの字の点（続いたかは別に足す）。
[[nodiscard]] std::int32_t letter_points(char32_t letter, Letters word, std::size_t at) noexcept
{
    return matched_points + head_points(word, at) + (letter == word[at] ? same_case_points : 0);
}

// 1 字目の行: row[at] は 1 字目を at に置いたときの点（語の頭だけ・ほかは unreachable）。
void first_row(char32_t letter, Letters word, Row row)
{
    std::ranges::fill(row, unreachable);
    for (std::size_t at = 0; at < word.size(); ++at)
    {
        if (folded(word[at]) == folded(letter) && head_points(word, at) != 0)
        {
            row[at] = letter_points(letter, word, at);
        }
    }
}

// 次の字 letter の行: row[at] は、前の行 above の at より前の最大の点か、直前の位置から続く点の
// 大きい方に、at の字の点を足した値。
void next_row(char32_t letter, Letters word, std::span<const std::int32_t> above, Row row)
{
    std::ranges::fill(row, unreachable);
    std::int32_t best_before = unreachable;
    for (std::size_t at = 1; at < word.size(); ++at)
    {
        const std::int32_t joined = above[at - 1];
        best_before = std::max(best_before, joined);
        if (best_before != unreachable && folded(word[at]) == folded(letter))
        {
            row[at] = letter_points(letter, word, at) +
                      (joined == unreachable ? best_before
                                             : std::max(best_before, joined + consecutive_points));
        }
    }
}

// 表の行の最大の点と、その一番前の位置。
[[nodiscard]] std::optional<std::size_t> best_at(std::span<const std::int32_t> row)
{
    const auto found = std::ranges::max_element(row);
    if (found == row.end() || *found == unreachable)
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - row.begin());
}

// 全部の行を持つ表（table[letter * width + at]）。当てた字の位置を辿るときだけ作る。
[[nodiscard]] std::vector<std::int32_t> table_of(Letters typed, Letters word)
{
    const std::size_t width = word.size();
    std::vector<std::int32_t> table(typed.size() * width, unreachable);
    const std::span<std::int32_t> rows{table};
    first_row(typed.front(), word, rows.first(width));
    for (std::size_t letter = 1; letter < typed.size(); ++letter)
    {
        next_row(typed[letter], word, rows.subspan((letter - 1) * width, width),
                 rows.subspan(letter * width, width));
    }
    return table;
}

// 当てた字の位置を後ろから辿る（続いた字を先に、次に一番前の位置）。
[[nodiscard]] std::vector<std::size_t> traced(Letters typed, Letters word,
                                              std::span<const std::int32_t> table, std::size_t last)
{
    const std::size_t width = word.size();
    std::vector<std::size_t> placed(typed.size());
    placed.back() = last;
    for (std::size_t letter = typed.size() - 1; letter > 0; --letter)
    {
        const std::size_t at = placed[letter];
        const std::int32_t points =
            table[(letter * width) + at] - letter_points(typed[letter], word, at);
        const auto above = table.subspan((letter - 1) * width, width);
        if (above[at - 1] != unreachable && above[at - 1] + consecutive_points == points)
        {
            placed[letter - 1] = at - 1;
            continue;
        }
        placed[letter - 1] =
            static_cast<std::size_t>(std::ranges::find(above, points) - above.begin());
    }
    return placed;
}
} // namespace

std::size_t completion_fuzzy_cells(std::string_view typed, std::string_view word) noexcept
{
    if (typed.empty() || !bytes_in_order(typed, word))
    {
        return 0;
    }
    return walked_count(typed) * walked_count(word);
}

std::optional<std::size_t> completion_fuzzy_score(std::string_view typed, std::string_view word)
{
    if (typed.empty() || !bytes_in_order(typed, word))
    {
        return std::nullopt;
    }
    // 打鍵ごとに候補の数だけ呼ばれるので、置き場は確保せず積む（上限の大きさ・書いた所だけ読む）。
    TypedStore typed_store;
    WordStore word_store;
    const auto letters = code_points_in(typed, typed_store);
    const auto points = code_points_in(word, word_store);
    if (!letters.has_value() || !points.has_value())
    {
        return std::nullopt;
    }
    RowStore above_store;
    RowStore row_store;
    const std::size_t width = points.value().size();
    Row above = Row{above_store}.first(width);
    Row row = Row{row_store}.first(width);
    first_row(letters.value().front(), points.value(), above);
    for (const char32_t letter : letters.value().subspan(1))
    {
        next_row(letter, points.value(), above, row);
        std::swap(above, row);
    }
    const auto last = best_at(above);
    if (!last.has_value())
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(above[last.value()]);
}

std::vector<OffsetRange> completion_fuzzy_ranges(std::string_view typed, std::string_view word)
{
    std::vector<OffsetRange> ranges;
    TypedStore typed_store{};
    WordStore word_store{};
    const auto letters = typed.empty() || !bytes_in_order(typed, word)
                             ? std::nullopt
                             : code_points_in(typed, typed_store);
    const auto points = code_points_in(word, word_store);
    if (!letters.has_value() || !points.has_value())
    {
        return ranges;
    }
    const std::vector<std::int32_t> table = table_of(letters.value(), points.value());
    const std::size_t width = points.value().size();
    const auto last = best_at(std::span{table}.last(width));
    if (!last.has_value())
    {
        return ranges;
    }
    const std::vector<std::size_t> starts = starts_of(word);
    for (const std::size_t at : traced(letters.value(), points.value(), table, last.value()))
    {
        if (!ranges.empty() && ranges.back().end.value == starts[at])
        {
            ranges.back().end = Offset{starts[at + 1]};
            continue;
        }
        ranges.push_back(OffsetRange{Offset{starts[at]}, Offset{starts[at + 1]}});
    }
    return ranges;
}
} // namespace nenenib::core
