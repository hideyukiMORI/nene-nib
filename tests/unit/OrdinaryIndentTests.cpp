// scope `--ordinary-indent`（#2250・ADR 0196 の 2026-12-10 の追補 #2250）。通常モードの Tab /
// Shift+Tab / Backspace の字下げ。正本は VS Code の TabOperation・ShiftCommand・deleteLeft
// （useTabStops）のソースで、ここはそれを Nib の値に当てた答え（core の純関数）と controller の道
// （バイト列・選択・undo 1 回・既定で今と 1 バイトも変わらない・Vim
// のモードと格子表示は今のまま）を 縛る。
#include "Column.hpp"
#include "ComposeText.hpp"
#include "Composition.hpp"
#include "DeleteDirection.hpp"
#include "DeleteText.hpp"
#include "DeleteUnit.hpp"
#include "DisplayForm.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentShift.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OrdinaryIndent.hpp"
#include "PlaceCaret.hpp"
#include "RetabFailure.hpp"
#include "Scopes.hpp"
#include "SelectDisplay.hpp"
#include "SelectEditMode.hpp"
#include "Selection.hpp"
#include "SelectionAnchoring.hpp"
#include "SelectionPresence.hpp"
#include "ShiftIndent.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextPosition.hpp"
#include "VimBlockEdit.hpp"
#include "VimIndent.hpp"
#include "VimTestSupport.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
using core::IndentShift;
using core::LineNumber;
using core::Offset;

constexpr core::VimIndent tabs_default{};
constexpr core::VimIndent spaces_four{.shift_width = 4, .expand_tab = true};
constexpr core::VimIndent tabs_four{.shift_width = 4, .expand_tab = false};

// 本文 body の全部の行に edits（上から・今の本文の座標）を当てた本文。
[[nodiscard]] std::string applied_edits(std::string body,
                                        const std::vector<core::VimBlockEdit> &edits)
{
    for (auto edit = edits.rbegin(); edit != edits.rend(); ++edit)
    {
        body.replace(edit->range.begin.value, edit->range.end.value - edit->range.begin.value,
                     edit->utf8);
    }
    return body;
}

// 行 first から last を shift に 1 段動かした本文（上限は十分）。
using Rows = std::pair<std::size_t, std::size_t>;

[[nodiscard]] std::string shifted(std::string_view body, Rows rows, IndentShift shift,
                                  const core::VimIndent &indent)
{
    const auto edits = core::ordinary_shift_edits(
        buffer_of(body), std::pair{LineNumber{rows.first}, LineNumber{rows.second}},
        core::OrdinaryShift{shift, indent}, 1U << 20U);
    return edits.has_value() ? applied_edits(std::string(body), edits.value()) : "<refused>";
}

// VS Code の _replaceJumpToNextIndent: 次の字下げの幅の倍数まで。
void verify_tab_spaces()
{
    expect(core::ordinary_tab_spaces(0, spaces_four) == 4 &&
               core::ordinary_tab_spaces(1, spaces_four) == 3 &&
               core::ordinary_tab_spaces(4, spaces_four) == 4 &&
               core::ordinary_tab_spaces(7, spaces_four) == 1,
           "Tab puts spaces up to the next multiple of the indent width");
    core::VimIndent zero = spaces_four;
    zero.shift_width = 0;
    expect(core::ordinary_tab_spaces(3, zero) == 5, "shiftwidth 0 reads the Tab width 8");
    expect(core::ordinary_blank_line_indent("", spaces_four) == std::string(4, ' ') &&
               core::ordinary_blank_line_indent("  ", spaces_four) == std::string(4, ' ') &&
               core::ordinary_blank_line_indent("\t", spaces_four) == std::string(4, ' ') &&
               !core::ordinary_blank_line_indent("     ", spaces_four).has_value() &&
               !core::ordinary_blank_line_indent("  ", tabs_default).has_value(),
           "a blank line not starting with one level becomes one level (spaces only)");
}

