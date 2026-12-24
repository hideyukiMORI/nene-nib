// scope `--retab`（#2231・ADR 0196 の 2026-12-09 の追補）。字下げを Tab ⇔ 空白に作り直す core の
// 純関数（vim_retabbed_line・indent_reformed・indent_reform_edits）と、`:retab` の字面、F1 の操作
// （RetabIndent）を controller の道で確かめる。`:retab` の本文とキャレットと `u` の答えの正本は
// fixture（`retab-`・Vim 9.1 の実測）で、ここは fixture にできない形（知らせ・断る形・上限・F1 の
// 操作・同じバイト列の行の変更の印）を見る。
#include "Column.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "ExFailure.hpp"
#include "ExLineCommand.hpp"
#include "ExLineVerb.hpp"
#include "ExLinesRequest.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentForm.hpp"
#include "IndentReform.hpp"
#include "LineNumber.hpp"
#include "MoveCaret.hpp"
#include "Offset.hpp"
#include "PaneFrame.hpp"
#include "PlaceCaret.hpp"
#include "Retab.hpp"
#include "RetabFailure.hpp"
#include "RetabIndent.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "Selection.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextPosition.hpp"
#include "VimEditorView.hpp"
#include "VimNoEffect.hpp"
#include "VimRepeatFailure.hpp"
#include "VimStep.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
using core::IndentForm;
using core::IndentReform;
using core::LineNumber;

[[nodiscard]] std::string retabbed(std::string_view line, bool bang, bool expand_tab)
{
    return core::vim_retabbed_line(line, bang, expand_tab,
                                   {core::TabStop::standard(), core::TabStop::standard()})
        .value_or(std::string{"<none>"});
}

// Vim の ex_retab の 1 行（D:/NeNeNib/temp/2231-retab/probe.py で Vim 9.1.0004 を実測した形）。
void verify_vim_retabbed_line()
{
    expect(retabbed("    \tx", false, false) == "\tx" &&
               retabbed("a  \tb", false, false) == "a\tb" &&
               retabbed("x \t", false, false) == "x\t",
           "noexpandtab rebuilds a blank run holding a Tab anywhere in the line");
    expect(retabbed("\t  x", false, false) == "\t  x",
           "a run that rebuilds to the same bytes is still replaced (Vim counts it a change)");
    expect(retabbed("        x", false, false) == "<none>" &&
               retabbed("x", false, false) == "<none>",
           "without ! a run of spaces only is left alone");
    expect(retabbed("        x", true, false) == "\tx" &&
               retabbed("a  b", true, false) == "<none>" && retabbed(" x", true, false) == "<none>",
           "! turns two or more spaces into Tabs only when the run gets shorter");
    expect(retabbed("\tx", false, true) == "        x" &&
               retabbed("a\tb", false, true) == "a       b" &&
               retabbed("\tx", true, true) == "        x",
           "expandtab turns every run holding a Tab into spaces of the same columns");
    expect(retabbed("あ\tb", false, true) == "あ      b",
           "a wide character takes two columns before the Tab stop");
}

[[nodiscard]] std::string reformed(std::string_view indent, IndentForm form, std::size_t width)
{
    return core::indent_reformed(indent, IndentReform{form, width});
}

