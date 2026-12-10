// scope `--retab`（#2231・ADR 0196 の 2026-12-09 の追補）。字下げを Tab ⇔ 空白に作り直す core の
// 純関数（vim_retabbed_line・indent_reformed・indent_reform_edits）と、`:retab` の字面、F1 の操作
// （RetabIndent）を controller の道で確かめる。`:retab` の本文とキャレットと `u` の答えの正本は
// fixture（`retab-`・Vim 9.1 の実測）で、ここは fixture にできない形（知らせ・断る形・上限・F1 の
// 操作・同じバイト列の行の変更の印）を見る。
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
#include "Retab.hpp"
#include "RetabFailure.hpp"
#include "RetabIndent.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "VimTestSupport.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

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
    return core::vim_retabbed_line(line, bang, expand_tab).value_or(std::string{"<none>"});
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

void verify_indent_reformed()
{
    expect(core::indent_reformed("\t  ", IndentReform{IndentForm::spaces, 4}) ==
               std::string(10, ' '),
           "spaces keeps the columns of the indent");
    expect(core::indent_reformed(std::string(8, ' '), IndentReform{IndentForm::tabs, 4}) ==
                   "\t\t" &&
               core::indent_reformed(std::string(6, ' '), IndentReform{IndentForm::tabs, 4}) ==
                   "\t  " &&
               core::indent_reformed("    \t", IndentReform{IndentForm::tabs, 8}) == "\t",
           "tabs keeps the levels of the shift width and the remainder stays spaces");
    expect(core::indent_reformed("", IndentReform{IndentForm::tabs, 4}).empty(),
           "an empty indent stays empty");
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
               spaces.value().front().utf8 == std::string(8, ' ') &&
               spaces.value().back().range.begin.value == 13 &&
               spaces.value().back().range.end.value == 16,
           "only the lines whose indent changes are edited, the Tab inside a line is kept");
    const auto none = core::indent_reform_edits(text, std::pair{LineNumber{2}, LineNumber{3}},
                                                IndentReform{IndentForm::spaces, 4}, 1024);
    expect(none.has_value() && none.value().empty(), "lines already in the form give no edit");
    const auto tight =
        core::indent_reform_edits(text, lines, IndentReform{IndentForm::spaces, 4}, 20);
    expect(!tight.has_value() && tight.error() == core::RetabFailure::too_large,
           "a document that would grow past the limit is refused");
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
               retab_of("retab 0").verb == core::ExLineVerb::retab_lines,
           ":ret :reta :retab read with ! and the Tab width 0 or 8");
    expect(retab_of("re").verb != core::ExLineVerb::retab_lines, ":re is :read, not :retab");
    expect(retab_fails("retab 4", core::ExFailure::unsupported_argument) &&
               retab_fails("retab 4,8", core::ExFailure::unsupported_argument) &&
               retab_fails("retab | echo", core::ExFailure::unsupported_argument),
           "a Tab width other than 8 and a following command are refused");
    expect(retab_fails("retab x", core::ExFailure::invalid_argument) &&
               retab_fails("retab -1", core::ExFailure::invalid_argument) &&
               retab_fails("retab 8x", core::ExFailure::invalid_argument),
           "an argument that is not a number is invalid");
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
    const std::string refused = message_of(controller);
    expect(whole_vim_body(controller) == "\tA\n  \tB\n\tC" && !refused.empty(),
           ":retab 4 (a new tabstop) is refused with a message");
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
    expect(whole_vim_body(narrow.controller()) == "\t\tA\n\tB\n\t  C" &&
               levels == "3 行の字下げを変えました",
           "tabs keeps the levels of the shift width 4 (a Tab of 8 columns is two levels)");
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
} // namespace

void verify_retab_scope()
{
    verify_vim_retabbed_line();
    verify_indent_reformed();
    verify_indent_reform_edits();
    verify_retab_command_text();
    verify_vim_retab();
    verify_ordinary_operation();
    verify_selected_lines();
}
} // namespace nenenib::tests
