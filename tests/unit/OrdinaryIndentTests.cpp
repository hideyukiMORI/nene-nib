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
#include "GiantLine.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentShift.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OrdinaryIndent.hpp"
#include "PaneFrame.hpp"
#include "PlaceCaret.hpp"
#include "RetabFailure.hpp"
#include "Scopes.hpp"
#include "SelectDisplay.hpp"
#include "SelectEditMode.hpp"
#include "Selection.hpp"
#include "SelectionAnchoring.hpp"
#include "SelectionPresence.hpp"
#include "ShiftIndent.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextPosition.hpp"
#include "VimBlockEdit.hpp"
#include "VimIndent.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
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

// 追跡の端（nodeAcceptEdit）: 字を入れるだけの編集の頭・置き換えで残る長さのちょうど端・消した
// 区間の終わり。編集の無い送りは選択を変えない。
void verify_tracked_edges()
{
    expect(selection_after("a\nb\nc", selected(0, 2), Rows{1, 2}, IndentShift::deeper) ==
               selected(0, 6),
           "a selection end at the start of a shifted line stays before the inserted indent");
    expect(selection_after("        x", selected(4, 4), Rows{1, 1}, IndentShift::shallower) ==
               selected(4, 4),
           "a caret at the end of the kept indent stays where it was");
    expect(selection_after("\tx", selected(1, 1), Rows{1, 1}, IndentShift::deeper) ==
               selected(12, 12),
           "a caret after a Tab replaced by spaces moves with its character");
    expect(selection_after("        x", selected(0, 8), Rows{1, 1}, IndentShift::shallower) ==
               selected(0, 4),
           "a selection end at the end of the removed indent goes to the end of the new indent");
    expect(selection_after("x", selected(0, 1), Rows{1, 1}, IndentShift::shallower) ==
               selected(0, 1),
           "a shift that makes no edit keeps the selection");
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
               erased("x", 0, spaces_four) == std::pair<std::size_t, std::size_t>{0, 0} &&
               erased("ab", 2, spaces_four) == std::pair<std::size_t, std::size_t>{2, 2},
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

// 起点 aa7edda7 の振る舞いを定数で書いた表。選択なしの Tab を 1 回、Backspace を 1 回、もう 1 回
// 押した後の本文と、Tab の後のキャレット（行・桁）。Tab は Tab の 1 文字をキャレットに入れ、
// Backspace は直前の 1 文字を消す（字下げの中でも止まりまで消さない）。
// 型は 1 ファイル 1 つ（CPP-011）なので tuple の別名で書く。
using DefaultKeys = std::tuple<std::string_view, std::pair<std::size_t, std::size_t>,
                               std::string_view, std::size_t, std::string_view, std::string_view>;

constexpr std::array<DefaultKeys, 7> default_keys{{
    {"abc", {1, 1}, "\tabc", 2, "abc", "abc"},
    {"abc", {1, 3}, "ab\tc", 4, "abc", "ac"},
    {"  ", {1, 3}, "  \t", 4, "  ", " "},
    {"        x\n\ty", {1, 5}, "    \t    x\n\ty", 6, "        x\n\ty", "       x\n\ty"},
    {"        x\n\ty", {2, 2}, "        x\n\t\ty", 3, "        x\n\ty", "        x\ny"},
    {"\t  \t", {1, 3}, "\t \t \t", 4, "\t  \t", "\t \t"},
    {"        x", {1, 9}, "        \tx", 10, "        x", "       x"},
}};

// 既定（Tab で字下げ・幅 8）の選択なしの Tab と Backspace は起点と 1 バイトも変わらない（受け入れ
// 条件）。比べる先は上の定数で、新しい道どうしを比べない（#2250 のレビュー m1）。
void verify_default_unchanged()
{
    const app::DeleteText erase{core::DeleteDirection::backward, core::DeleteUnit::character};
    for (const auto &[body, caret, tabbed, column, once, twice] : default_keys)
    {
        Editing editing;
        open_ordinary(editing, std::string(body), "");
        auto &controller = editing.controller();
        place(controller, caret.first, caret.second);
        applied(controller, app::ShiftIndent{IndentShift::deeper});
        expect(whole_vim_body(controller) == tabbed &&
                   caret_at(controller.frame(), caret.first, column),
               "the default Tab key types one Tab at the caret");
        applied(controller, erase);
        expect(whole_vim_body(controller) == once,
               "the default Backspace removes the Tab just typed");
        applied(controller, erase);
        expect(whole_vim_body(controller) == twice,
               "the default Backspace removes one character even in an indent");
    }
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

// 本文の形（#2250 のレビュー m2 の 2）: CRLF の行・改行の無い最後の行・全角と結合文字の後の Tab・
// 幅 0（Tab の幅 8 に従う）。
void verify_text_shapes()
{
    Editing crlf;
    open_ordinary(crlf, "a\r\n  b\r\n  \r\nc", ":set sw=4 et<CR>");
    auto &lines = crlf.controller();
    select(lines, {1, 1}, {3, 1});
    applied(lines, app::ShiftIndent{IndentShift::deeper});
    expect(lines.text().text() == "    a\r\n    b\r\n  \r\nc",
           "CRLF lines keep their line ends and the line ending at the start is left out");
    place(lines, 2, 5);
    applied(lines, app::DeleteText{core::DeleteDirection::backward, core::DeleteUnit::character});
    expect(lines.text().text() == "    a\r\nb\r\n  \r\nc", "Backspace in a CRLF indent");
    place(lines, 3, 3);
    applied(lines, app::ShiftIndent{IndentShift::deeper});
    expect(lines.text().text() == "    a\r\nb\r\n    \r\nc" && caret_at(lines.frame(), 3, 5),
           "Tab on a blank CRLF line makes one level without touching the line end");
    Editing last;
    open_ordinary(last, "a\n  b", ":set sw=4 et<CR>");
    select(last.controller(), {2, 1}, {2, 4});
    applied(last.controller(), app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(last.controller()) == "a\n    b",
           "the whole last line without a line end is a whole line");
    applied(last.controller(), app::ShiftIndent{IndentShift::shallower});
    applied(last.controller(), app::ShiftIndent{IndentShift::shallower});
    expect(whole_vim_body(last.controller()) == "a\nb", "Shift+Tab on the last line");
    Editing wide;
    open_ordinary(wide, "\xE3\x81\x82\ne\xCC\x81", ":set sw=4 et<CR>");
    place(wide.controller(), 1, 2);
    applied(wide.controller(), app::ShiftIndent{IndentShift::deeper});
    place(wide.controller(), 2, 3);
    applied(wide.controller(), app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(wide.controller()) == "\xE3\x81\x82  \ne\xCC\x81   ",
           "a wide character takes two columns and a combining mark none");
    Editing zero;
    open_ordinary(zero, "x", ":set sw=0 et<CR>");
    applied(zero.controller(), app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(zero.controller()) == "        x",
           "shiftwidth 0 takes the Tab width 8 on the key too");
}

// Tab で字下げ（既定）の選んだ行の Shift+Tab と選択の追跡（レビュー m2 の 6）、始まりの行が飛ばさ
// れる選択（m2 の 7）。
void verify_tabs_selection()
{
    Editing editing;
    open_ordinary(editing, "\t\tx\n\ty\nz", "");
    auto &controller = editing.controller();
    select(controller, {1, 1}, {2, 3});
    applied(controller, app::ShiftIndent{IndentShift::shallower});
    const auto frame = controller.frame();
    expect(whole_vim_body(controller) == "\tx\ny\nz" && caret_at(frame, 2, 2) &&
               frame.lines.at(0).selection.presence == core::SelectionPresence::present &&
               frame.lines.at(0).selection.begin == core::Column{1},
           "Shift+Tab with Tabs takes one Tab off each line and keeps the selection");
    applied(controller, app::ShiftIndent{IndentShift::deeper});
    expect(whole_vim_body(controller) == "\t\tx\n\ty\nz" && caret_at(controller.frame(), 2, 3),
           "Tab puts them back and the caret stays after the same character");
    expect(selection_after("\n  b", selected(0, 4), Rows{1, 2}, IndentShift::deeper) ==
               selected(0, 6),
           "an empty first line is skipped and the start stays");
    expect(selection_after("a\n    b", selected(1, 7), Rows{1, 2}, IndentShift::shallower) ==
               selected(1, 3),
           "a first line without an indent is skipped on Shift+Tab");
}

// redo と、Vim の `u` の戻り先（Edit.restore・ADR 0052）とマーク（レビュー m2 の 3）。
void verify_history_and_marks()
{
    Editing editing;
    open_ordinary(editing, "a\n      bc\nd", ":set sw=4 et<CR>");
    auto &controller = editing.controller();
    select(controller, {1, 1}, {3, 1});
    applied(controller, app::ShiftIndent{IndentShift::deeper});
    applied(controller, app::HistoryAction{core::HistoryDirection::undo});
    applied(controller, app::HistoryAction{core::HistoryDirection::redo});
    expect(whole_vim_body(controller) == "    a\n        bc\nd", "Ctrl+Y redoes the shift");
    place(controller, 2, 10);
    applied(controller, app::ShiftIndent{IndentShift::shallower});
    expect(whole_vim_body(controller) == "    a\n    bc\nd" && caret_at(controller.frame(), 2, 6),
           "Shift+Tab keeps the caret on its character");
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    vim_replay(controller, "u");
    expect(whole_vim_body(controller) == "    a\n        bc\nd" &&
               caret_at(controller.frame(), 2, 10),
           "u puts the caret back where it was before Shift+Tab (Edit.restore)");
    Editing marked;
    open_vim_document(marked, "a\n    bc\nd");
    vim_replay(marked.controller(), ":set sw=4 et<CR>2G$mc");
    applied(marked.controller(), app::SelectEditMode{core::EditMode::ordinary});
    select(marked.controller(), {1, 1}, {3, 1});
    applied(marked.controller(), app::ShiftIndent{IndentShift::deeper});
    applied(marked.controller(), app::SelectEditMode{core::EditMode::vim});
    vim_replay(marked.controller(), "gg`c");
    expect(marked.controller().frame().caret.position.line == LineNumber{2},
           "a mark inside the shifted lines stays on its line");
}

[[nodiscard]] const app::PaneFrame *other_pane(const app::EditorFrame &frame)
{
    return frame.other.has_value() ? std::get_if<app::PaneFrame>(&frame.other.value()) : nullptr;
}

// もう 1 つの枠のキャレットが line 行目の column 桁で、先頭行が top か。
[[nodiscard]] bool other_at(const app::EditorFrame &frame, std::size_t line, std::size_t column,
                            std::size_t top)
{
    const auto *other = other_pane(frame);
    return other != nullptr && other->caret.position.line.value == line &&
           other->caret.position.column.value == column && other->first_visible.value == top;
}

// 5 行目のキャレットと 3〜5 行目の先頭行を持つもう 1 つの枠を作り、操作中の枠は先頭へ戻す。
[[nodiscard]] std::size_t split_on_line_five(Editing &editing)
{
    static_cast<void>(editing.controller().apply(app::VisibleLines{3}));
    place(editing.controller(), 5, 2);
    static_cast<void>(editing.controller().apply(app::SplitPane{core::SplitLayout::vertical}));
    place(editing.controller(), 1, 1);
    const app::EditorFrame frame = editing.controller().frame();
    const auto *other = other_pane(frame);
    return other == nullptr ? 0 : other->first_visible.value;
}

// もう 1 つの枠のキャレットと先頭行は同じ字に残る（FormattingPieces の道・レビュー m2 の 3）。
void verify_other_pane()
{
    Editing editing;
    open_ordinary(editing, "\tA\nx1\nx2\nx3\nxy5\nx6\nx7\nx8\n\tB", "");
    auto &controller = editing.controller();
    const std::size_t top = split_on_line_five(editing);
    expect(top > 2 && top <= 5, "the other pane starts between the first and last lines");
    select(controller, {1, 1}, {9, 3});
    const auto done = controller.apply_frame(app::ShiftIndent{IndentShift::deeper});
    expect(other_at(done, 5, 3, top), "Tab on the lines keeps the other pane on its character");
    const auto undone = controller.apply_frame(app::HistoryAction{core::HistoryDirection::undo});
    expect(other_at(undone, 5, 2, top), "Ctrl+Z keeps the other pane on its character");
    const auto redone = controller.apply_frame(app::HistoryAction{core::HistoryDirection::redo});
    expect(other_at(redone, 5, 3, top), "Ctrl+Y keeps the other pane on its character");
}

[[nodiscard]] std::string message_of(app::EditorController &controller)
{
    const auto &message = controller.frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

// 幅を上限より大きくした文書で、anchor から caret までを選んで Tab を押した後に、本文が変わらず
// 上限の知らせが出ているか。
[[nodiscard]] bool refused_at_limit(std::pair<std::size_t, std::size_t> anchor,
                                    std::pair<std::size_t, std::size_t> caret)
{
    Editing editing;
    open_ordinary(editing, "ab\n  \nc", ":set sw=2000000000 et<CR>");
    auto &controller = editing.controller();
    select(controller, anchor, caret);
    applied(controller, app::ShiftIndent{IndentShift::deeper});
    // 知らせは次の意図で消えるので、本文を読む（whole_vim_body は意図を送る）前に読む。
    const bool noticed = message_of(controller).starts_with("字下げを変えた後の文書は ");
    return noticed && controller.text().text() == "ab\n  \nc";
}

// 文書の上限の知らせ（レビュー m2 の 4）。Tab の 3 つの道（空白・空白だけの行・行を動かす）のどれ
// も本文を変えずに F1 の操作と同じ知らせを出す。
void verify_limit_notice()
{
    expect(refused_at_limit({1, 3}, {1, 3}), "Tab with spaces past the limit is refused");
    expect(refused_at_limit({2, 3}, {2, 3}), "Tab on a blank line past the limit is refused");
    expect(refused_at_limit({1, 1}, {3, 2}), "Tab on the selected lines past the limit is refused");
}

// 変換中と格子表示の Backspace は 1 文字消し、格子表示の Shift+Tab は Tab の 1 文字（レビュー m2
// の 5）。変換中は Tab で字下げの controller と同じ答え（起点で値に依らなかった道）と比べる。
void verify_kept_backspace()
{
    const app::DeleteText erase{core::DeleteDirection::backward, core::DeleteUnit::character};
    Editing grid;
    open_ordinary(grid, "        x", ":set sw=4 et<CR>");
    applied(grid.controller(), app::SelectDisplay{core::DisplayForm::grid});
    place(grid.controller(), 1, 9);
    applied(grid.controller(), erase);
    expect(whole_vim_body(grid.controller()) == "       x",
           "the grid display keeps the one-character Backspace");
    applied(grid.controller(), app::ShiftIndent{IndentShift::shallower});
    expect(whole_vim_body(grid.controller()) == "       \tx",
           "the grid display keeps Shift+Tab as the Tab character");
    Editing spaces;
    Editing tabs;
    open_ordinary(spaces, "        x", ":set sw=4 et<CR>");
    open_ordinary(tabs, "        x", "");
    for (Editing *editing : {&spaces, &tabs})
    {
        place(editing->controller(), 1, 9);
        applied(editing->controller(), app::ComposeText{core::Composition{"k", {}, Offset{1}}});
        applied(editing->controller(), erase);
    }
    expect(whole_vim_body(spaces.controller()) == whole_vim_body(tabs.controller()) &&
               spaces.controller().frame().caret.position ==
                   tabs.controller().frame().caret.position,
           "while composing Backspace does not erase an indent level");
}

// 巨大な行の問いに「いいえ」と答えた文書（窓の形）は新しい形で動く（レビュー m4）。
void verify_giant_line_window()
{
    const std::string giant(core::giant_line_threshold + 1, 'x');
    Editing editing;
    open_ordinary(editing, "    " + giant + "\nb", ":set sw=4 et<CR>");
    auto &controller = editing.controller();
    expect(controller.frame().display == core::DisplayForm::text,
           "the giant line document is shown as text");
    place(controller, 1, 5);
    applied(controller,
            app::DeleteText{core::DeleteDirection::backward, core::DeleteUnit::character});
    expect(controller.text().text() == giant + "\nb", "Backspace takes one level off");
    applied(controller, app::ShiftIndent{IndentShift::deeper});
    expect(controller.text().text() == "    " + giant + "\nb" && caret_at(controller.frame(), 1, 5),
           "Tab at the line start puts one level of spaces");
    place(controller, 1, giant.size() + 5);
    applied(controller, app::ShiftIndent{IndentShift::deeper});
    expect(controller.text().text() == "    " + giant + "   \nb",
           "Tab at the end of the giant line counts its columns");
    applied(controller, app::ShiftIndent{IndentShift::shallower});
    expect(controller.text().text() == giant + "   \nb", "Shift+Tab takes one level off");
}
} // namespace

void verify_ordinary_indent_scope()
{
    verify_tab_spaces();
    verify_shift_edits();
    verify_shifted_selection();
    verify_tracked_edges();
    verify_indent_erased();
    verify_default_unchanged();
    verify_spaces_keys();
    verify_selected_lines();
    verify_kept_paths();
    verify_text_shapes();
    verify_tabs_selection();
    verify_history_and_marks();
    verify_other_pane();
    verify_limit_notice();
    verify_kept_backspace();
    verify_giant_line_window();
}
} // namespace nenenib::tests
