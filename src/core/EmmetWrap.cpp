#include "EmmetWrap.hpp"

#include "EmmetExpand.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace nenenib::core
{
namespace
{
constexpr std::string_view line_blanks = " \t";

[[nodiscard]] std::string_view trimmed_end(std::string_view line) noexcept
{
    const std::size_t last = line.find_last_not_of(" \t\r");
    return line.substr(0, last == std::string_view::npos ? 0 : last + 1);
}

// line の頭の、base と同じ字の数。
[[nodiscard]] std::size_t shared_indent(std::string_view line, std::string_view base) noexcept
{
    std::size_t size = 0;
    while (size < line.size() && size < base.size() && line[size] == base[size])
    {
        ++size;
    }
    return size;
}
} // namespace

std::optional<OffsetRange> emmet_wrap_range(const TextBuffer &text, OffsetRange selected)
{
    const LineNumber first = text.line_containing(selected.begin);
    const LineNumber last = text.line_containing(selected.end);
    OffsetRange range = selected;
    if (last.value > first.value && text.line_start(last) == selected.end)
    {
        range.end = text.line_end(LineNumber{last.value - 1});
    }
    // 1 行目の字下げ。読むのは行頭から最大 emmet_abbreviation_limit バイト（巨大な行を写さない）。
    const Offset start = text.line_start(first);
    const std::size_t read =
        std::min(text.line_end(first).value, start.value + emmet_abbreviation_limit);
    const std::size_t indent = text.text_range(start, Offset{read}).find_first_not_of(line_blanks);
    if (indent != std::string::npos)
    {
        range.begin = Offset{std::max(range.begin.value, start.value + indent)};
    }
    return range.begin.value < range.end.value ? std::optional{range} : std::nullopt;
}

OffsetRange emmet_wrap_line(const TextBuffer &text, Offset caret)
{
    const LineNumber line = text.line_containing(caret);
    const Offset end = text.line_end(line);
    // 字下げが続く間だけ、emmet_abbreviation_limit バイトずつ読む（巨大な行を写さない）。
    Offset begin = text.line_start(line);
    while (begin.value < end.value)
    {
        const Offset read{std::min(end.value, begin.value + emmet_abbreviation_limit)};
        const std::size_t indent = text.text_range(begin, read).find_first_not_of(line_blanks);
        if (indent != std::string::npos)
        {
            return OffsetRange{Offset{begin.value + indent}, end};
        }
        begin = read;
    }
    return OffsetRange{end, end};
}

std::vector<std::string> emmet_wrap_lines(std::string_view wrapped, std::string_view base_indent)
{
    if (!wrapped.contains('\n'))
    {
        return {std::string(wrapped)};
    }
    std::vector<std::string> lines;
    std::size_t at = 0;
    while (at <= wrapped.size())
    {
        const std::size_t end = std::min(wrapped.find('\n', at), wrapped.size());
        const std::string_view line = wrapped.substr(at, end - at);
        const std::size_t indent = lines.empty() ? 0U : shared_indent(line, base_indent);
        lines.emplace_back(trimmed_end(line.substr(indent)));
        at = end + 1;
    }
    return lines;
}

bool emmet_blank_line(std::string_view line) noexcept
{
    constexpr std::array<std::string_view, 5> blanks{" ", "\t", "\r", "\u3000", "\u00a0"};
    while (!line.empty())
    {
        const auto found = std::ranges::find_if(blanks, [line](std::string_view blank)
                                                { return line.starts_with(blank); });
        if (found == blanks.end())
        {
            return false;
        }
        line.remove_prefix(found->size());
    }
    return true;
}
} // namespace nenenib::core