// VS Code の ShiftCommand（useTabStops）: 字下げの桁を止まりへ丸めて 1 段。空白で字下げは字下げの
// 幅の止まり、Tab で字下げは Tab の幅（8）の止まりで Tab だけの列。
void verify_shift_edits()
{
    expect(shifted("x", Rows{1, 1}, IndentShift::deeper, spaces_four) == "    x" &&
               shifted("  x", Rows{1, 1}, IndentShift::deeper, spaces_four) == "    x" &&
               shifted("\tx", Rows{1, 1}, IndentShift::deeper, spaces_four) ==
                   std::string(12, ' ') + "x",
           "spaces: deeper rounds up to the next stop of the indent width");
    expect(shifted("      x", Rows{1, 1}, IndentShift::shallower, spaces_four) == "    x" &&
               shifted("  x", Rows{1, 1}, IndentShift::shallower, spaces_four) == "x" &&
               shifted("\tx", Rows{1, 1}, IndentShift::shallower, spaces_four) == "    x",
           "spaces: shallower rounds down to the previous stop");
    expect(shifted("x", Rows{1, 1}, IndentShift::deeper, tabs_four) == "\tx" &&
               shifted("    x", Rows{1, 1}, IndentShift::deeper, tabs_four) == "\tx" &&
               shifted("\t\tx", Rows{1, 1}, IndentShift::shallower, tabs_four) == "\tx" &&
               shifted("   x", Rows{1, 1}, IndentShift::shallower, tabs_four) == "x" &&
               shifted("\t  x", Rows{1, 1}, IndentShift::shallower, tabs_four) == "\tx",
           "tabs: the stops are the Tab width and the indent is Tabs only");
    expect(shifted("a\n\n  \nb", Rows{1, 4}, IndentShift::deeper, spaces_four) ==
               "    a\n\n    \n    b",
           "several lines skip the empty line and indent a blank line");
    expect(shifted("", Rows{1, 1}, IndentShift::deeper, spaces_four) == "    ",
           "one line indents even an empty line");
    expect(shifted("a\n\nb", Rows{1, 3}, IndentShift::shallower, spaces_four) == "a\n\nb",
           "shallower leaves lines without an indent");
    const auto tight =
        core::ordinary_shift_edits(buffer_of("a\nb"), std::pair{LineNumber{1}, LineNumber{2}},
                                   core::OrdinaryShift{IndentShift::deeper, spaces_four}, 10);
    expect(!tight.has_value() && tight.error() == core::RetabFailure::too_large,
           "a document that would pass the limit is refused");
    core::VimIndent huge = spaces_four;
    huge.shift_width = 2147483647;
    const auto wide =
        core::ordinary_shift_edits(buffer_of("a"), std::pair{LineNumber{1}, LineNumber{1}},
                                   core::OrdinaryShift{IndentShift::deeper, huge}, 1024);
    expect(!wide.has_value(), "a huge indent width is refused before the spaces are made");
}

[[nodiscard]] core::Selection selection_after(std::string_view body, core::Selection selection,
                                              Rows rows, IndentShift shift)
{
    const auto text = buffer_of(body);
    const auto edits =
        core::ordinary_shift_edits(text, std::pair{LineNumber{rows.first}, LineNumber{rows.second}},
                                   core::OrdinaryShift{shift, spaces_four}, 1U << 20U);
    return core::ordinary_shifted_selection(text, selection, edits.value());
}

[[nodiscard]] core::Selection selected(std::size_t anchor, std::size_t caret)
{
    return core::Selection{Offset{anchor}, Offset{caret}};
}

// VS Code の追跡の規則（nodeAcceptEdit）と computeCursorState。
void verify_shifted_selection()
{
    expect(selection_after("a\nb\nc", selected(0, 4), Rows{1, 2}, IndentShift::deeper) ==
               selected(0, 12),
           "a selection from a line start keeps its start and its end at the next line start");
    expect(selection_after("a\nb\nc", selected(4, 0), Rows{1, 2}, IndentShift::deeper) ==
               selected(12, 0),
           "a backward selection keeps its direction");
    expect(selection_after("a\nbc", selected(1, 3), Rows{1, 2}, IndentShift::deeper) ==
               selected(5, 11),
           "ends after the indent move with the text");
    expect(selection_after("        ab", selected(9, 9), Rows{1, 1}, IndentShift::shallower) ==
               selected(5, 5),
           "the caret after the indent stays on its character");
    expect(selection_after("        x", selected(2, 2), Rows{1, 1}, IndentShift::shallower) ==
               selected(2, 2),
           "a caret inside the kept part of the indent keeps its byte");
    expect(selection_after("        x", selected(6, 6), Rows{1, 1}, IndentShift::shallower) ==
               selected(4, 4),
           "a caret inside the removed part goes to the end of the new indent");
    expect(selection_after("      ", selected(2, 2), Rows{1, 1}, IndentShift::shallower) ==
               selected(4, 4),
           "on a blank line the caret goes to the end of the new indent");
    expect(selection_after("  x\ny", selected(1, 5), Rows{1, 2}, IndentShift::deeper) ==
               selected(1, 11),
           "a start inside the first indent stays put");
}