// F1 の操作は段で数える（#2231 のレビュー M1 の裁定）。字下げの中の Tab は 1 つで 1 段、空白は
// 桁 ÷ 幅が段で余りは空白。Tab にするは段の Tab ＋ 余り、空白にするは段 × 幅 ＋ 余りの空白。
void verify_indent_reformed()
{
    expect(reformed("\t", IndentForm::tabs, 4) == "\t" &&
               reformed("\t\t", IndentForm::tabs, 4) == "\t\t" &&
               reformed("\t", IndentForm::tabs, 3) == "\t" &&
               reformed("\t\t", IndentForm::tabs, 16) == "\t\t",
           "a Tab is one level whatever the width, so Tabs stay Tabs");
    expect(reformed("\t", IndentForm::spaces, 4) == "    " &&
               reformed("\t  ", IndentForm::spaces, 4) == std::string(6, ' ') &&
               reformed("\t", IndentForm::spaces, 8) == std::string(8, ' '),
           "spaces puts the width for each Tab and keeps the remainder");
    expect(reformed(std::string(8, ' '), IndentForm::tabs, 4) == "\t\t" &&
               reformed(std::string(6, ' '), IndentForm::tabs, 4) == "\t  " &&
               reformed("  \t", IndentForm::tabs, 4) == "\t  " &&
               reformed("  \t", IndentForm::spaces, 4) == std::string(6, ' ') &&
               reformed("    \t", IndentForm::tabs, 8) == "\t    " &&
               reformed("  \t      ", IndentForm::tabs, 4) == "\t\t\t",
           "spaces before or after a Tab count by the width and the remainder stays spaces");
    expect(reformed("", IndentForm::tabs, 4).empty() && reformed("", IndentForm::spaces, 4).empty(),
           "an empty indent stays empty");
    constexpr std::array<std::string_view, 7> indents{
        {"\t", "    ", "\t  ", "  \t", "      \t   ", "\t\t ", "         "}};
    constexpr std::array<std::size_t, 4> widths{{2, 3, 4, 8}};
    bool steady = true;
    bool kept = true;
    for (const std::string_view indent : indents)
    {
        for (const std::size_t width : widths)
        {
            const std::string tabs = reformed(indent, IndentForm::tabs, width);
            const std::string spaces = reformed(indent, IndentForm::spaces, width);
            steady = steady && reformed(tabs, IndentForm::tabs, width) == tabs &&
                     reformed(spaces, IndentForm::spaces, width) == spaces;
            kept = kept && reformed(spaces, IndentForm::tabs, width) == tabs &&
                   reformed(tabs, IndentForm::spaces, width) == spaces;
        }
    }
    expect(steady, "applying the same form twice changes nothing");
    expect(kept, "spaces then Tabs and Tabs then spaces keep the number of levels");
}

[[nodiscard]] core::TextBuffer buffer_of(std::string text)
{
    return core::TextBuffer::from_utf8(std::move(text)).value();
}

void verify_indent_reform_edits()
{
    const auto text = buffer_of("\tA\n    B\nC\tD\n  \tE");
    const auto lines = std::pair{LineNumber{1}, LineNumber{4}};
    const auto spaces =
        core::indent_reform_edits(text, lines, IndentReform{IndentForm::spaces, 4}, 1024);
    expect(spaces.has_value() && spaces.value().size() == 2 &&
               spaces.value().front().range.begin.value == 0 &&
               spaces.value().front().range.end.value == 1 &&
               spaces.value().front().utf8 == std::string(4, ' ') &&
               spaces.value().back().range.begin.value == 13 &&
               spaces.value().back().range.end.value == 16 &&
               spaces.value().back().utf8 == std::string(6, ' '),
           "only the lines whose indent changes are edited, the Tab inside a line is kept");
    const auto none = core::indent_reform_edits(text, std::pair{LineNumber{2}, LineNumber{3}},
                                                IndentReform{IndentForm::spaces, 4}, 1024);
    expect(none.has_value() && none.value().empty(), "lines already in the form give no edit");
    const auto tight =
        core::indent_reform_edits(text, lines, IndentReform{IndentForm::spaces, 4}, 20);
    expect(!tight.has_value() && tight.error() == core::RetabFailure::too_large,
           "a document that would grow past the limit is refused");
    const auto wide =
        core::indent_reform_edits(text, lines, IndentReform{IndentForm::spaces, 1000000000}, 1024);
    expect(!wide.has_value() && wide.error() == core::RetabFailure::too_large,
           "a huge shift width is refused before the spaces are made (review 2 m2)");
    const auto overflow = core::indent_reform_edits(
        text, lines, IndentReform{IndentForm::spaces, std::numeric_limits<std::size_t>::max()},
        std::numeric_limits<std::size_t>::max());
    expect(!overflow.has_value() && overflow.error() == core::RetabFailure::too_large,
           "a width whose spaces overflow the size is refused");
    const auto huge = buffer_of(std::string(5000, '\t') + "x");
    const auto opened =
        core::indent_reform_edits(huge, std::pair{LineNumber{1}, LineNumber{1}},
                                  IndentReform{IndentForm::spaces, 8}, std::size_t{1} << 20U);
    expect(opened.has_value() && opened.value().size() == 1 &&
               opened.value().front().range.end.value == 5000 &&
               opened.value().front().utf8.size() == 40000,
           "an indent longer than the read window is read whole");
}

[[nodiscard]] core::ExLinesRequest retab_of(std::string_view text)
{
    const auto parsed = core::lines_command(text);
    return parsed.has_value() && parsed.value().has_value()
               ? parsed.value().value()
               : core::ExLinesRequest{std::nullopt, core::ExLineVerb::yank_lines, '?', 999};
}

[[nodiscard]] bool retab_fails(std::string_view text, core::ExFailure failure)
{
    const auto parsed = core::lines_command(text);
    return parsed.has_value() && !parsed.value().has_value() && parsed.value().error() == failure;
}

