#include "OrdinaryIndent.hpp"

#include "IndentGuide.hpp"
#include "Retab.hpp"
#include "TextBuffer.hpp"
#include "VimOperator.hpp"
#include "VimStepDetail.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <utility>

// 写した VS Code の版は microsoft/vscode の main `e4a7ad52`（2026-12-10）の
// src/vs/editor/common/commands/shiftCommand.ts・cursor/cursorTypeEditOperations.ts（TabOperation）・
// cursor/cursorDeleteOperations.ts・core/cursorColumns.ts・model/intervalTree.ts（nodeAcceptEdit）。
namespace nenenib::core
{
namespace
{
// 1 段の止まりの幅（VS Code の ShiftCommand は insertSpaces なら indentSize、そうでなければ
// tabSize）。
[[nodiscard]] VimIndent stop_indent(const VimIndent &indent) noexcept
{
    VimIndent stops = indent;
    stops.shift_width = indent.expand_tab ? vim_shift_columns(indent) : indent.tab_stop.columns();
    stops.shift_round = true;
    return stops;
}

// 1 行の字下げを 1 段動かした列（VS Code の shiftIndent / unshiftIndent）。桁の丸めは Vim の
// shiftround の `>` `<` と同じ式なので shifted_columns の 1 本を通す。大きすぎる桁は値なし。
[[nodiscard]] std::optional<std::size_t> shifted_indent_columns(std::string_view indent,
                                                                IndentShift shift,
                                                                const VimIndent &setting) noexcept
{
    VimOperator operation = VimOperator::shift_right;
    switch (shift)
    {
    case IndentShift::deeper:
        break;
    case IndentShift::shallower:
        operation = VimOperator::shift_left;
        break;
    }
    return detail::shifted_columns(indent_cells(indent, setting.tab_stop),
                                   detail::ShiftBy{operation, 1}, stop_indent(setting));
}

// 行を飛ばすか（VS Code の ShiftCommand の「空の行」と「字下げの無い行」）。
[[nodiscard]] bool skipped_line(std::size_t length, std::string_view indent, IndentShift shift,
                                bool single) noexcept
{
    switch (shift)
    {
    case IndentShift::deeper:
        return !single && length == 0;
    case IndentShift::shallower:
        return indent.empty();
    }
    std::unreachable();
}

// 追跡する位置 at が、[begin, end) を length バイトの字で置き換えた編集の手前の側に残るか（VS Code
// の nodeAcceptEdit・forceMoveMarkers
// なし）。編集の頭（消す字があるか前の字に付く端）と、置き換えで
// 残る共通の長さの中（ちょうど端なら、消す方が長いか前の字に付く端）は動かない。
[[nodiscard]] bool stays_in_edit(std::size_t at, OffsetRange range, std::size_t length,
                                 bool sticks_before) noexcept
{
    const std::size_t begin = range.begin.value;
    const std::size_t removed = range.end.value - begin;
    const std::size_t common = std::min(removed, length);
    if (at == begin)
    {
        return removed > 0 || sticks_before;
    }
    if (at != begin + common)
    {
        return at < begin + common;
    }
    return removed > length || sticks_before;
}

// 追跡する位置 at を、編集に沿って写した位置。値なしは編集の後ろ（差を足す）。手前に残らず
// 区間の中（ちょうど終わりなら前の字に付く端）にあれば、入れた字の終わりへ。
[[nodiscard]] std::optional<std::size_t> tracked_in_edit(std::size_t at, const VimBlockEdit &edit,
                                                         bool sticks_before) noexcept
{
    const std::size_t end = edit.range.end.value;
    if (at < edit.range.begin.value || at > end)
    {
        return std::nullopt;
    }
    if (stays_in_edit(at, edit.range, edit.utf8.size(), sticks_before))
    {
        return at;
    }
    if (at < end || sticks_before)
    {
        return edit.range.begin.value + edit.utf8.size();
    }
    return std::nullopt;
}

// 位置 at を編集の列（上から・重ならない）に沿って写す。
[[nodiscard]] Offset tracked_offset(Offset at, std::span<const VimBlockEdit> edits,
                                    bool sticks_before) noexcept
{
    std::size_t added = 0;
    std::size_t removed = 0;
    for (const VimBlockEdit &edit : edits)
    {
        if (at.value < edit.range.begin.value)
        {
            break;
        }
        const auto inside = tracked_in_edit(at.value, edit, sticks_before);
        if (inside.has_value())
        {
            return Offset{inside.value() + added - removed};
        }
        added += edit.utf8.size();
        removed += edit.range.end.value - edit.range.begin.value;
    }
    return Offset{at.value + added - removed};
}

// 選択の無いキャレットの行が空白と Tab だけか（VS Code の `/^\s*$/`・Nib の字下げは空白と Tab
// だけ）。
[[nodiscard]] bool blank_caret_line(const TextBuffer &text, Offset caret)
{
    const LineNumber line = text.line_containing(caret);
    return leading_indent(text, line).size() ==
           text.line_end(line).value - text.line_start(line).value;
}

// caret の直前の 1 バイトが空白か Tab か（caret は行頭より後ろ）。
[[nodiscard]] bool blank_before(const TextBuffer &text, Offset caret)
{
    const std::string previous = text.text_range(Offset{caret.value - 1}, caret);
    return previous == " " || previous == "\t";
}
} // namespace

std::pair<LineNumber, LineNumber> ordinary_selected_lines(const TextBuffer &text,
                                                          Selection selection)
{
    const OffsetRange range = selection_range(selection);
    const LineNumber first = text.line_containing(range.begin);
    const LineNumber last = text.line_containing(range.end);
    const bool ends_at_line_start =
        has_selection(selection) && last.value > first.value && range.end == text.line_start(last);
    return {first, ends_at_line_start ? LineNumber{last.value - 1} : last};
}

std::size_t ordinary_tab_spaces(std::size_t column, const VimIndent &indent) noexcept
{
    const std::size_t width = vim_shift_columns(indent);
    return width - (column % width);
}

std::optional<std::string> ordinary_blank_line_indent(std::string_view line,
                                                      const VimIndent &indent)
{
    if (!indent.expand_tab)
    {
        return std::nullopt;
    }
    std::string unit(vim_shift_columns(indent), ' ');
    if (line.starts_with(unit))
    {
        return std::nullopt;
    }
    return unit;
}

std::expected<std::vector<VimBlockEdit>, RetabFailure>
ordinary_shift_edits(const TextBuffer &text, std::pair<LineNumber, LineNumber> lines,
                     const OrdinaryShift &request, std::size_t limit)
{
    const auto &[shift, indent] = request;
    std::vector<VimBlockEdit> edits;
    std::size_t size = text.size_bytes();
    const bool single = lines.first == lines.second;
    for (std::size_t line = lines.first.value; line <= lines.second.value; ++line)
    {
        const Offset start = text.line_start(LineNumber{line});
        const std::size_t length = text.line_end(LineNumber{line}).value - start.value;
        const std::string current = leading_indent(text, LineNumber{line});
        if (skipped_line(length, current, shift, single))
        {
            continue;
        }
        const auto moved = shifted_indent_columns(current, shift, indent);
        if (!moved.has_value())
        {
            return std::unexpected(RetabFailure::too_large);
        }
        const std::size_t planned = vim_indent_size(moved.value(), indent);
        if (planned > limit || size - current.size() > limit - planned)
        {
            return std::unexpected(RetabFailure::too_large);
        }
        std::string shifted = vim_indent_text(moved.value(), indent);
        if (shifted == current)
        {
            continue;
        }
        size = size - current.size() + shifted.size();
        edits.push_back(VimBlockEdit{OffsetRange{start, Offset{start.value + current.size()}},
                                     std::move(shifted)});
    }
    return edits;
}

Selection ordinary_shifted_selection(const TextBuffer &text, Selection selection,
                                     std::span<const VimBlockEdit> edits)
{
    if (edits.empty())
    {
        return selection;
    }
    if (!has_selection(selection))
    {
        const Offset caret = selection.caret;
        // 空白と Tab だけの行は、作り直した字下げの終わり（VS Code の
        // _useLastEditRangeForCursorEndPosition）。編集はその行の 1 つだけ。
        if (blank_caret_line(text, caret))
        {
            const VimBlockEdit &edit = edits.front();
            return collapsed_at(Offset{edit.range.begin.value + edit.utf8.size()});
        }
        // 行末のキャレットは前の字に付き、ほかは後ろの字に付く（VS Code の trackSelection）。
        const bool at_end = caret == text.line_end(text.line_containing(caret));
        return collapsed_at(tracked_offset(caret, edits, at_end));
    }
    // 選択の端は広がらない（NeverGrowsWhenTypingAtEdges: 始まりは後ろの字・終わりは前の字に付く）。
    const OffsetRange range = selection_range(selection);
    Offset begin = tracked_offset(range.begin, edits, false);
    const Offset end = std::max(tracked_offset(range.end, edits, true), begin);
    // 始まりの行の字下げの中（直後も含む）から始まる選択の始まりは右へ動かさない（VS Code の
    // _selectionStartColumnStaysPut）。始まりの行の後ろの編集は始まりより後ろなので、同じ行の同じ所。
    const Offset line_start = text.line_start(text.line_containing(range.begin));
    const VimBlockEdit &first = edits.front();
    if (first.range.begin == line_start && range.begin.value <= first.range.end.value &&
        begin.value > range.begin.value)
    {
        begin = range.begin;
    }
    if (selection.anchor.value <= selection.caret.value)
    {
        return Selection{begin, end};
    }
    return Selection{end, begin};
}

std::optional<OffsetRange> ordinary_indent_erased(const TextBuffer &text, Offset caret,
                                                  const VimIndent &indent)
{
    const LineNumber line = text.line_containing(caret);
    const Offset start = text.line_start(line);
    const std::size_t inside = caret.value - start.value;
    // 直前の字が空白か Tab でなければ字下げの中ではない（行頭の字下げを読まずに抜ける）。
    if (inside == 0 || !blank_before(text, caret))
    {
        return std::nullopt;
    }
    const std::string blanks = leading_indent(text, line);
    if (inside > blanks.size())
    {
        return std::nullopt;
    }
    const std::string_view before = std::string_view{blanks}.substr(0, inside);
    // 前の止まり（VS Code の prevIndentTabStop）。from は 1 桁以上（字下げの字はどれも 1 桁以上）。
    const std::size_t from = indent_cells(before, indent.tab_stop);
    const std::size_t width = vim_shift_columns(indent);
    const std::size_t wanted = (from - 1) / width * width;
    // 止まりにいちばん近い字の境（VS Code の columnFromVisibleColumn・等しければ手前）。
    std::size_t column = 0;
    std::size_t kept = 0;
    for (const char unit : before)
    {
        const std::size_t next =
            column + column_advance(static_cast<char32_t>(static_cast<unsigned char>(unit)), column,
                                    indent.tab_stop);
        if (next >= wanted)
        {
            kept += (next - wanted < wanted - column) ? 1 : 0;
            break;
        }
        column = next;
        ++kept;
    }
    if (kept >= inside)
    {
        return std::nullopt;
    }
    return OffsetRange{Offset{start.value + kept}, caret};
}
} // namespace nenenib::core