// VS Code の getDeleteLeftRange（useTabStops）: 行頭の字下げの中なら前の止まりにいちばん近い字の境
// まで。
void verify_indent_erased()
{
    const auto erased = [](std::string_view body, std::size_t caret, const core::VimIndent &indent)
    {
        const auto range = core::ordinary_indent_erased(buffer_of(body), Offset{caret}, indent);
        return range.has_value() ? std::pair{range.value().begin.value, range.value().end.value}
                                 : std::pair{caret, caret};
    };
    expect(erased("        x", 8, spaces_four) == std::pair<std::size_t, std::size_t>{4, 8} &&
               erased("      ", 6, spaces_four) == std::pair<std::size_t, std::size_t>{4, 6} &&
               erased("    ", 2, spaces_four) == std::pair<std::size_t, std::size_t>{0, 2},
           "Backspace in the indent goes back to the previous stop");
    expect(erased("  \tx", 3, spaces_four) == std::pair<std::size_t, std::size_t>{2, 3},
           "the stop inside a Tab takes the nearer edge of the Tab (the earlier one on a tie)");
    expect(erased("  x ", 4, spaces_four) == std::pair<std::size_t, std::size_t>{4, 4} &&
               erased("x", 0, spaces_four) == std::pair<std::size_t, std::size_t>{0, 0},
           "outside the indent and at the line start it is the one-character Backspace");
    core::VimIndent narrow = spaces_four;
    narrow.shift_width = 2;
    expect(erased("\t", 1, narrow) == std::pair<std::size_t, std::size_t>{1, 1},
           "a stop nearer to the caret than to the Tab start falls back to one character");
}

void open_ordinary(Editing &editing, std::string body, std::string_view settings)
{
    open_vim_document(editing, std::move(body));
    if (!settings.empty())
    {
        vim_normal(editing.controller(), settings);
    }
    applied(editing.controller(), app::SelectEditMode{core::EditMode::ordinary});
}

void place(app::EditorController &controller, std::size_t line, std::size_t column)
{
    applied(controller, app::PlaceCaret{core::TextPosition{LineNumber{line}, core::Column{column}},
                                        core::SelectionAnchoring::collapse});
}

void select(app::EditorController &controller, std::pair<std::size_t, std::size_t> anchor,
            std::pair<std::size_t, std::size_t> caret)
{
    place(controller, anchor.first, anchor.second);
    applied(controller,
            app::PlaceCaret{core::TextPosition{LineNumber{caret.first}, core::Column{caret.second}},
                            core::SelectionAnchoring::extend});
}

// 既定（Tab で字下げ・幅 8）の選択なしの Tab と Backspace は今の InsertText / DeleteText と同じ
// バイト列とキャレット（受け入れ条件・1 バイトも変えない）。
void verify_default_unchanged()
{
    constexpr std::array<std::string_view, 4> bodies{"abc", "  ", "        x\n\ty", "\t  \t"};
    for (const std::string_view body : bodies)
    {
        for (std::size_t column = 1; column <= 4; ++column)
        {
            Editing before;
            Editing after;
            open_ordinary(before, std::string(body), "");
            open_ordinary(after, std::string(body), "");
            place(before.controller(), 1, column);
            place(after.controller(), 1, column);
            applied(before.controller(), app::InsertText{std::string("\t")});
            applied(after.controller(), app::ShiftIndent{IndentShift::deeper});
            expect(whole_vim_body(before.controller()) == whole_vim_body(after.controller()) &&
                       before.controller().frame().caret.position ==
                           after.controller().frame().caret.position,
                   "the default Tab key is the same as typing a Tab");
            const app::DeleteText erase{core::DeleteDirection::backward,
                                        core::DeleteUnit::character};
            applied(before.controller(), erase);
            applied(after.controller(), erase);
            applied(before.controller(), erase);
            applied(after.controller(), erase);
            expect(whole_vim_body(before.controller()) == whole_vim_body(after.controller()),
                   "the default Backspace removes one character");
        }
    }
    Editing erased;
    open_ordinary(erased, "        x", "");
    place(erased.controller(), 1, 9);
    applied(erased.controller(),
            app::DeleteText{core::DeleteDirection::backward, core::DeleteUnit::character});
    expect(whole_vim_body(erased.controller()) == "       x",
           "with Tabs the Backspace in an indent of spaces still removes one space (#2250)");
}