void verify_retab_command_text()
{
    expect(retab_of("retab").verb == core::ExLineVerb::retab_lines && !retab_of("ret").bang &&
               retab_of("reta!").bang && retab_of("retab! 8").bang &&
               retab_of("retab 0").verb == core::ExLineVerb::retab_lines &&
               !retab_of("retab 0").tab_stop.has_value() &&
               retab_of("retab 4").tab_stop == core::TabStop::of(4) &&
               retab_of("retab 9999").tab_stop == core::TabStop::of(9999),
           ":ret :reta :retab read with ! and the new Tab width (0 keeps it)");
    expect(retab_of("re").verb != core::ExLineVerb::retab_lines, ":re is :read, not :retab");
    expect(retab_fails("retab 4,8", core::ExFailure::unsupported_argument) &&
               retab_fails("retab | echo", core::ExFailure::unsupported_argument),
           "a list of Tab widths and a following command are refused");
    expect(retab_fails("retab x", core::ExFailure::invalid_argument) &&
               retab_fails("retab -1", core::ExFailure::invalid_argument) &&
               retab_fails("retab 10000", core::ExFailure::invalid_argument) &&
               retab_fails("retab 8x", core::ExFailure::invalid_argument),
           "an argument that is not a number up to 9999 is invalid");
}

