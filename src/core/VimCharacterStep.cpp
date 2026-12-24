#include "VimCharacterStep.hpp"

#include "LineNumber.hpp"
#include "VimCaret.hpp"

namespace nenenib::core
{
namespace
{
[[nodiscard]] LineNumber line_of(const TextBuffer &text, Offset at)
{
    return text.position_of(at).line;
}
} // namespace

std::optional<Offset> vim_incremented(const TextBuffer &text, Offset at)
{
    const LineNumber line = line_of(text, at);
    if (at < text.line_end(line))
    {
        return vim_character_after(text, at, text.line_end(line));
    }
    if (line.value >= text.line_count())
    {
        return std::nullopt;
    }
    return text.line_terminator_end(line);
}

std::optional<Offset> vim_incremented_to_text(const TextBuffer &text, Offset at)
{
    const auto next = vim_incremented(text, at);
    if (!next.has_value())
    {
        return std::nullopt;
    }
    const LineNumber line = line_of(text, next.value());
    const bool at_line_end = next.value() == text.line_end(line);
    if (at_line_end && !(next.value() == text.line_start(line)))
    {
        return vim_incremented(text, next.value());
    }
    return next;
}

std::optional<Offset> vim_decremented(const TextBuffer &text, Offset at)
{
    const LineNumber line = line_of(text, at);
    if (text.line_start(line) < at)
    {
        return vim_character_before(text, at, text.line_start(line));
    }
    if (line.value <= 1)
    {
        return std::nullopt;
    }
    return text.line_end(LineNumber{line.value - 1});
}

std::optional<Offset> vim_decremented_to_text(const TextBuffer &text, Offset at)
{
    const auto back = vim_decremented(text, at);
    if (!back.has_value())
    {
        return std::nullopt;
    }
    const LineNumber line = line_of(text, back.value());
    const bool at_line_end = back.value() == text.line_end(line);
    if (at_line_end && !(back.value() == text.line_start(line)))
    {
        return vim_decremented(text, back.value());
    }
    return back;
}
} // namespace nenenib::core