// 空白で字下げ（:set sw=4 et）の Tab と Backspace（決定 1・3）。
void verify_spaces_keys()
{
    Editing editing;
    open_ordinary(editing, "ab\n  \nxy", ":set sw=4 et<CR>");
    auto &controller = editing.controller();
    place(controller, 1, 3);
    applied(controller, app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(controller) == "ab  \n  \nxy" && caret_at(controller.frame(), 1, 5),
           "Tab puts spaces up to the next stop of the indent width");
    place(controller, 2, 1);
    applied(controller, app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(controller) == "ab  \n    \nxy" && caret_at(controller.frame(), 2, 5),
           "Tab on a blank line not starting with one level makes it one level");
    applied(controller,
            app::DeleteText{core::DeleteDirection::backward, core::DeleteUnit::character});
    expect(whole_vim_body(controller) == "ab  \n\nxy", "Backspace in the indent removes one level");
    select(controller, {3, 1}, {3, 2});
    applied(controller, app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(controller) == "ab  \n\n    y" && caret_at(controller.frame(), 3, 5),
           "a selection inside one line is replaced with the spaces up to the next stop");
    applied(controller, app::ShiftIndent{IndentShift::shallower});
    expect(whole_vim_body(controller) == "ab  \n\ny" && caret_at(controller.frame(), 3, 1),
           "Shift+Tab without a selection takes one level off the caret line");
    applied(controller, app::ShiftIndent{IndentShift::shallower});
    expect(whole_vim_body(controller) == "ab  \n\ny",
           "Shift+Tab on a line without an indent changes nothing");
}

// 選んだ行の Tab / Shift+Tab（決定 2）。2 行以上・1
// 行の全体は行を動かし、行頭で終わる選択はその行を 含めない。選択の形は VS Code のまま。undo は 1
// 回。
void verify_selected_lines()
{
    Editing editing;
    open_ordinary(editing, "a\n\n  b\nc", ":set sw=4 et<CR>");
    auto &controller = editing.controller();
    select(controller, {1, 1}, {4, 1});
    applied(controller, app::ShiftIndent{IndentShift::deeper});
    const auto frame = controller.frame();
    expect(whole_vim_body(controller) == "    a\n\n    b\nc" && caret_at(frame, 4, 1) &&
               frame.lines.at(0).selection.presence == core::SelectionPresence::present &&
               frame.lines.at(0).selection.begin == core::Column{1},
           "Tab indents the selected lines, skips the empty line, keeps the same lines selected");
    applied(controller, app::ShiftIndent{IndentShift::shallower});
    expect(whole_vim_body(controller) == "a\n\nb\nc", "Shift+Tab takes one level off them");
    applied(controller, app::HistoryAction{core::HistoryDirection::undo});
    expect(whole_vim_body(controller) == "    a\n\n    b\nc", "one undo takes back one Shift+Tab");
    applied(controller, app::HistoryAction{core::HistoryDirection::undo});
    expect(whole_vim_body(controller) == "a\n\n  b\nc", "one more undo takes back the Tab");
    select(controller, {4, 1}, {4, 2});
    applied(controller, app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(controller) == "a\n\n  b\n    c",
           "a selection of the whole line indents the line");
    Editing tabs;
    open_ordinary(tabs, "a\nb", ":set sw=4<CR>");
    select(tabs.controller(), {1, 1}, {2, 2});
    applied(tabs.controller(), app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(tabs.controller()) == "\ta\n\tb",
           "with Tabs the selected lines get one Tab each");
}

// Vim のモードは engine の道（意図は届かない）・変換中と格子表示は今の Tab の 1 文字のまま。
void verify_kept_paths()
{
    Editing vim;
    open_vim_document(vim, "ab");
    vim_normal(vim.controller(), ":set sw=4 et<CR>");
    applied(vim.controller(), app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(vim.controller()) == "ab", "the intent does nothing in the Vim mode");
    Editing composing;
    open_ordinary(composing, "ab", ":set sw=4 et<CR>");
    place(composing.controller(), 1, 3);
    applied(composing.controller(), app::ComposeText{core::Composition{"k", {}, Offset{1}}});
    applied(composing.controller(), app::ShiftIndent{IndentShift::shallower});
    expect(whole_vim_body(composing.controller()) == "ab\t",
           "while composing the key stays the Tab character");
    Editing grid;
    open_ordinary(grid, "ab", ":set sw=4 et<CR>");
    applied(grid.controller(), app::SelectDisplay{core::DisplayForm::grid});
    place(grid.controller(), 1, 3);
    applied(grid.controller(), app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(grid.controller()) == "ab\t", "the grid display keeps the Tab character");
}
} // namespace

void verify_ordinary_indent_scope()
{
    verify_tab_spaces();
    verify_shift_edits();
    verify_shifted_selection();
    verify_indent_erased();
    verify_default_unchanged();
    verify_spaces_keys();
    verify_selected_lines();
    verify_kept_paths();
}
} // namespace nenenib::tests