[[nodiscard]] std::string message_of(app::EditorController &controller)
{
    const auto &message = controller.frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

void verify_vim_retab()
{
    Editing editing;
    open_vim_document(editing, "\tA\n  \tB\n        C");
    auto &controller = editing.controller();
    vim_normal(controller, ":set et<CR>:retab<CR>");
    const std::string opened = message_of(controller);
    expect(whole_vim_body(controller) == "        A\n        B\n        C" && opened.empty(),
           ":retab with expandtab opens the Tabs and says nothing");
    vim_normal(controller, "u");
    expect(whole_vim_body(controller) == "\tA\n  \tB\n        C", "one u undoes the whole :retab");
    vim_normal(controller, ":set noet<CR>:3retab!<CR>");
    expect(whole_vim_body(controller) == "\tA\n  \tB\n\tC", ":3retab! changes only line 3");
    vim_normal(controller, ":retab 4<CR>");
    expect(whole_vim_body(controller) == "\t\tA\n\t\tB\n\t\tC" && message_of(controller).empty(),
           ":retab 4 rebuilds the same columns with Tabs of 4");
    vim_normal(controller, ":set ts?<CR>");
    expect(message_of(controller) == "tabstop=4", ":retab 4 makes the document's tabstop 4");
    vim_normal(controller, "u:setglobal ts?<CR>");
    const std::string standard = message_of(controller);
    expect(whole_vim_body(controller) == "\tA\n  \tB\n\tC" && standard == "tabstop=8",
           "u takes the text back and the setting stays 8");
    Editing same;
    open_vim_document(same, "\tA");
    vim_normal(same.controller(), ":retab<CR>");
    expect(whole_vim_body(same.controller()) == "\tA" &&
               same.controller().frame().document.save_state == core::SaveState::modified,
           "a line rebuilt to the same bytes still marks the document changed (as Vim)");
    vim_normal(same.controller(), "u");
    expect(same.controller().frame().document.save_state == core::SaveState::saved,
           "one u takes the empty unit back");
}

// 全部の行が同じバイト列に作り直された `:retab` の `'.` と `g;` は、Vim と同じく最初に置き換えた
// 行（#2231 のレビュー m3・fixture retab-same-bytes-then- の Nib の側）。
void verify_same_bytes_last_change()
{
    Editing dot;
    open_vim_document(dot, "\tA\nx\ny");
    vim_normal(dot.controller(), "G:retab<CR>`.");
    expect(caret_at(dot.controller().frame(), 1, 1), "`. goes to the first rebuilt line");
    Editing back;
    open_vim_document(back, "\tA\nx\ny");
    vim_normal(back.controller(), "G:retab<CR>g;");
    expect(caret_at(back.controller().frame(), 1, 1), "g; goes to the first rebuilt line");
}

void open_ordinary(Editing &editing, std::string text)
{
    open_vim_document(editing, std::move(text));
    applied(editing.controller(), app::SelectEditMode{core::EditMode::ordinary});
}

void verify_ordinary_operation()
{
    Editing editing;
    open_ordinary(editing, "\tA\n    B\nC\tD");
    auto &controller = editing.controller();
    applied(controller, app::RetabIndent{IndentForm::spaces});
    const std::string changed = message_of(controller);
    expect(whole_vim_body(controller) == "        A\n    B\nC\tD" &&
               changed == "1 行の字下げを変えました",
           "the operation opens the Tab of the indent only and counts the lines");
    applied(controller, app::HistoryAction{core::HistoryDirection::undo});
    expect(whole_vim_body(controller) == "\tA\n    B\nC\tD", "one undo takes it back");
    applied(controller, app::RetabIndent{IndentForm::tabs});
    const std::string unchanged = message_of(controller);
    expect(whole_vim_body(controller) == "\tA\n    B\nC\tD" &&
               unchanged == "変える字下げがありません",
           "with the shift width 8 the indent is already in Tabs, nothing changes and it says so");
    Editing narrow;
    open_vim_document(narrow, "\tA\n    B\n      C");
    vim_normal(narrow.controller(), ":set sw=4<CR>");
    applied(narrow.controller(), app::SelectEditMode{core::EditMode::ordinary});
    applied(narrow.controller(), app::RetabIndent{IndentForm::tabs});
    const std::string levels = message_of(narrow.controller());
    expect(whole_vim_body(narrow.controller()) == "\tA\n\tB\n\t  C" &&
               levels == "2 行の字下げを変えました",
           "tabs keeps the levels of the shift width 4 (a Tab is one level and stays)");
    applied(narrow.controller(), app::RetabIndent{IndentForm::tabs});
    const std::string again = message_of(narrow.controller());
    expect(whole_vim_body(narrow.controller()) == "\tA\n\tB\n\t  C" &&
               again == "変える字下げがありません",
           "Tabs a second time change nothing (review M1)");
    applied(narrow.controller(), app::RetabIndent{IndentForm::spaces});
    expect(whole_vim_body(narrow.controller()) == "    A\n    B\n      C",
           "spaces puts the shift width 4 for each level");
}

void verify_selected_lines()
{
    Editing editing;
    open_ordinary(editing, "\tA\n\tB\n\tC");
    auto &controller = editing.controller();
    applied(controller,
            app::MoveCaret{core::CaretMotion::next_line, core::SelectionAnchoring::extend});
    applied(controller, app::RetabIndent{IndentForm::spaces});
    expect(whole_vim_body(controller) == "        A\n\tB\n\tC",
           "a selection that ends at the start of a line leaves that line out");
    Editing vim;
    open_vim_document(vim, "\tA\n\tB\n\tC");
    vim_normal(vim.controller(), "jV");
    applied(vim.controller(), app::RetabIndent{IndentForm::spaces});
    expect(whole_vim_body(vim.controller()) == "\tA\n        B\n\tC" &&
               vim.controller().frame().mode == core::EditMode::vim,
           "the Vim VISUAL line is the only line changed");
}
// Vim で空の 1 行を `V` で選んでも、選択はその行だけ（#2231 のレビュー m2）。
void verify_empty_line_visual()
{
    Editing editing;
    open_vim_document(editing, "\tA\n\n\tC");
    vim_normal(editing.controller(), "jV");
    applied(editing.controller(), app::RetabIndent{IndentForm::spaces});
    const std::string said = message_of(editing.controller());
    expect(whole_vim_body(editing.controller()) == "\tA\n\n\tC" &&
               said == "変える字下げがありません",
           "V on an empty line selects that line only, not the whole document");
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

constexpr std::string_view far_tabs = "\tA\nx1\nx2\nx3\nxy5\nx6\nx7\nx8\n\tB";

// 5 行目のキャレットと 3〜5 行目の先頭行を持つもう 1 つの枠を作り、操作中の枠は先頭へ戻す。
[[nodiscard]] std::size_t split_on_line_five(Editing &editing)
{
    static_cast<void>(editing.controller().apply(app::VisibleLines{3}));
    applied(editing.controller(),
            app::PlaceCaret{core::TextPosition{LineNumber{5}, core::Column{2}},
                            core::SelectionAnchoring::collapse});
    static_cast<void>(editing.controller().apply(app::SplitPane{core::SplitLayout::vertical}));
    applied(editing.controller(),
            app::PlaceCaret{core::TextPosition{LineNumber{1}, core::Column{1}},
                            core::SelectionAnchoring::collapse});
    const app::EditorFrame frame = editing.controller().frame();
    const auto *other = other_pane(frame);
    return other == nullptr ? 0 : other->first_visible.value;
}

// 2 枠で同じ文書を見ているとき、離れた 2 行の字下げを変えても、もう 1 つの枠のキャレットと先頭
// 行は動かない（整形と同じ FormattingPieces の道・#2231 のレビュー m1）。`u` と `Ctrl-r` も。
void verify_other_pane_kept()
{
    Editing ordinary;
    open_ordinary(ordinary, std::string(far_tabs));
    const std::size_t top = split_on_line_five(ordinary);
    expect(top > 2 && top <= 5, "the other pane starts between the two changed lines");
    const auto done = ordinary.controller().apply_frame(app::RetabIndent{IndentForm::spaces});
    expect(other_at(done, 5, 2, top), "the F1 operation keeps the caret and top of the other pane");
    const auto undone =
        ordinary.controller().apply_frame(app::HistoryAction{core::HistoryDirection::undo});
    expect(other_at(undone, 5, 2, top), "Ctrl+Z keeps the caret and top of the other pane");
    const auto redone =
        ordinary.controller().apply_frame(app::HistoryAction{core::HistoryDirection::redo});
    expect(other_at(redone, 5, 2, top), "Ctrl+Y keeps the caret and top of the other pane");
    Editing vim;
    open_vim_document(vim, std::string(far_tabs));
    const std::size_t vim_top = split_on_line_five(vim);
    vim_replay(vim.controller(), ":set et<CR>:retab<CR>");
    expect(other_at(vim.controller().frame(), 5, 2, vim_top),
           ":retab keeps the caret and top of the other pane");
    vim_replay(vim.controller(), "u");
    expect(other_at(vim.controller().frame(), 5, 2, vim_top),
           "u after :retab keeps the caret and top of the other pane");
    vim_replay(vim.controller(), "<C-r>");
    expect(other_at(vim.controller().frame(), 5, 2, vim_top),
           "Ctrl-r after :retab keeps the caret and top of the other pane");
}
// `:retab` の端: 本文の外の範囲は E16、範囲より下のキャレットと空の行のキャレットはその場に残る。
// 字下げの段の数 × 幅があふれる F1 の操作と、文書の上限を超える `:retab` は断る（#1341 と同じ形）。
void verify_retab_edges()
{
    Editing editing;
    open_vim_document(editing, "\tA\n\nx");
    auto &controller = editing.controller();
    vim_normal(controller, ":9retab<CR>");
    expect(message_of(controller) == "E16: Invalid range" &&
               whole_vim_body(controller) == "\tA\n\nx",
           ":9retab past the last line is E16 and changes nothing");
    vim_normal(controller, "j:set et<CR>:retab<CR>");
    expect(whole_vim_body(controller) == "        A\n\nx" && caret_at(controller.frame(), 2, 1),
           "a caret on an empty line stays there after :retab");
    vim_normal(controller, "G:1retab!<CR>");
    expect(caret_at(controller.frame(), 3, 1), "a caret below the range stays where it was");
    const auto levels = core::indent_reform_edits(
        buffer_of("\t\tx"), std::pair{LineNumber{1}, LineNumber{1}},
        IndentReform{IndentForm::spaces, std::numeric_limits<std::size_t>::max()},
        std::numeric_limits<std::size_t>::max());
    expect(!levels.has_value() && levels.error() == core::RetabFailure::too_large,
           "levels times a huge width that overflow are refused before counting the size");
    const auto text = buffer_of("\tx");
    const core::Selection caret = core::collapsed_at(core::Offset{0});
    core::VimEditorView view{text, caret, std::nullopt};
    view.indent.expand_tab = true;
    view.document_limit = 8;
    const auto refused = core::vim_lines_edited(empty_vim_state(), view, retab_of("retab"));
    expect(std::holds_alternative<core::VimNoEffect>(refused.effect) &&
               refused.failure == std::optional{core::VimRepeatFailure::too_large},
           ":retab that would grow the document past its limit is refused");
    view.document_limit = 9;
    const auto opened = core::vim_lines_edited(empty_vim_state(), view, retab_of("retab"));
    expect(!opened.failure.has_value() && !std::holds_alternative<core::VimNoEffect>(opened.effect),
           ":retab that fits the limit exactly is written");
}
} // namespace

void verify_retab_scope()
{
    verify_vim_retabbed_line();
    verify_indent_reformed();
    verify_indent_reform_edits();
    verify_retab_command_text();
    verify_vim_retab();
    verify_same_bytes_last_change();
    verify_ordinary_operation();
    verify_selected_lines();
    verify_empty_line_visual();
    verify_other_pane_kept();
    verify_retab_edges();
}
} // namespace nenenib::tests
