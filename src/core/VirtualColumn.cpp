#include "VirtualColumn.hpp"

#include "DisplayWidthRange.hpp"
#include "TextBuffer.hpp"
#include "Utf8.hpp"
#include "VirtualColumnIndex.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::core
{
namespace
{
constexpr char32_t tab_character = U'\t';
// UTF-8 の 1 code point の最長のバイト数。索引の道が `at` の 1 文字だけを読む窓。
constexpr std::size_t longest_code_point_bytes = 4;

// 正本の範囲表からコンパイル時に作るBMPの索引。意味の表を複製しない（ADR 0074）。
[[nodiscard]] constexpr auto bmp_width_index()
{
    std::array<DisplayWidth, 0x10000> index{};
    index.fill(DisplayWidth::single);
    for (const auto &range : display_width_ranges)
    {
        if (range.first >= index.size())
        {
            break;
        }
        const auto last = std::min(static_cast<std::size_t>(range.last), index.size() - 1);
        for (std::size_t value = range.first; value <= last; ++value)
        {
            index.at(value) = range.width;
        }
    }
    return index;
}
constexpr auto bmp_widths = bmp_width_index();

[[nodiscard]] std::size_t cells_of(DisplayWidth width) noexcept
{
    switch (width)
    {
    case DisplayWidth::zero:
        return 0;
    case DisplayWidth::single:
        return 1;
    case DisplayWidth::wide:
        return 2;
    case DisplayWidth::unprintable:
        return 6;
    case DisplayWidth::hex:
        return 4;
    }
    std::unreachable();
}

// 桁 `column`（1 始まり）に置いた 1 文字が伸ばす桁の数。Tab だけが今いる桁に依る。
[[nodiscard]] std::size_t advance_of(char32_t value, std::size_t column, TabStop stop) noexcept
{
    return column_advance(value, column - 1, stop);
}

// 行頭から `byte` の文字までの桁（1 始まり）＝その文字が占める最初の桁。
[[nodiscard]] std::size_t column_before(std::string_view line, std::size_t byte,
                                        TabStop stop) noexcept
{
    std::size_t column = 1;
    std::size_t at = 0;
    while (at < byte && at < line.size())
    {
        column += advance_of(code_point_at(line, Offset{at}), column, stop);
        at = next_code_point(line, Offset{at}).value;
    }
    return column;
}

// `byte` の文字が占める最後の桁。桁を増やさない文字は最初の桁と同じ。
[[nodiscard]] std::size_t column_through(std::string_view line, std::size_t byte,
                                         TabStop stop) noexcept
{
    const std::size_t column = column_before(line, byte, stop);
    if (byte >= line.size())
    {
        return column;
    }
    const std::size_t advance = advance_of(code_point_at(line, Offset{byte}), column, stop);
    return advance == 0 ? column : column + advance - 1;
}

// 索引を持つ本文（巨大な行の文書と格子・ADR 0140）では、行を写さずに索引の部分和から `at` の文字が
// 占める最初の桁（1 始まり）を引く（ADR 0144）。部分和も column_advance
// を足した値なので答えは同じ。
[[nodiscard]] std::optional<std::size_t> indexed_column(const TextBuffer &text, Offset at)
{
    if (!text.has_virtual_columns())
    {
        return std::nullopt;
    }
    return text.virtual_columns().value().get().virtual_column_at(text, at) + 1;
}

// 行の内容と、その中での `at` のバイト位置。3 つの桁の関数が同じ 2 つを要る。
[[nodiscard]] std::pair<std::string, std::size_t> line_and_byte(const TextBuffer &text, Offset at)
{
    const LineNumber line = text.position_of(at).line;
    return {text.line_text(line), at.value - text.line_start(line).value};
}
} // namespace

DisplayWidth display_width(char32_t value) noexcept
{
    if (value < bmp_widths.size())
    {
        return bmp_widths[value];
    }
    const auto found =
        std::ranges::lower_bound(display_width_ranges, value, {}, &DisplayWidthRange::last);
    if (found != display_width_ranges.end() && found->first <= value)
    {
        return found->width;
    }
    return DisplayWidth::single;
}

std::size_t column_advance(char32_t value, std::size_t column, TabStop stop) noexcept
{
    if (value == tab_character)
    {
        return stop.advance(column);
    }
    return cells_of(display_width(value));
}

std::size_t virtual_width(std::string_view text, TabStop stop) noexcept
{
    return column_before(text, text.size(), stop) - 1;
}

std::size_t line_virtual_width(const TextBuffer &text, LineNumber line)
{
    if (text.has_virtual_columns())
    {
        return text.virtual_columns().value().get().virtual_column_at(text, text.line_end(line));
    }
    return virtual_width(text.line_text(line), text.tab_stop());
}

std::size_t virtual_columns_before(const TextBuffer &text, Offset at)
{
    if (text.has_virtual_columns())
    {
        return text.virtual_columns().value().get().virtual_column_at(text, at);
    }
    return virtual_width(text.text_range(text.line_start(text.line_containing(at)), at),
                         text.tab_stop());
}

VirtualColumn column_of(std::string_view line, std::size_t byte, TabStop stop) noexcept
{
    return VirtualColumn{column_before(line, byte, stop)};
}

VirtualColumn column_end_of(std::string_view line, std::size_t byte, TabStop stop) noexcept
{
    return VirtualColumn{column_through(line, byte, stop)};
}

// 行がその桁より短ければ行の内容の終わり（Vim が NUL を置く桁）で、`Column` で数えていたときの
// offset_of と同じ止まり方をする。NORMAL でそこから 1 文字ぶん戻すのも、VISUAL で改行まで選ぶのも
// 呼ぶ側の仕事（ADR 0018 の決定 6）。
std::size_t byte_at_column(std::string_view line, VirtualColumn column, TabStop stop) noexcept
{
    std::size_t at = 0;
    std::size_t current = 1;
    while (at < line.size())
    {
        const std::size_t advance = advance_of(code_point_at(line, Offset{at}), current, stop);
        if (advance != 0 && column.value < current + advance)
        {
            return at;
        }
        current += advance;
        at = next_code_point(line, Offset{at}).value;
    }
    return line.size();
}

VirtualColumn virtual_column(const TextBuffer &text, Offset at)
{
    if (const auto indexed = indexed_column(text, at); indexed.has_value())
    {
        return VirtualColumn{indexed.value()};
    }
    const auto [line, byte] = line_and_byte(text, at);
    return column_of(line, byte, text.tab_stop());
}

VirtualColumn virtual_column_end(const TextBuffer &text, Offset at)
{
    // 索引を持つ本文は最初の桁を索引から引き、`at` の 1 code point だけを読む（#1198・
    // caret_virtual_column と同じ形）。
    if (const auto indexed = indexed_column(text, at); indexed.has_value())
    {
        const Offset end = text.line_end(text.position_of(at).line);
        const std::size_t column = indexed.value();
        if (at.value >= end.value)
        {
            return VirtualColumn{column};
        }
        const std::string head =
            text.text_range(at, Offset{std::min(at.value + longest_code_point_bytes, end.value)});
        const std::size_t advance =
            advance_of(code_point_at(head, Offset{0}), column, text.tab_stop());
        return VirtualColumn{advance == 0 ? column : column + advance - 1};
    }
    const auto [line, byte] = line_and_byte(text, at);
    return column_end_of(line, byte, text.tab_stop());
}

VirtualColumn caret_virtual_column(const TextBuffer &text, Offset at)
{
    if (const auto indexed = indexed_column(text, at); indexed.has_value())
    {
        const LineNumber line = text.position_of(at).line;
        const bool on_tab = at.value < text.line_end(line).value &&
                            text.text_range(at, Offset{at.value + 1}) == "	";
        const std::size_t column = indexed.value();
        return VirtualColumn{on_tab ? column + text.tab_stop().advance(column - 1) - 1 : column};
    }
    const auto [line, byte] = line_and_byte(text, at);
    const bool on_tab = byte < line.size() && code_point_at(line, Offset{byte}) == tab_character;
    return VirtualColumn{on_tab ? column_through(line, byte, text.tab_stop())
                                : column_before(line, byte, text.tab_stop())};
}

Offset offset_at_virtual_column(const TextBuffer &text, LineNumber line, VirtualColumn column)
{
    // 索引を持つ本文は行を写さず索引から引く（O(塊)・巨大な行の窓の gj gk・ADR 0144 の決定 2）。
    if (text.has_virtual_columns())
    {
        return text.virtual_columns().value().get().byte_at_virtual_column(
            text, line, std::max<std::size_t>(column.value, 1) - 1);
    }
    return Offset{text.line_start(line).value +
                  byte_at_column(text.line_text(line), column, text.tab_stop())};
}
} // namespace nenenib::core
