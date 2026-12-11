// Vim エンジンの単体テスト（ADR 0012・ADR 0042）。既定実行と scope が共有する。
#include "CaretMotion.hpp"
#include "CaretShape.hpp"
#include "ClipboardAction.hpp"
#include "ClipboardOperation.hpp"
#include "Column.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "LineNumber.hpp"
#include "ModeLabel.hpp"
#include "MoveCaret.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "SaveDocument.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "ScriptedFiles.hpp"
#include "ScrollLines.hpp"
#include "SelectEditMode.hpp"
#include "Selection.hpp"
#include "SelectionAnchoring.hpp"
#include "SelectionPresence.hpp"
#include "SelectionSpan.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "Utf8.hpp"
#include "VimAction.hpp"
#include "VimAlignedLine.hpp"
#include "VimCaret.hpp"
#include "VimCharacter.hpp"
#include "VimColumnWish.hpp"
#include "VimCount.hpp"
#include "VimEditorView.hpp"
#include "VimEffect.hpp"
#include "VimInsertRepeat.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimKeySource.hpp"
#include "VimKeyTable.hpp"
#include "VimLayoutView.hpp"
#include "VimLineRows.hpp"
#include "VimMacroRecording.hpp"
#include "VimMode.hpp"
#include "VimMoveTo.hpp"
#include "VimNavigate.hpp"
#include "VimNewLine.hpp"
#include "VimNoEffect.hpp"
#include "VimOperator.hpp"
#include "VimPendingOperator.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"
#include "VimRegisterSelection.hpp"
#include "VimRegisterSnapshot.hpp"
#include "VimRemoveLines.hpp"
#include "VimRepeatFailure.hpp"
#include "VimRepeatRecord.hpp"
#include "VimRowSpan.hpp"
#include "VimScreenAlignment.hpp"
#include "VimScreenPlace.hpp"
#include "VimScrollUnit.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchPattern.hpp"
#include "VimSelect.hpp"
#include "VimSpecialKey.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"
#include "VimSwitchTab.hpp"
#include "VimTabs.hpp"
#include "VimTestSupport.hpp"
#include "VimViewport.hpp"
#include "VimVisualRange.hpp"
#include "VimWantedColumn.hpp"
#include "VimWordClass.hpp"
#include "VimWordMotion.hpp"
#include "VimWordStop.hpp"
#include "VimWordWalk.hpp"
#include "VirtualColumn.hpp"
#include "VirtualColumnIndex.hpp"
#include "VisibleLines.hpp"

#include "VimFixtureTable.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::tests
{
namespace
{
using nenenib::application::ClipboardAction;
using nenenib::application::ClipboardOperation;
using nenenib::application::MoveCaret;
using nenenib::application::OpenDocument;
using nenenib::application::PlaceCaret;
using nenenib::application::SaveDocument;
using nenenib::application::ScrollLines;
using nenenib::application::SelectEditMode;
using nenenib::application::VimKeyPress;
using nenenib::application::VisibleLines;
using nenenib::core::CaretMotion;
using nenenib::core::CaretShape;
using nenenib::core::collapsed_at;
using nenenib::core::Column;
using nenenib::core::EditMode;
using nenenib::core::is_empty;
using nenenib::core::LineNumber;
using nenenib::core::mode_label;
using nenenib::core::Offset;
using nenenib::core::OffsetRange;
using nenenib::core::SaveState;
using nenenib::core::Selection;
using nenenib::core::SelectionAnchoring;
using nenenib::core::SelectionPresence;
using nenenib::core::TextBuffer;
using nenenib::core::TextEncoding;
using nenenib::core::TextPosition;
using nenenib::core::vim_first_non_blank;
using nenenib::core::vim_next_word;
using nenenib::core::vim_previous_word;
using nenenib::core::vim_previous_word_end;
using nenenib::core::vim_resting_caret;
using nenenib::core::vim_same_line_and_column;
using nenenib::core::vim_step;
using nenenib::core::vim_visual_range;
using nenenib::core::vim_word_end;
using nenenib::core::VimCharacter;
using nenenib::core::VimEditorView;
using nenenib::core::VimInsertRepeat;
using nenenib::core::VimKey;
using nenenib::core::VimKeySource;
using nenenib::core::VimLayoutView;
using nenenib::core::VimLineRows;
using nenenib::core::VimMacroRecording;
using nenenib::core::VimMode;
using nenenib::core::VimMoveTo;
using nenenib::core::VimNavigate;
using nenenib::core::VimNewLine;
using nenenib::core::VimNoEffect;
using nenenib::core::VimPendingOperator;
using nenenib::core::VimRegister;
using nenenib::core::VimRegisterKind;
using nenenib::core::VimRegisterSelection;
using nenenib::core::VimRegisterSnapshot;
using nenenib::core::VimRepeatRecord;
using nenenib::core::VimSelect;
using nenenib::core::VimState;
using nenenib::core::VimTabs;
using nenenib::core::VimViewport;
using nenenib::core::VimWantedColumn;
using nenenib::core::VimWordClass;
using nenenib::core::VimWordEndStop;
using nenenib::core::VimWordStop;
using nenenib::core::VimWordWalk;

void verify_vim_fixtures()
{
    expect(nenenib::tests::vim_fixture_table().size() >= 250,
           "the oracle wrote at least the fixtures the Issues ask for (#22 / #43 / #53)");
    for (const VimFixture &fixture : nenenib::tests::vim_fixture_table())
    {
        verify_vim_fixture(fixture);
    }
}

// fixture の再生は :normal! と同じに失敗した鍵の後ろを流さず、打った鍵は流す（Issue #230）。
void verify_vim_normal_stops_at_failure()
{
    Editing normal;
    open_vim_document(normal, "abc");
    vim_normal(normal.controller(), "hx");
    expect(whole_vim_body(normal.controller()) == "abc",
           "under :normal! a failed h drops the x after it");
    Editing typed;
    open_vim_document(typed, "abc");
    vim_replay(typed.controller(), "hx");
    expect(whole_vim_body(typed.controller()) == "bc", "a typed x still runs after a failed h");
}

void verify_vim_key_notation()
{
    const auto keys = vim_keys_of("i<Esc><CR><BS><C-r><Home><End>あ");
    expect(keys.size() == 8, "every name and every code point becomes one key");
    expect(std::get<VimCharacter>(keys.at(0)) == VimCharacter{U'i'}, "a plain letter");
    expect(std::get<VimSpecialKey>(keys.at(1)) == VimSpecialKey::escape, "<Esc>");
    expect(std::get<VimSpecialKey>(keys.at(2)) == VimSpecialKey::enter, "<CR>");
    expect(std::get<VimSpecialKey>(keys.at(3)) == VimSpecialKey::backspace, "<BS>");
    expect(std::get<VimSpecialKey>(keys.at(4)) == VimSpecialKey::control_r, "<C-r>");
    expect(std::get<VimSpecialKey>(keys.at(5)) == VimSpecialKey::home, "<Home>");
    expect(std::get<VimSpecialKey>(keys.at(6)) == VimSpecialKey::end, "<End>");
    expect(std::get<VimCharacter>(keys.at(7)) == VimCharacter{U'あ'},
           "a multibyte code point is one key");
}

void verify_vim_mode_labels()
{
    expect(mode_label(EditMode::ordinary, VimMode::normal, false,
                      nenenib::core::DisplayLanguage::japanese) == "通常",
           "the ordinary label");
    expect(mode_label(EditMode::ordinary, VimMode::insert, false,
                      nenenib::core::DisplayLanguage::japanese) == "通常",
           "the Vim mode does not show through in ordinary mode");
    expect(mode_label(EditMode::vim, VimMode::normal, false,
                      nenenib::core::DisplayLanguage::japanese) == "NORMAL",
           "the NORMAL label");
    expect(mode_label(EditMode::vim, VimMode::insert, false,
                      nenenib::core::DisplayLanguage::japanese) == "INSERT",
           "the INSERT label");
    expect(mode_label(EditMode::vim, VimMode::visual, false,
                      nenenib::core::DisplayLanguage::japanese) == "VISUAL",
           "the VISUAL label");
    expect(mode_label(EditMode::vim, VimMode::visual_line, false,
                      nenenib::core::DisplayLanguage::japanese) == "VISUAL LINE",
           "the VISUAL LINE label");
    expect(mode_label(EditMode::ordinary, VimMode::visual, false,
                      nenenib::core::DisplayLanguage::japanese) == "通常",
           "VISUAL does not show through in ordinary mode either");
}

void verify_vim_caret_shapes()
{
    Editing editing;
    EditorController &controller = editing.controller();
    const auto vim = controller.apply_frame(SelectEditMode{EditMode::vim});
    expect(vim.caret.shape == CaretShape::block, "NORMAL draws a block");
    expect(vim.mode_label == "NORMAL", "NORMAL names itself on the status bar");
    const auto inserting = controller.apply_frame(VimKeyPress{VimKey{VimCharacter{U'i'}}});
    expect(inserting.caret.shape == CaretShape::bar, "INSERT draws a bar");
    expect(inserting.mode_label == "INSERT", "INSERT names itself on the status bar");
    const auto back = controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::escape}});
    expect(back.caret.shape == CaretShape::block, "Esc brings the block back");
    const auto ordinary = controller.apply_frame(SelectEditMode{EditMode::ordinary});
    expect(ordinary.caret.shape == CaretShape::bar && ordinary.mode_label == "通常",
           "the ordinary mode takes its own caret and label back");
}

// VISUAL では描く選択と Ctrl+C / Ctrl+X の範囲が vim_visual_range と同じ 1 本
// （ADR 0018 の決定 5 の強制）。fixture は本文とレジスタしか見ないので、ここで面を測る。
void verify_vim_visual_selection_and_clipboard()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("abc\ndef")});
    static_cast<void>(controller.apply_frame(VisibleLines{vim_visible_lines}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, "vl");
    const auto characters = controller.frame();
    expect(characters.mode_label == "VISUAL" && characters.caret.shape == CaretShape::block,
           "VISUAL names itself on the status bar and keeps the block caret");
    expect(characters.lines.at(0).selection ==
               nenenib::core::SelectionSpan{SelectionPresence::present, Column{1}, Column{3}},
           "the drawn selection takes the character under the far end");
    applied(controller, ClipboardAction{ClipboardOperation::copy});
    expect(editing.clipboard().read().value() == "ab", "Ctrl+C copies that same range");
    vim_replay(controller, "V");
    const auto lines = controller.frame();
    expect(lines.mode_label == "VISUAL LINE", "V switches the kind without losing the selection");
    expect(lines.lines.at(0).selection ==
               nenenib::core::SelectionSpan{SelectionPresence::present, Column{1}, Column{4}},
           "the linewise selection covers the whole line");
    applied(controller, ClipboardAction{ClipboardOperation::copy});
    expect(editing.clipboard().read().value() == "abc", "and Ctrl+C takes the whole line");
    vim_replay(controller, "<Esc>");
    const auto back = controller.frame();
    expect(back.mode_label == "NORMAL", "Esc goes back to NORMAL");
    expect(back.lines.at(0).selection.presence == SelectionPresence::absent,
           "and nothing is drawn as selected any more");
    expect(back.caret.position == TextPosition{LineNumber{1}, Column{2}},
           "the caret stays where VISUAL left it");
}

// Vim に入るときのキャレットは文字の上へ寄る。通常へ戻ると保留中の回数とオペレータは消える。
void verify_vim_mode_entry()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("abc")});
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(
        controller.apply_frame(MoveCaret{CaretMotion::line_end, SelectionAnchoring::collapse}));
    const auto entered = controller.apply_frame(SelectEditMode{EditMode::vim});
    expect(entered.caret.position.column == Column{3},
           "entering Vim pulls the caret back onto the last character");
    vim_replay(controller, "2d");
    // 2d の 2 はオペレータが持ち、そのあとの 3 は新しい回数になる（ADR 0015 の決定 1）。
    expect(controller.vim_state().pending.has_value() && !controller.vim_state().count.has_value(),
           "the operator carries its own count and waits for the motion");
    vim_replay(controller, "3");
    expect(controller.vim_state().count.has_value(), "the motion's count is counted on its own");
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::ordinary}));
    expect(!controller.vim_state().count.has_value() && !controller.vim_state().pending.has_value(),
           "leaving Vim drops what was pending");
    expect(controller.vim_state().mode == VimMode::normal, "and the mode goes back to NORMAL");
}

// oracle の :normal! は 1 回の実行をまるごと 1 つの undo の単位にするので、i a I A の出入りが
// 単位を閉じることは fixture では測れない。ここだけ手で測る（ADR 0012 の決定 6）。
void verify_vim_undo_boundaries()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("hello")});
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, "iab<Esc>ic<Esc>");
    expect(vim_body(controller.frame()) == "acbhello", "two inserts land where Vim puts them");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "abhello", "one undo takes back one insert");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "hello", "the second undo takes back the first insert");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "hello", "undo at the end of the history does nothing");
}

// fixture は LF だけ（Vim が CRLF を fileformat=dos として落とすので oracle に流せない）。
// CRLF の本文で CR が本文に残らないことは、保存したバイト列で手で測る（ADR 0012 の決定 9）。
// CRLF の文書は fixture にできない。`-S probe.vim input.txt` の順では `set binary` が間に合わず、
// 全部の行が CR で終わる入力を Vim は dos と読んで CR を落とし、1 行でも CR で終わらない行が
// あれば unix と読んで CR を文字として残すからである（ADR 0036 の決定 4 と決定 7・実測）。
// ここに並ぶのは engine 自身の答えで、同じ鍵の LF の fixture と対になっている。
// 再生の経路は fixture と同じ 1 本（verify_vim_fixture）を通す（ARC-001）。
void verify_vim_crlf_documents()
{
    constexpr std::array<VimFixture, 11> contracts{{
        {"crlf-line-jump-G", "a\r\n  b\r\nc", "2G", "a\n  b\nc", 2, 3, "", "", std::nullopt},
        {"crlf-open-line-below", "aa\r\nbb", "oX<Esc>", "aa\nX\nbb", 2, 1, "", "", std::nullopt},
        {"crlf-open-line-above", "aa\r\nbb", "jOX<Esc>", "aa\nX\nbb", 2, 1, "", "", std::nullopt},
        {"crlf-visual-wanted", "abcd\r\nx\r\nabcdef\r\nTAIL", "$vjjd", "abcTAIL", 1, 4,
         "d\nx\nabcdef\n", "v", std::nullopt},
        {"crlf-visual-yank", "  abcdef\r\nx\r\nTAIL", "$Vjy", "  abcdef\nx\nTAIL", 1, 1,
         "  abcdef\nx\n", "V", std::nullopt},
        {"crlf-replace-char", "abcd\r\nefgh", "l2r<CR>", "a\nd\nefgh", 2, 1, "", "", std::nullopt},
        {"crlf-replace-char-visual", "ab\r\ncdef\r\ngh", "lvjr\u754c",
         "a\u754c\n\u754c\u754cef\ngh", 1, 2, "", "", std::nullopt},
        {"crlf-dot-change-word", "ab cd\r\nef gh", "cwZZ<Esc>j0.", "ZZ cd\nZZ gh", 2, 2, "ef", "v",
         std::nullopt},
        {"crlf-dot-open-below", "ab\r\ncd", "ofoo<Esc>.", "ab\nfoo\nfoo\ncd", 3, 3, "", "",
         std::nullopt},
        {"crlf-dot-remove-line", "ab\r\ncd\r\nef", "dd.", "ef", 1, 1, "cd\n", "V", std::nullopt},
        // 大小の写像で縮んだ行のキャレットは置き換えた後の行の同じバイトの桁（#1170・LF は
        // case-rest-visual-line-three-middle）。
        {"crlf-case-visual-line-shrunk", "ab\r\n\u0130\u0130x\r\ncd", "jjVkllu", "ab\niix\ncd", 2,
         3, "", "", std::nullopt},
    }};
    for (const VimFixture &contract : contracts)
    {
        verify_vim_fixture(contract);
    }
}

// 窓が送れる鍵のうち、fixture の記法に無いもの（Tab・矢印）と、NORMAL では効かない鍵。
void verify_vim_other_keys()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("one\ntwo")});
    static_cast<void>(controller.apply_frame(VisibleLines{vim_visible_lines}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    // Backspace は行をまたぐ h（ADR 0049）で、fixture の `space-bs-*` が守る。
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::enter}}));
    expect(vim_body(controller.frame()) == "one\ntwo", "Enter does not edit in NORMAL");
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::arrow_down}}));
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::arrow_right}}));
    expect(controller.frame().caret.position == TextPosition{LineNumber{2}, Column{2}},
           "the arrows move like j and l");
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::arrow_up}}));
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::arrow_left}}));
    expect(controller.frame().caret.position == TextPosition{LineNumber{1}, Column{1}},
           "the arrows move like k and h");
    vim_replay(controller, "i");
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimCharacter{U'\t'}}}));
    // INSERT の Ctrl-r は名前を待ち、空のレジスタ z は何も入れない（#1040）。
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::control_r}}));
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimCharacter{U'z'}}}));
    expect(vim_body(controller.frame()) == "\tone\ntwo",
           "Tab inserts a tab and Ctrl-r with an empty register inserts nothing");
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::arrow_down}}));
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::arrow_right}}));
    expect(controller.frame().caret.position == TextPosition{LineNumber{2}, Column{3}},
           "the arrows still move in INSERT");
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::arrow_up}}));
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::arrow_left}}));
    expect(controller.frame().caret.position == TextPosition{LineNumber{1}, Column{2}},
           "and up and left too");
}

// core の純関数を直に測る。fixture は EditorController を通るので、端の値はここで押さえる。
void verify_vim_word_motions()
{
    const auto text = TextBuffer::from_utf8("alpha beta\n\ngamma");
    expect(text.has_value(), "the sample buffer parses");
    const auto &buffer = text.value();
    expect(vim_next_word(buffer, Offset{0}, VimWordWalk{2, VimWordClass::word},
                         VimWordStop::across_lines)
                   .offset == Offset{11},
           "two w land on the empty line, which is a word of its own");
    expect(vim_next_word(buffer, Offset{6}, VimWordWalk{1, VimWordClass::word},
                         VimWordStop::at_line_end)
                   .offset == Offset{10},
           "an operator's w stops at the end of the line it started on");
    expect(vim_next_word(buffer, Offset{12}, VimWordWalk{3, VimWordClass::word},
                         VimWordStop::across_lines)
                   .offset == Offset{17},
           "w runs out at the end of the buffer");
    expect(!vim_next_word(buffer, Offset{12}, VimWordWalk{3, VimWordClass::word},
                          VimWordStop::across_lines)
                .failure.has_value(),
           "w that runs out in the middle of a round does not fail (Vim's fwd_word returns OK)");
    expect(vim_previous_word(buffer, Offset{12}, VimWordWalk{2, VimWordClass::word}).offset ==
               Offset{6},
           "two b walk back over the empty line");
    const auto stuck = vim_previous_word(buffer, Offset{0}, VimWordWalk{1, VimWordClass::word});
    expect(stuck.offset == Offset{0} && stuck.failure.has_value(),
           "b at the start of the buffer stays and fails");
    // 回数の途中で本文の先頭に当たったら、着地まで動いて失敗する（Issue #224・Vim の return
    // FAIL）。
    const auto below_empty = TextBuffer::from_utf8("\nabc");
    expect(below_empty.has_value(), "the buffer below an empty first line parses");
    const auto counted_b =
        vim_previous_word(below_empty.value(), Offset{1}, VimWordWalk{2, VimWordClass::word});
    expect(counted_b.offset == Offset{0} && counted_b.failure.has_value(),
           "2b below an empty first line lands on it and fails");
    const auto counted_ge =
        vim_previous_word_end(below_empty.value(), Offset{3}, VimWordWalk{2, VimWordClass::word});
    expect(counted_ge.offset == Offset{0} && counted_ge.failure.has_value(),
           "2ge below an empty first line lands on it and fails");
    const auto exact_b =
        vim_previous_word(below_empty.value(), Offset{3}, VimWordWalk{2, VimWordClass::word});
    expect(exact_b.offset == Offset{0} && !exact_b.failure.has_value(),
           "2b that reaches the empty first line on its last word does not fail");
}

// 前向きの語の移動の失敗（Issue #226）。w は周の始めに本文の最後の文字にいたときだけ
// （Vim の fwd_word）、e は周のどの歩でも本文の終わりの先へ出ようとしたら（Vim の end_word）。
void verify_vim_forward_word_failures()
{
    const auto text = TextBuffer::from_utf8("abc d");
    expect(text.has_value(), "the buffer with a one-letter last word parses");
    const auto &buffer = text.value();
    const VimWordWalk nine{9, VimWordClass::word};
    const auto counted_w = vim_next_word(buffer, Offset{0}, nine, VimWordStop::across_lines);
    expect(counted_w.offset == Offset{5} && counted_w.failure.has_value(),
           "9w fails when a round starts on the last character");
    const auto exact_w = vim_next_word(buffer, Offset{0}, VimWordWalk{1, VimWordClass::word},
                                       VimWordStop::across_lines);
    expect(exact_w.offset == Offset{4} && !exact_w.failure.has_value(),
           "w onto the last character does not fail");
    const auto operator_w = vim_next_word(buffer, Offset{4}, VimWordWalk{1, VimWordClass::word},
                                          VimWordStop::at_line_end);
    expect(operator_w.offset == Offset{5} && operator_w.failure.has_value(),
           "an operator's w from the last character reaches the end and carries the failure");
    const auto counted_e =
        vim_word_end(buffer, Offset{0}, nine, VimWordEndStop::enter_the_next_word);
    expect(counted_e.offset == Offset{5} && counted_e.failure.has_value(),
           "9e fails once a round runs past the end");
    const auto exact_e = vim_word_end(buffer, Offset{0}, VimWordWalk{2, VimWordClass::word},
                                      VimWordEndStop::enter_the_next_word);
    expect(exact_e.offset == Offset{4} && !exact_e.failure.has_value(),
           "2e onto the last word end does not fail");
    const auto blanks = TextBuffer::from_utf8("abc  ");
    expect(blanks.has_value(), "the buffer with trailing blanks parses");
    const auto blank_e = vim_word_end(blanks.value(), Offset{2}, VimWordWalk{1, VimWordClass::word},
                                      VimWordEndStop::enter_the_next_word);
    expect(blank_e.failure.has_value(), "e fails when only blanks follow the last word");
    const auto blank_w = vim_next_word(
        blanks.value(), Offset{2}, VimWordWalk{1, VimWordClass::word}, VimWordStop::across_lines);
    expect(!blank_w.failure.has_value(), "w over trailing blanks runs out without failing");
}

void verify_vim_caret_rules()
{
    const auto text = TextBuffer::from_utf8("  alpha\n\n\t ");
    expect(text.has_value(), "the indented buffer parses");
    const auto &buffer = text.value();
    expect(vim_resting_caret(buffer, Offset{3}) == Offset{3}, "a caret on a character stays");
    expect(vim_resting_caret(buffer, Offset{7}) == Offset{6},
           "the position past the last character rests on it");
    expect(vim_resting_caret(buffer, Offset{8}) == Offset{8}, "an empty line rests at its start");
    expect(vim_first_non_blank(buffer, Offset{5}) == Offset{2}, "the indent is skipped");
    expect(vim_first_non_blank(buffer, Offset{8}) == Offset{8}, "an empty line has no non-blank");
    expect(vim_first_non_blank(buffer, Offset{9}) == Offset{10},
           "a line of blanks rests on its last character");
}

// Ctrl-r の戻り先の写し（ADR 0052 の決定 5）。
void verify_vim_redo_caret()
{
    const auto before = TextBuffer::from_utf8("ab\ncdef\n  ef");
    const auto after = TextBuffer::from_utf8("a\n xあ");
    expect(before.has_value() && after.has_value(), "the redo buffers parse");
    expect(vim_same_line_and_column(before.value(), Offset{3}, after.value()) == Offset{2},
           "redo keeps the line and the byte column");
    expect(vim_same_line_and_column(before.value(), Offset{6}, after.value()) == Offset{4},
           "a column inside a character goes to its start");
    expect(vim_same_line_and_column(before.value(), Offset{1}, after.value()) == Offset{1},
           "a column past the line stops at its end");
    expect(vim_same_line_and_column(before.value(), Offset{10}, after.value()) == Offset{3},
           "a line past the end goes to the first non-blank of the last line");
}

[[nodiscard]] std::string vim_lines(std::size_t count)
{
    std::string text;
    for (std::size_t line = 0; line < count; ++line)
    {
        if (line > 0)
        {
            text += '\n';
        }
        text += 'x';
    }
    return text;
}

void verify_vim_viewport_half_edges()
{
    const auto text = TextBuffer::from_utf8(vim_lines(30));
    expect(text.has_value(), "the viewport sample parses");
    const auto &buffer = text.value();
    VimState state =
        nenenib::core::vim_resting_state(VimRegister{std::string{}, VimRegisterKind::characters});
    state.count = nenenib::core::VimCount{999};
    const Selection selection = collapsed_at(buffer.line_start(LineNumber{10}));
    const VimEditorView view{buffer, selection, VimViewport{LineNumber{6}, 10, 0}};
    const auto down = vim_step(state, view, VimKey{VimSpecialKey::control_d});
    const auto &down_effect = std::get<VimNavigate>(down.effect);
    const std::size_t down_line = buffer.position_of(down_effect.selection.caret).line.value;
    expect(down_effect.first_visible == LineNumber{16},
           "a huge Ctrl-d clamps its amount to the viewport height");
    expect(down_line >= down_effect.first_visible.value &&
               down_line < down_effect.first_visible.value +
                               nenenib::core::vim_viewport_of(view).visible_lines,
           "Ctrl-d returns a caret inside the viewport it returns");
    expect(down.next.scroll_lines.value_or(nenenib::core::VimCount{0}).value == 10,
           "Ctrl-d stores the clamped amount");
    const auto up = vim_step(state, view, VimKey{VimSpecialKey::control_u});
    const auto &up_effect = std::get<VimNavigate>(up.effect);
    const std::size_t up_line = buffer.position_of(up_effect.selection.caret).line.value;
    expect(up_effect.first_visible == LineNumber{1}, "a huge Ctrl-u stops at the first line");
    expect(up_line >= up_effect.first_visible.value &&
               up_line < up_effect.first_visible.value +
                             nenenib::core::vim_viewport_of(view).visible_lines,
           "Ctrl-u returns a caret inside the viewport it returns");
}

void verify_vim_viewport_page_edges()
{
    const auto text = TextBuffer::from_utf8(vim_lines(30));
    expect(text.has_value(), "the viewport sample parses");
    const auto &buffer = text.value();
    VimState state =
        nenenib::core::vim_resting_state(VimRegister{std::string{}, VimRegisterKind::characters});
    state.count = nenenib::core::VimCount{999};
    const Selection selection = collapsed_at(buffer.line_start(LineNumber{10}));
    const VimEditorView view{buffer, selection, VimViewport{LineNumber{6}, 10, 0}};
    const auto page_down = vim_step(state, view, VimKey{VimSpecialKey::control_f});
    const auto &page_down_effect = std::get<VimNavigate>(page_down.effect);
    expect(page_down_effect.first_visible == LineNumber{30} &&
               buffer.position_of(page_down_effect.selection.caret).line == LineNumber{30},
           "a huge Ctrl-f reaches the last line without looping");
    const VimEditorView lower_view{buffer, collapsed_at(buffer.line_start(LineNumber{25})),
                                   VimViewport{LineNumber{21}, 10, 0}};
    const auto page_up = vim_step(state, lower_view, VimKey{VimSpecialKey::control_b});
    const auto &page_up_effect = std::get<VimNavigate>(page_up.effect);
    expect(page_up_effect.first_visible == LineNumber{1} &&
               buffer.position_of(page_up_effect.selection.caret).line == LineNumber{6},
           "a huge Ctrl-b keeps the overlap of its last effective page");
    const VimEditorView top_view{buffer, collapsed_at(buffer.line_start(LineNumber{10})),
                                 VimViewport{LineNumber{1}, 10, 0}};
    const auto page_at_top = vim_step(state, top_view, VimKey{VimSpecialKey::control_b});
    const auto &page_at_top_effect = std::get<VimNavigate>(page_at_top.effect);
    expect(page_at_top_effect.first_visible == LineNumber{1} &&
               page_at_top_effect.selection == top_view.selection,
           "Ctrl-b at the top preserves the caret exactly");
}

void verify_vim_viewport_state_lifetime()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{vim_lines(30)});
    static_cast<void>(controller.apply_frame(VisibleLines{10}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    static_cast<void>(controller.apply_frame(
        PlaceCaret{TextPosition{LineNumber{10}, Column{1}}, SelectionAnchoring::collapse}));
    static_cast<void>(controller.apply_frame(ScrollLines{5}));
    vim_replay(controller, "3<C-d>j<C-d><Esc><C-u>");
    expect(controller.vim_state().scroll_lines.value_or(nenenib::core::VimCount{0}).value == 3,
           "ordinary Vim commands preserve an explicit half-page amount");
    static_cast<void>(controller.apply_frame(VisibleLines{10}));
    expect(controller.vim_state().scroll_lines.has_value(),
           "a repeated notification of the same height preserves it");

    editing.files().hold(Bytes{vim_lines(30)});
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    expect(controller.vim_state().scroll_lines.has_value(), "opening another file preserves it");
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::ordinary}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    expect(controller.vim_state().scroll_lines.has_value(), "mode toggles preserve it");

    static_cast<void>(controller.apply_frame(ScrollLines{100}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::ordinary}));
    expect(controller.frame().first_visible == LineNumber{21},
           "ordinary mode restores the filled-viewport scroll bound");
    static_cast<void>(controller.apply_frame(VisibleLines{11}));
    expect(!controller.vim_state().scroll_lines.has_value(),
           "a real height change resets the explicit half-page amount");
}

void verify_vim_visual_scroll_recovers_viewport()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{vim_lines(30)});
    static_cast<void>(controller.apply_frame(VisibleLines{10}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    static_cast<void>(controller.apply_frame(
        PlaceCaret{TextPosition{LineNumber{10}, Column{1}}, SelectionAnchoring::collapse}));
    static_cast<void>(controller.apply_frame(ScrollLines{5}));
    vim_replay(controller, "v");
    static_cast<void>(controller.apply_frame(ScrollLines{15}));
    const auto frame = controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::control_d}});
    expect(frame.vim_mode == VimMode::visual && frame.first_visible == LineNumber{15} &&
               frame.caret.position.line == LineNumber{15},
           "VISUAL Ctrl-d brings a wheel-hidden caret into its returned viewport");
}

void verify_vim_follow_at_document_end()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{vim_lines(30)});
    static_cast<void>(controller.apply_frame(VisibleLines{10}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    static_cast<void>(controller.apply_frame(
        PlaceCaret{TextPosition{LineNumber{15}, Column{1}}, SelectionAnchoring::collapse}));
    static_cast<void>(controller.apply_frame(ScrollLines{5}));
    vim_replay(controller, "99j");
    expect(controller.frame().caret.position.line == LineNumber{30} &&
               controller.frame().first_visible == LineNumber{21},
           "an automatic jump fills the last viewport");

    static_cast<void>(controller.apply_frame(
        PlaceCaret{TextPosition{LineNumber{30}, Column{1}}, SelectionAnchoring::collapse}));
    static_cast<void>(controller.apply_frame(ScrollLines{9}));
    vim_replay(controller, "<C-f>k");
    expect(controller.frame().caret.position.line == LineNumber{29} &&
               controller.frame().first_visible == LineNumber{29},
           "a motion after an explicit EOF page preserves its trailing blank area");
}

// Vim モードではクリックと Ctrl+矢印のあとも文字の上へ寄る（Vim も行末より右のクリックは
// 最後の文字に置く）。INSERT は行末の右に居てよいので寄せない。
void verify_vim_caret_placement()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("alpha\nbeta")});
    static_cast<void>(controller.apply_frame(VisibleLines{vim_visible_lines}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    static_cast<void>(controller.apply_frame(
        PlaceCaret{TextPosition{LineNumber{1}, Column{99}}, SelectionAnchoring::extend}));
    expect(controller.frame().caret.position == TextPosition{LineNumber{1}, Column{5}},
           "a click past the line end lands on the last character");
    expect(controller.frame().lines.at(0).selection.presence == SelectionPresence::absent,
           "Shift does not open a selection in Vim mode");
    static_cast<void>(
        controller.apply_frame(MoveCaret{CaretMotion::document_end, SelectionAnchoring::extend}));
    expect(controller.frame().caret.position == TextPosition{LineNumber{2}, Column{4}},
           "Ctrl+End settles onto the last character too");
    vim_replay(controller, "i");
    static_cast<void>(controller.apply_frame(
        PlaceCaret{TextPosition{LineNumber{2}, Column{99}}, SelectionAnchoring::collapse}));
    expect(controller.frame().caret.position == TextPosition{LineNumber{2}, Column{5}},
           "INSERT may sit past the last character");
}
// fixture の変更の印（ADR 0181・求めた fixture だけ）。開いた直後は保存済みで履歴も `'.`
// も空なので、 鍵の後の未保存の印・`'.` の有無・undo の単位の有無を Vim の
// &modified・changedtick・seq_cur と 比べる（鍵に `u` を含む fixture には印を求めない）。
void verify_vim_fixture_change(const EditorController &controller, const VimFixture &fixture)
{
    if (!fixture.change.has_value())
    {
        return;
    }
    const std::string name(fixture.name);
    const auto &marks = fixture.change.value();
    const bool modified = controller.documents().at(0).save_state == SaveState::modified;
    expect(modified == marks.modified, (name + ": modified").c_str());
    expect(controller.vim_marks().last_change.has_value() == marks.changed,
           (name + ": last change mark").c_str());
    expect((controller.history().position() > 0) == marks.undo, (name + ": undo unit").c_str());
    expect((controller.history().content_position() > 0) == marks.changed,
           (name + ": content position").c_str());
}
} // namespace

// fixture を 1 件再生する。本文・キャレット・無名レジスタ（本文と種類）を本物の Vim
// と突き合わせる。
void verify_vim_fixture(const VimFixture &fixture)
{
    Editing editing{vim_fixture_reading()};
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string(fixture.text)});
    static_cast<void>(controller.apply_frame(VisibleLines{vim_visible_lines}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    arrange_vim_viewport(controller, fixture);
    apply_vim_fixture_settings(controller, fixture);
    store_vim_fixture_macro(controller, fixture);
    // oracle は鍵を 1 本の :normal! で流すので、鍵が失敗したら残りを流さない（Issue #230）。
    vim_normal(controller, fixture.keys);
    const auto frame = controller.frame();
    const std::string name(fixture.name);
    const std::size_t expected_first =
        fixture.viewport.has_value() ? fixture.viewport.value().expected_first_visible : 1;
    expect(frame.first_visible == LineNumber{expected_first}, (name + ": viewport").c_str());
    expect(frame.caret.position.line.value == static_cast<std::size_t>(fixture.line),
           (name + ": line").c_str());
    expect(vim_byte_column(std::string(fixture.expected_text), frame.caret.position) ==
               static_cast<std::size_t>(fixture.column),
           (name + ": column").c_str());
    expect(controller.vim_state().unnamed_register.value().text == fixture.register_text,
           (name + ": register").c_str());
    expect(vim_register_kind(controller.vim_state().unnamed_register.value()) ==
               fixture.register_kind,
           (name + ": register kind").c_str());
    if (fixture.viewport.has_value())
    {
        const std::size_t fallback =
            std::max<std::size_t>(fixture.viewport.value().visible_lines / 2, 1);
        const std::size_t scroll_lines =
            controller.vim_state().scroll_lines.value_or(nenenib::core::VimCount{fallback}).value;
        expect(scroll_lines == fixture.viewport.value().expected_scroll_lines,
               (name + ": scroll lines").c_str());
        if (fixture.viewport.value().wrap_columns > 0)
        {
            expect(frame.lines.front().screen_row ==
                       -static_cast<std::int64_t>(fixture.viewport.value().expected_first_row),
                   (name + ": first wrapped row").c_str());
        }
        // 折り返さない窓の leftcol（1 升 10 px・ADR 0145）。
        if (fixture.viewport.value().nowrap_columns > 0)
        {
            expect(frame.horizontal ==
                       static_cast<float>(fixture.viewport.value().expected_left_column * 10),
                   (name + ": left column").c_str());
        }
    }
    const std::string body = whole_vim_body(controller);
    expect(body == fixture.expected_text, (name + ": body").c_str());
    verify_vim_fixture_change(controller, fixture);
}

// INSERT にいるあいだの編集は 1 つの undo 単位（ADR 0015 の決定 5）。oracle は :normal! 1 回を
// まるごと 1 単位にする（"xxu" が 2 つの x を両方戻すことを実測）ので、単位はここで手で測る。
void verify_vim_insert_undo_unit()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("hello")});
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, "ia<BS>b<Esc>");
    expect(vim_body(controller.frame()) == "bhello", "the backspace ate the character before it");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "hello",
           "one undo takes back the whole insert, deletion and all");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "hello", "there is nothing before that unit");
}

// c の削除は INSERT の単位に入る（cw のあとに打った文字と 1 つの Edit になる）。
void verify_vim_change_undo_unit()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("hello world")});
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, "cwbye<Esc>");
    expect(vim_body(controller.frame()) == "bye world", "cw changed the first word");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "hello world",
           "one undo takes back both the deletion and the typing");
}

// INSERT の中で動くと単位は切れる（ADR 0015 の決定 5）。本物の Vim は挿入 1 回を丸ごと
// 1 単位にするので、ここは Vim と違う＝ oracle には載せられない（報告と 5-g に書く）。
void verify_vim_insert_motion_breaks_the_unit()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("hello")});
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, "ia");
    static_cast<void>(controller.apply_frame(VimKeyPress{VimKey{VimSpecialKey::arrow_left}}));
    vim_replay(controller, "b<Esc>");
    expect(vim_body(controller.frame()) == "bahello", "the arrow moved back before the insert");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "ahello", "the arrow broke the unit");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "hello", "the second undo takes back the first letter");
}

// CRLF の文書でもレジスタは LF（決定 3）。文書の改行に戻すのは controller の 1 か所（ARC-009）。
void verify_vim_put_line_endings()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("one\r\ntwo\r\nthree")});
    static_cast<void>(controller.apply_frame(VisibleLines{vim_visible_lines}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, "dd");
    expect(controller.vim_state().unnamed_register.value().text == "one\n",
           "the register holds LF only");
    expect(controller.vim_state().unnamed_register.value().kind == VimRegisterKind::lines,
           "and it knows it is a line");
    vim_replay(controller, "p");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "two\r\none\r\nthree", "the put line came back as CRLF");
    expect(controller.frame().caret.position == TextPosition{LineNumber{2}, Column{1}},
           "the caret sits on the line that was put");
    vim_replay(controller, "jp");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "two\r\none\r\nthree\r\none",
           "putting after the last line brings the CRLF with it");
    expect(controller.frame().caret.position == TextPosition{LineNumber{4}, Column{1}},
           "and the caret counts the CR that the engine did not see");
}

void verify_vim_crlf()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("one\r\ntwo\r\nthree")});
    static_cast<void>(controller.apply_frame(VisibleLines{vim_visible_lines}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, "$");
    expect(controller.frame().caret.position.column == Column{3},
           "$ stops on the last character, not on the CR");
    vim_replay(controller, "x");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "on\r\ntwo\r\nthree", "x left the CRLF alone");
    vim_replay(controller, "jdd");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "on\r\nthree", "dd took the whole CRLF with the line");
    vim_replay(controller, "jdd");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "on", "dd on the last line took the CRLF before it");
    verify_vim_crlf_documents();
}

void verify_vim_step_edges()
{
    const auto text = TextBuffer::from_utf8("ab");
    expect(text.has_value(), "the two character buffer parses");
    const auto &buffer = text.value();
    VimState inserting =
        nenenib::core::vim_resting_state(VimRegister{std::string{}, VimRegisterKind::characters});
    inserting.mode = VimMode::insert;
    const auto newline =
        vim_step(inserting,
                 VimEditorView{buffer, collapsed_at(Offset{1}), VimViewport{LineNumber{1}, 64, 0}},
                 VimKey{VimCharacter{U'\n'}});
    expect(std::holds_alternative<VimNewLine>(newline.effect),
           "a newline typed as a character becomes the buffer's own line ending");
    const auto at_start =
        vim_step(inserting,
                 VimEditorView{buffer, collapsed_at(Offset{0}), VimViewport{LineNumber{1}, 64, 0}},
                 VimKey{VimSpecialKey::backspace});
    expect(std::holds_alternative<VimNoEffect>(at_start.effect),
           "Backspace at the start of the buffer does nothing");
    const VimState resting =
        nenenib::core::vim_resting_state(VimRegister{std::string{}, VimRegisterKind::characters});
    const auto unbound = vim_step(
        resting, VimEditorView{buffer, collapsed_at(Offset{0}), VimViewport{LineNumber{1}, 64, 0}},
        VimKey{VimCharacter{U'z'}});
    expect(std::holds_alternative<VimNoEffect>(unbound.effect), "an unbound key does nothing");
    expect(unbound.next.mode == VimMode::normal, "and it leaves NORMAL alone");
}

void verify_vim_viewport_mode_edges()
{
    const auto text = TextBuffer::from_utf8(vim_lines(30));
    expect(text.has_value(), "the viewport sample parses");
    const auto &buffer = text.value();
    const Selection selection = collapsed_at(buffer.line_start(LineNumber{10}));
    const VimEditorView view{buffer, selection, VimViewport{LineNumber{6}, 10, 0}};
    VimState state =
        nenenib::core::vim_resting_state(VimRegister{std::string{}, VimRegisterKind::characters});
    VimState remembered = state;
    remembered.count = std::nullopt;
    remembered.scroll_lines = nenenib::core::VimCount{3};
    expect(nenenib::core::vim_after_resize(remembered, 10, 10).scroll_lines.has_value(),
           "an unchanged height preserves the half-page amount");
    expect(!nenenib::core::vim_after_resize(remembered, 10, 11).scroll_lines.has_value(),
           "a changed height resets the half-page amount");
    expect(nenenib::core::vim_resting_from(remembered, remembered.unnamed_register.value())
               .scroll_lines.has_value(),
           "resting transitions preserve the half-page amount");

    VimState inserting = remembered;
    inserting.mode = VimMode::insert;
    // INSERT の Ctrl-u は入力の始めまで消す（#1040・fixture の insert-control-）。
    for (const VimSpecialKey key :
         {VimSpecialKey::control_d, VimSpecialKey::control_f, VimSpecialKey::control_b})
    {
        const auto ignored = vim_step(inserting, view, VimKey{key});
        expect(std::holds_alternative<VimNoEffect>(ignored.effect),
               "INSERT ignores Ctrl viewport keys");
    }

    VimState visual = remembered;
    visual.mode = VimMode::visual;
    const std::array<std::pair<char32_t, LineNumber>, 3> screen_lines{
        {{U'H', LineNumber{6}}, {U'M', LineNumber{10}}, {U'L', LineNumber{15}}}};
    for (const auto &[key, expected] : screen_lines)
    {
        const auto moved = vim_step(visual, view, VimKey{VimCharacter{key}});
        const auto &effect = std::get<VimSelect>(moved.effect);
        expect(effect.selection.anchor == selection.anchor &&
                   buffer.position_of(effect.selection.caret).line == expected,
               "VISUAL H M L preserve the anchor and move on screen lines");
    }
    const auto visual_forward = vim_step(visual, view, VimKey{VimSpecialKey::control_f});
    const auto &visual_forward_effect = std::get<VimNavigate>(visual_forward.effect);
    expect(visual_forward_effect.selection.anchor == selection.anchor &&
               visual_forward_effect.first_visible == LineNumber{14} &&
               buffer.position_of(visual_forward_effect.selection.caret).line == LineNumber{14},
           "VISUAL Ctrl-f preserves the anchor and uses the NORMAL viewport transition");
    const auto visual_back = vim_step(visual, view, VimKey{VimSpecialKey::control_b});
    const auto &visual_back_effect = std::get<VimNavigate>(visual_back.effect);
    expect(visual_back_effect.selection.anchor == selection.anchor &&
               visual_back_effect.first_visible == LineNumber{1} &&
               buffer.position_of(visual_back_effect.selection.caret).line == LineNumber{7},
           "VISUAL Ctrl-b preserves the anchor and uses the NORMAL viewport transition");
}

void verify_vim_insert_page_move_breaks_undo()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("x\nx")});
    static_cast<void>(controller.apply_frame(VisibleLines{2}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, "ia<PageDown>b<Esc>u");
    expect(whole_vim_body(controller) == "ax\nx",
           "undo after INSERT PageDown takes back only the second insertion");
    vim_replay(controller, "u");
    expect(whole_vim_body(controller) == "x\nx",
           "the earlier insertion remains a separate undo unit");
}

namespace
{
// 行単位と矩形の VISUAL の `S` も文字単位と同じ `visual_edit_line` → `visual_unchanged` を通る
// （V-1676 の L5・surround #1001 が `S` を取るまでの退行の防ぎ）。
void verify_wide_visual_substitute_line_does_nothing(const TextBuffer &buffer,
                                                     const VimState &resting,
                                                     const Selection &selection)
{
    for (const VimMode mode : {VimMode::visual_line, VimMode::visual_block})
    {
        VimState wide = resting;
        wide.mode = mode;
        const auto step =
            vim_step(wide, VimEditorView{buffer, selection, VimViewport{LineNumber{1}, 64, 0}},
                     VimKey{VimCharacter{U'S'}});
        expect(std::holds_alternative<VimNoEffect>(step.effect),
               "S does nothing in linewise and blockwise VISUAL");
        expect(step.next.mode == mode, "and stays in the same VISUAL mode");
    }
}
} // namespace

// VISUAL の入口は選択そのもの（ADR 0018 の決定 2）。NORMAL / INSERT は anchor を読まない。
void verify_vim_visual_step_edges()
{
    const auto text = TextBuffer::from_utf8("abc\ndef");
    expect(text.has_value(), "the two line buffer parses");
    const auto &buffer = text.value();
    const VimState resting =
        nenenib::core::vim_resting_state(VimRegister{std::string{}, VimRegisterKind::characters});
    const auto entered = vim_step(
        resting, VimEditorView{buffer, collapsed_at(Offset{1}), VimViewport{LineNumber{1}, 64, 0}},
        VimKey{VimCharacter{U'v'}});
    expect(entered.next.mode == VimMode::visual, "v enters VISUAL");
    expect(std::get<VimSelect>(entered.effect).selection == Selection{Offset{1}, Offset{1}},
           "and anchors the selection where the caret is");
    VimState visual = resting;
    visual.mode = VimMode::visual;
    const Selection selection{Offset{1}, Offset{2}};
    // VISUAL で効かない鍵は選択もモードも動かさない（決定 7）。`<CR>` は ADR 0048 の決定 9 で
    // `+` と同じ移動に、`<BS>` は ADR 0049 で行をまたぐ h に、`u` は ADR 0015 の決定 10 で
    // 小文字化になったので、ここには効かない文字 `Z` `Q` と `.` を置く。`D` は #1417 で行単位の
    // 削除になった（fixture visual-line-command- が測る）。`A` は #1436 で選択の終わりの INSERT に
    // なった（fixture visual-change-key- が測る）。`p` は #1418 で選択の置き換えになった（fixture
    // visual-put- が測る）。`S` は NORMAL では `cc` になった（#768）が、VISUAL では surround の
    // `S{char}` に残すので何もしない（ADR 0018 の追補 #1436・ADR 0165 の決定 5）。
    for (const VimKey &key :
         {VimKey{VimCharacter{U'.'}}, VimKey{VimCharacter{U'Z'}}, VimKey{VimCharacter{U'Q'}},
          VimKey{VimSpecialKey::control_r}, VimKey{VimCharacter{U'z'}}, VimKey{VimCharacter{U'S'}}})
    {
        const auto step = vim_step(
            visual, VimEditorView{buffer, selection, VimViewport{LineNumber{1}, 64, 0}}, key);
        expect(std::holds_alternative<VimNoEffect>(step.effect),
               "a key outside this slice does nothing in VISUAL");
        expect(step.next.mode == VimMode::visual, "and stays in VISUAL");
    }
    verify_wide_visual_substitute_line_does_nothing(buffer, resting, selection);
    const auto escaped =
        vim_step(visual, VimEditorView{buffer, selection, VimViewport{LineNumber{1}, 64, 0}},
                 VimKey{VimSpecialKey::escape});
    expect(std::get<VimMoveTo>(escaped.effect).caret == Offset{2}, "Esc leaves the caret alone");
    expect(escaped.next.mode == VimMode::normal, "and goes back to NORMAL");
    // 表示の範囲と操作の範囲は同じ 1 本（決定 5 / ADR 0018 の強制）。
    const auto characters = vim_visual_range(buffer, selection, VimMode::visual);
    expect(characters.range == OffsetRange{Offset{1}, Offset{3}} &&
               characters.kind == VimRegisterKind::characters,
           "the charwise range takes the character under the far end");
    const auto lines = vim_visual_range(buffer, selection, VimMode::visual_line);
    expect(lines.range == OffsetRange{Offset{0}, Offset{3}} && lines.kind == VimRegisterKind::lines,
           "the linewise range takes whole lines");
    const auto across =
        vim_visual_range(buffer, Selection{Offset{1}, Offset{5}}, VimMode::visual_line);
    expect(across.range == OffsetRange{Offset{0}, Offset{7}}, "and spans both lines");
    const auto none = vim_visual_range(buffer, collapsed_at(Offset{2}), VimMode::normal);
    expect(is_empty(none.range), "NORMAL has no visual range");
    const auto inserting_none = vim_visual_range(buffer, collapsed_at(Offset{2}), VimMode::insert);
    expect(is_empty(inserting_none.range), "and neither has INSERT");
}

namespace
{
// `gt` `gT` の engine（ADR 0057 の決定 2）。鍵を順に流し、最後の 1 鍵の結果を返す。本文と選択と
// タブの値は鍵のあいだで変えない（engine が借用だけすることを見る）。
[[nodiscard]] nenenib::core::VimStep tab_step(std::string_view keys, nenenib::core::VimTabs tabs)
{
    const auto text = TextBuffer::from_utf8("abc def");
    const auto &buffer = text.value();
    const Selection selection = collapsed_at(Offset{4});
    const VimEditorView view{buffer, selection, VimViewport{LineNumber{1}, 64, 0},
                             nenenib::core::VimKeySource::typed, tabs};
    nenenib::core::VimStep last{
        nenenib::core::vim_resting_state(VimRegister{std::string{}, VimRegisterKind::characters}),
        VimNoEffect{}};
    for (const VimKey &key : vim_keys_of(keys))
    {
        last = vim_step(last.next, view, key);
    }
    return last;
}

[[nodiscard]] bool switched_to(const nenenib::core::VimStep &step, std::size_t index)
{
    const auto *const effect = std::get_if<nenenib::core::VimSwitchTab>(&step.effect);
    return effect != nullptr && effect->index == index && !step.failure.has_value() &&
           step.next.mode == VimMode::normal && !step.next.count.has_value() &&
           !step.next.input_wait.has_value();
}

[[nodiscard]] bool refused_tab(const nenenib::core::VimStep &step, VimMode mode)
{
    return std::holds_alternative<VimNoEffect>(step.effect) && step.failure.has_value() &&
           step.next.mode == mode && !step.next.count.has_value() &&
           !step.next.pending.has_value() && !step.next.input_wait.has_value();
}

void verify_vim_tab_steps()
{
    using nenenib::core::VimTabs;
    const VimTabs three{1, 3};
    expect(switched_to(tab_step("gt", three), 2) && switched_to(tab_step("gT", three), 0),
           "gt and gT name the neighbouring tab");
    expect(switched_to(tab_step("gt", VimTabs{2, 3}), 0) &&
               switched_to(tab_step("gT", VimTabs{0, 3}), 2),
           "gt and gT wrap around the band");
    expect(switched_to(tab_step("3gt", three), 2) && switched_to(tab_step("1gt", three), 0) &&
               switched_to(tab_step("2gt", three), 1),
           "a count before gt is the tab number, the current tab included");
    expect(switched_to(tab_step("2gT", three), 2) && switched_to(tab_step("9gT", three), 1),
           "a count before gT goes back that many tabs and wraps");
    const auto outside = tab_step("4gt", three);
    expect(refused_tab(outside, VimMode::normal) &&
               outside.failure == std::optional{nenenib::core::VimRepeatFailure::not_moved},
           "a tab number past the band fails without an effect");
    expect(switched_to(tab_step("gt", VimTabs{0, 1}), 0) &&
               switched_to(tab_step("3gT", VimTabs{0, 1}), 0) &&
               refused_tab(tab_step("2gt", VimTabs{0, 1}), VimMode::normal),
           "with one tab gt and gT stay and 2gt fails");
    for (const std::string_view keys : {"dgt", "ygt", "cgt", "d2gt", "dgT"})
    {
        expect(refused_tab(tab_step(keys, three), VimMode::normal),
               "an operator before gt is cancelled with a failure");
    }
    expect(switched_to(tab_step("vgt", three), 2), "gt in VISUAL switches and rests in NORMAL");
    expect(refused_tab(tab_step("v9gt", three), VimMode::visual),
           "a failing gt in VISUAL keeps VISUAL");
    const auto after_change = tab_step("xgt", three);
    expect(after_change.next.last_change.has_value() &&
               after_change.next.last_change.value().keys.owned_keys() == vim_keys_of("x"),
           "gt keeps the last change for the dot");
}

[[nodiscard]] bool same_vim_effect(const nenenib::core::VimEffect &left,
                                   const nenenib::core::VimEffect &right)
{
    if (left.index() != right.index())
    {
        return false;
    }
    if (const auto *navigate = std::get_if<VimNavigate>(&left))
    {
        const auto &other = std::get<VimNavigate>(right);
        return navigate->selection == other.selection &&
               navigate->first_visible == other.first_visible;
    }
    if (const auto *moved = std::get_if<VimMoveTo>(&left))
    {
        return moved->caret == std::get<VimMoveTo>(right).caret;
    }
    if (const auto *selected = std::get_if<VimSelect>(&left))
    {
        return selected->selection == std::get<VimSelect>(right).selection;
    }
    if (const auto *removed = std::get_if<nenenib::core::VimRemoveLines>(&left))
    {
        return removed->range == std::get<nenenib::core::VimRemoveLines>(right).range;
    }
    return true;
}

[[nodiscard]] bool same_vim_step(const nenenib::core::VimStep &left,
                                 const nenenib::core::VimStep &right)
{
    return same_vim_effect(left.effect, right.effect) && left.next.mode == right.next.mode &&
           left.next.count == right.next.count &&
           left.next.pending.has_value() == right.next.pending.has_value() &&
           left.next.scroll_lines == right.next.scroll_lines &&
           left.failure.has_value() == right.failure.has_value() &&
           left.viewport_request == right.viewport_request;
}

[[nodiscard]] VimState vim_state_after(std::string_view keys, const VimEditorView &view)
{
    VimState state =
        nenenib::core::vim_resting_state(VimRegister{std::string{}, VimRegisterKind::characters});
    for (const VimKey &key : vim_keys_of(keys))
    {
        state = vim_step(state, view, key).next;
    }
    return state;
}

// 両方に値があるときだけ中身を比べる。片方だけなら違う。
template <typename Value, typename Same>
[[nodiscard]] bool same_optional(const std::optional<Value> &left,
                                 const std::optional<Value> &right, Same same)
{
    if (!left.has_value() || !right.has_value())
    {
        return left.has_value() == right.has_value();
    }
    return same(left.value(), right.value());
}

[[nodiscard]] bool same_vim_register(const VimRegisterSnapshot &left,
                                     const VimRegisterSnapshot &right)
{
    const VimRegister &before = left.value();
    const VimRegister &after = right.value();
    return before.text == after.text && before.kind == after.kind && before.width == after.width;
}

[[nodiscard]] bool same_vim_registers(const VimState &left, const VimState &right)
{
    return same_vim_register(left.unnamed_register, right.unnamed_register) &&
           same_vim_register(left.small_delete, right.small_delete) &&
           same_vim_register(left.clipboard, right.clipboard) &&
           std::ranges::equal(left.registers.registers, right.registers.registers,
                              same_vim_register) &&
           std::ranges::equal(left.numbered.registers, right.numbered.registers, same_vim_register);
}

[[nodiscard]] bool same_vim_record(const std::optional<VimRepeatRecord> &left,
                                   const std::optional<VimRepeatRecord> &right)
{
    return same_optional(left, right,
                         [](const VimRepeatRecord &before, const VimRepeatRecord &after)
                         {
                             return before.count == after.count &&
                                    before.visual.has_value() == after.visual.has_value() &&
                                    before.keys.owned_keys() == after.keys.owned_keys();
                         });
}

[[nodiscard]] bool same_vim_waits(const VimState &left, const VimState &right)
{
    return same_optional(
               left.pending, right.pending,
               [](const VimPendingOperator &before, const VimPendingOperator &after)
               { return before.operation == after.operation && before.count == after.count; }) &&
           same_optional(left.selected_register, right.selected_register,
                         [](const VimRegisterSelection &before, const VimRegisterSelection &after)
                         {
                             return before.target == after.target && before.name == after.name &&
                                    before.append == after.append;
                         }) &&
           same_optional(left.insert_repeat, right.insert_repeat,
                         [](const VimInsertRepeat &before, const VimInsertRepeat &after)
                         {
                             return before.remaining == after.remaining &&
                                    before.keys.owned_keys() == after.keys.owned_keys();
                         }) &&
           left.input_wait.has_value() == right.input_wait.has_value();
}

// 表示領域や文字組みを求めた step が何も消費しないこと。回数・オペレータ・レジスタ・録画・`.` の
// 記録・欲しい列を比べる（VimState は == を持たないので欄ごと）。
[[nodiscard]] bool same_vim_memory(const VimState &left, const VimState &right)
{
    return left.mode == right.mode && left.count == right.count &&
           left.wanted_column == right.wanted_column && left.scroll_lines == right.scroll_lines &&
           left.last_macro == right.last_macro && same_vim_waits(left, right) &&
           same_vim_record(left.recording, right.recording) &&
           same_vim_record(left.last_change, right.last_change) &&
           same_optional(left.macro_recording, right.macro_recording,
                         [](const VimMacroRecording &before, const VimMacroRecording &after)
                         {
                             return before.name == after.name && before.append == after.append &&
                                    before.keys.owned_keys() == after.keys.owned_keys();
                         }) &&
           same_vim_registers(left, right);
}

// 画面を読む鍵は表示領域が無ければ要求だけを立てて状態を動かさず、渡して流し直すと最初から
// 渡したのと同じ結果になる（ADR 0129 の決定 1・3）。録画・レジスタ・`.` の記録も消費しない。
void verify_vim_viewport_reading_keys(const VimEditorView &shown, const VimEditorView &hidden)
{
    constexpr std::array<std::pair<std::string_view, std::string_view>, 32> reading{{
        {"", "H"},          {"", "M"},        {"", "L"},           {"3", "H"},
        {"2", "L"},         {"d", "L"},       {"y2", "H"},         {"v", "H"},
        {"", "<C-d>"},      {"5", "<C-u>"},   {"", "<C-f>"},       {"", "<C-b>"},
        {"", "<PageDown>"}, {"", "<PageUp>"}, {"i", "<PageDown>"}, {"i", "<PageUp>"},
        {"v", "<C-d>"},     {"V", "H"},       {"V", "M"},          {"V", "L"},
        {"<C-v>", "H"},     {"<C-v>", "M"},   {"<C-v>", "L"},      {"xqa", "H"},
        {"\"ayyqb", "M"},   {"\"b", "L"},     {"g", "0"},          {"g", "$"},
        {"g", "m"},         {"yg", "m"},      {"dg", "$"},         {"vg", "0"},
    }};
    for (const auto &[before, key] : reading)
    {
        const VimState state = vim_state_after(before, shown);
        const VimKey last = vim_keys_of(key).front();
        const auto requested = vim_step(state, hidden, last);
        expect(requested.viewport_request && !requested.layout_request.has_value() &&
                   std::holds_alternative<VimNoEffect>(requested.effect),
               "a key that reads the screen requests the viewport without an effect");
        expect(same_vim_memory(requested.next, state),
               "the viewport request consumes no count, operator, register, recording or record");
        expect(same_vim_step(vim_step(requested.next, shown, last), vim_step(state, shown, last)),
               "the answered key matches a step that had the viewport from the start");
    }
}

// 読まない鍵は要求しない（ADR 0129 の決定 1）。gM は行の本文の幅だけを読む（ADR 0147 の決定 2）。
void verify_vim_viewport_blind_keys(const VimEditorView &shown, const VimEditorView &hidden)
{
    constexpr std::array<std::pair<std::string_view, std::string_view>, 14> blind{{
        {"", "h"},
        {"", "j"},
        {"", "k"},
        {"", "l"},
        {"", "w"},
        {"", "b"},
        {"", "x"},
        {"", "i"},
        {"i", "a"},
        {"i", "<Esc>"},
        {"d", "j"},
        {"g", "M"},
        {"3g", "M"},
        {"dg", "M"},
    }};
    for (const auto &[before, key] : blind)
    {
        const VimState state = vim_state_after(before, shown);
        const VimKey last = vim_keys_of(key).front();
        const auto stepped = vim_step(state, hidden, last);
        expect(!stepped.viewport_request && same_vim_step(stepped, vim_step(state, shown, last)),
               "a key that does not read the screen steps without the viewport");
    }
}

// 折り返しの試料の行の画面行数。行 n は 1 + n % 3 行。
[[nodiscard]] std::vector<VimLineRows> wrapped_rows_of(std::size_t lines)
{
    std::vector<VimLineRows> rows;
    for (std::size_t line = 1; line <= lines; ++line)
    {
        rows.push_back(VimLineRows{LineNumber{line}, 1 + (line % 3)});
    }
    return rows;
}

constexpr VimViewport wrapped_viewport{LineNumber{7}, 10, 1};

// controller と同じ順で 1 つの要求に応える。文字組みの要求は viewport を渡した後にだけ来る。
void answer_wrapped_request(const nenenib::core::VimStep &step, VimEditorView &view,
                            std::vector<VimLineRows> &rows, std::span<const VimLineRows> all)
{
    expect(!(step.viewport_request && step.layout_request.has_value()),
           "a step asks for one thing at a time");
    if (step.viewport_request)
    {
        expect(!view.viewport.has_value(), "the viewport is requested once");
        view.viewport = wrapped_viewport;
        return;
    }
    expect(view.viewport.has_value(), "the layout request follows the viewport");
    const LineNumber line = step.layout_request.value_or(LineNumber{1});
    const auto found = std::ranges::lower_bound(rows, line.value, {}, [](const VimLineRows &value)
                                                { return value.line.value; });
    rows.insert(found, all[line.value - 1]);
    view.layout.lines = rows;
}

// 表示領域も行の画面行数も無い所から、要求に順に応えて同じ鍵を流し直した結果。
[[nodiscard]] nenenib::core::VimStep answered_wrapped(const VimState &state,
                                                      const VimEditorView &hidden,
                                                      const VimKey &key,
                                                      std::span<const VimLineRows> all)
{
    std::vector<VimLineRows> rows;
    VimEditorView view = hidden;
    auto step = vim_step(state, view, key);
    expect(step.viewport_request,
           "a wrapped key that reads the screen asks for the viewport first");
    for (std::size_t round = 0;
         round <= all.size() && (step.viewport_request || step.layout_request.has_value()); ++round)
    {
        expect(same_vim_memory(step.next, state), "a wrapped request consumes nothing");
        answer_wrapped_request(step, view, rows, all);
        step = vim_step(state, view, key);
    }
    return step;
}

// 折り返しが有効でも、viewport の要求 → 行の画面行数の要求の往復に応えると、最初から全部を
// 渡したのと同じ結果になる（ADR 0129 の決定 1・2）。
void verify_vim_wrapped_viewport_request()
{
    const auto text = TextBuffer::from_utf8(vim_lines(30));
    expect(text.has_value(), "the wrapped viewport request sample parses");
    const auto &buffer = text.value();
    const Selection selection = collapsed_at(buffer.line_start(LineNumber{10}));
    const auto all = wrapped_rows_of(30);
    const VimEditorView full{buffer,           selection,
                             wrapped_viewport, VimKeySource::typed,
                             VimTabs{0, 1},    VimLayoutView{true, all}};
    const VimEditorView hidden{buffer,        selection,
                               std::nullopt,  VimKeySource::typed,
                               VimTabs{0, 1}, VimLayoutView{true, {}}};
    constexpr std::array<std::pair<std::string_view, std::string_view>, 7> keys{{
        {"", "H"},
        {"", "L"},
        {"v", "M"},
        {"V", "L"},
        {"", "<C-d>"},
        {"", "<C-f>"},
        {"", "<PageUp>"},
    }};
    for (const auto &[before, key] : keys)
    {
        const VimState state = vim_state_after(before, full);
        const VimKey last = vim_keys_of(key).front();
        const auto answered = answered_wrapped(state, hidden, last, all);
        expect(!answered.viewport_request && !answered.layout_request.has_value() &&
                   same_vim_step(answered, vim_step(state, full, last)),
               "the answered wrapped key matches a step that had everything from the start");
    }
}

// 画面行の単位（ADR 0144 の決定 2・5）。8 字ごとに折り返す 1 行 40 字の行を、controller と同じ順で
// 問いに答えて流す。line の単位は同じ鍵で画面行を問わず、1 行の文書では動かない（今日のまま）。
[[nodiscard]] nenenib::core::VimRowSpan row_span_of(const TextBuffer &text,
                                                    const nenenib::core::VimRowRequest &request)
{
    constexpr std::size_t width = 8;
    const std::size_t length = text.line_end(request.line).value;
    const std::size_t rows = (length + width - 1) / width;
    const auto *const at = std::get_if<nenenib::core::Offset>(&request.target);
    const std::size_t row = at != nullptr ? std::min(at->value / width, rows - 1)
                                          : std::get<std::size_t>(request.target);
    return nenenib::core::VimRowSpan{request.line,
                                     row,
                                     nenenib::core::Offset{row * width},
                                     nenenib::core::Offset{std::min((row + 1) * width, length)},
                                     rows,
                                     row * width};
}

// 窓の初めのキャレットと先頭の画面行（rows_answered は 1 段目の 3 字目・最初の画面行）。
using RowStart = std::pair<nenenib::core::Offset, std::size_t>;
using UnitKey = std::pair<nenenib::core::VimScrollUnit, VimKey>;

[[nodiscard]] nenenib::core::VimStep rows_walked(const VimState &state, const TextBuffer &text,
                                                 const UnitKey &pressed, RowStart start)
{
    const auto &[unit, key] = pressed;
    const auto [caret, first_row] = start;
    const Selection selection = collapsed_at(caret);
    std::vector<VimLineRows> rows;
    std::vector<nenenib::core::VimRowSpan> spans;
    VimEditorView view{text,          selection,
                       std::nullopt,  VimKeySource::typed,
                       VimTabs{0, 1}, VimLayoutView{true, rows, unit, spans}};
    auto step = vim_step(state, view, key);
    for (std::size_t round = 0; round < 16; ++round)
    {
        if (step.viewport_request)
        {
            view.viewport = VimViewport{LineNumber{1}, 3, first_row};
        }
        else if (step.layout_request.has_value())
        {
            rows.push_back(VimLineRows{step.layout_request.value(), 5});
            view.layout.lines = rows;
        }
        else if (step.row_request.has_value())
        {
            expect(unit == nenenib::core::VimScrollUnit::row, "only the row unit asks for rows");
            spans.push_back(row_span_of(text, step.row_request.value()));
            view.layout.spans = spans;
        }
        else
        {
            break;
        }
        step = vim_step(state, view, key);
    }
    return step;
}

[[nodiscard]] nenenib::core::VimStep rows_answered(const VimState &state, const TextBuffer &text,
                                                   nenenib::core::VimScrollUnit unit,
                                                   const VimKey &key)
{
    return rows_walked(state, text, UnitKey{unit, key}, RowStart{nenenib::core::Offset{2}, 0});
}

// 索引を持つ本文の桁は、行を写して数えた桁と同じ（ADR 0144・VirtualColumn の 1 本）。
void verify_indexed_virtual_columns()
{
    const auto plain = TextBuffer::from_utf8("a\t\xE6\x97\xA5"
                                             "e\xCC\x81\x01z\n\tb\xE5\x85\xA8\t\nc");
    expect(plain.has_value(), "the indexed column sample parses");
    const TextBuffer indexed = plain.value().with_virtual_columns();
    const auto all = plain.value().text_range(nenenib::core::Offset{0},
                                              nenenib::core::Offset{plain.value().size_bytes()});
    bool same = true;
    for (nenenib::core::Offset at{0}; at.value <= all.size();
         at = at.value < all.size() ? nenenib::core::next_code_point(all, at)
                                    : nenenib::core::Offset{all.size() + 1})
    {
        same = same &&
               nenenib::core::caret_virtual_column(indexed, at) ==
                   nenenib::core::caret_virtual_column(plain.value(), at) &&
               nenenib::core::virtual_column(indexed, at) ==
                   nenenib::core::virtual_column(plain.value(), at);
    }
    expect(same, "an indexed text answers the same virtual columns as a copied line");
}

// 塊（約 64 KiB）の境をまたぐ本文でも、索引の桁は行を写して数えた桁と同じ（I-5）。Tab・全角・
// 結合文字・制御文字の並びが塊の境で割れる。境の前後と一定の間隔の位置で照合する。
void verify_indexed_columns_across_chunks()
{
    std::string line;
    while (line.size() < 200'000)
    {
        line += "ab\t\xE6\x97\xA5"
                "e\xCC\x81\x01z\t";
    }
    const auto plain = TextBuffer::from_utf8(line + "\n" + line);
    expect(plain.has_value(), "the chunked column sample parses");
    const TextBuffer indexed = plain.value().with_virtual_columns();
    const auto chunks = indexed.virtual_columns().value().get().chunks();
    expect(chunks.size() >= 4, "the sample spans several chunks");
    const auto all = plain.value().text_range(nenenib::core::Offset{0},
                                              nenenib::core::Offset{plain.value().size_bytes()});
    const auto near_boundary = [&chunks](std::size_t at)
    {
        return std::ranges::any_of(chunks, [at](const auto &chunk)
                                   { return at + 64 >= chunk.start && at <= chunk.start + 64; });
    };
    bool same = true;
    std::size_t checked = 0;
    for (nenenib::core::Offset at{0}; at.value < all.size();
         at = nenenib::core::next_code_point(all, at))
    {
        if (!near_boundary(at.value) && at.value % 4'099 != 0)
        {
            continue;
        }
        ++checked;
        same = same &&
               nenenib::core::caret_virtual_column(indexed, at) ==
                   nenenib::core::caret_virtual_column(plain.value(), at) &&
               nenenib::core::virtual_column(indexed, at) ==
                   nenenib::core::virtual_column(plain.value(), at);
    }
    expect(same && checked > 100,
           "an indexed text answers the same columns as a copied line across chunk boundaries");
}

void verify_vim_row_unit_pages()
{
    const auto text = TextBuffer::from_utf8(std::string(40, 'a'));
    expect(text.has_value(), "the row unit sample parses");
    const Selection origin = collapsed_at(nenenib::core::Offset{2});
    const VimState state = vim_state_after("", VimEditorView{text.value(), origin, std::nullopt});
    const VimKey page = vim_keys_of("<PageDown>").front();
    const auto rowed = rows_answered(state, text.value(), nenenib::core::VimScrollUnit::row, page);
    const auto *const down = std::get_if<VimNavigate>(&rowed.effect);
    expect(down != nullptr && down->first_visible == LineNumber{1} && down->first_row == 3 &&
               down->selection.caret == nenenib::core::Offset{26},
           "the row unit PgDn moves the top and the caret 3 screen rows on the same column");
    const auto lined = rows_answered(state, text.value(), nenenib::core::VimScrollUnit::line, page);
    const auto *const stayed = std::get_if<VimNavigate>(&lined.effect);
    expect(stayed != nullptr && stayed->first_row == 0 &&
               stayed->selection.caret == nenenib::core::Offset{2},
           "the line unit PgDn of a one-line text stays put as before");
    // Ctrl-e Ctrl-y の格子の形（ADR 0019 の追補 #1232）。先頭を 1 画面行送り、窓の上へ出た
    // キャレットは同じ桁で窓の最上段へ。1 行目の最初の画面行の Ctrl-y は何も変えない。
    const auto scrolled = rows_answered(state, text.value(), nenenib::core::VimScrollUnit::row,
                                        vim_keys_of("<C-e>").front());
    const auto *const line_down = std::get_if<VimNavigate>(&scrolled.effect);
    expect(line_down != nullptr && line_down->first_visible == LineNumber{1} &&
               line_down->first_row == 1 &&
               line_down->selection.caret == nenenib::core::Offset{10} &&
               line_down->topline == nenenib::core::VimToplineSettle::kept,
           "the row unit Ctrl-e moves the top one screen row and pushes the caret into the window");
    const auto held = rows_answered(state, text.value(), nenenib::core::VimScrollUnit::row,
                                    vim_keys_of("<C-y>").front());
    const auto *const line_up = std::get_if<VimNavigate>(&held.effect);
    expect(line_up != nullptr && line_up->first_row == 0 &&
               line_up->selection.caret == nenenib::core::Offset{2} && !held.failure.has_value(),
           "the row unit Ctrl-y at the first screen row changes nothing and does not fail");
    // 回数は本文の最後の画面行で止まり（5 画面行の行で最後の段・first_row 4
    // が先頭）、上へ出たキャレットは同じ 桁で最上段へ。最後の画面行が先頭の窓の Ctrl-e
    // は何も変えず失敗もしない（後半の端）。
    const auto counted = vim_state_after("5", VimEditorView{text.value(), origin, std::nullopt});
    const auto clamped = rows_answered(counted, text.value(), nenenib::core::VimScrollUnit::row,
                                       vim_keys_of("<C-e>").front());
    const auto *const to_last = std::get_if<VimNavigate>(&clamped.effect);
    expect(to_last != nullptr && to_last->first_row == 4 &&
               to_last->selection.caret == nenenib::core::Offset{34} &&
               !clamped.failure.has_value(),
           "the row unit 5 Ctrl-e stops the top at the last screen row and keeps the column");
    const auto at_end =
        rows_walked(state, text.value(),
                    UnitKey{nenenib::core::VimScrollUnit::row, vim_keys_of("<C-e>").front()},
                    RowStart{nenenib::core::Offset{34}, 4});
    const auto *const end_held = std::get_if<VimNavigate>(&at_end.effect);
    expect(end_held != nullptr && end_held->first_row == 4 &&
               end_held->selection.caret == nenenib::core::Offset{34} &&
               !at_end.failure.has_value(),
           "the row unit Ctrl-e at the last screen row changes nothing and does not fail");
}

// 縦の位置合わせの替え玉（ADR 0146 の決定 5・8）。どの行も grid_width 字ごとに折り返し、
// controller と同じ順で行の画面行数と画面行の問いに答える。
constexpr std::size_t grid_width = 8;

[[nodiscard]] nenenib::core::VimRowSpan grid_span_of(const TextBuffer &text,
                                                     const nenenib::core::VimRowRequest &request)
{
    const std::size_t start = text.line_start(request.line).value;
    const std::size_t length = text.line_end(request.line).value - start;
    const std::size_t rows = std::max<std::size_t>((length + grid_width - 1) / grid_width, 1);
    const auto *const at = std::get_if<Offset>(&request.target);
    const std::size_t row = at != nullptr ? std::min((at->value - start) / grid_width, rows - 1)
                                          : std::get<std::size_t>(request.target);
    return nenenib::core::VimRowSpan{request.line,
                                     row,
                                     Offset{start + (row * grid_width)},
                                     Offset{start + std::min((row + 1) * grid_width, length)},
                                     rows,
                                     row * grid_width};
}

[[nodiscard]] std::size_t grid_rows_of(const TextBuffer &text, LineNumber line)
{
    const std::size_t length = text.line_end(line).value - text.line_start(line).value;
    return std::max<std::size_t>((length + grid_width - 1) / grid_width, 1);
}

// 行の画面行数か画面行の問いに 1 つ答える。答えたら真（問いが無ければ偽）。表示領域は先に渡す。
[[nodiscard]] bool answer_aligned_request(const nenenib::core::VimStep &step, VimEditorView &view,
                                          std::vector<VimLineRows> &rows,
                                          std::vector<nenenib::core::VimRowSpan> &spans)
{
    if (step.layout_request.has_value())
    {
        const LineNumber line = step.layout_request.value();
        rows.push_back(VimLineRows{line, grid_rows_of(view.text, line)});
        std::ranges::sort(rows, {}, [](const VimLineRows &value) { return value.line.value; });
        view.layout.lines = rows;
        return true;
    }
    if (!step.row_request.has_value())
    {
        return false;
    }
    spans.push_back(grid_span_of(view.text, step.row_request.value()));
    view.layout.spans = spans;
    return true;
}

// keys の最後の鍵を、前の鍵を流した状態から往復させて解く。
[[nodiscard]] nenenib::core::VimStep aligned_answered(const VimEditorView &start,
                                                      VimViewport viewport,
                                                      nenenib::core::VimScrollUnit unit,
                                                      std::string_view keys)
{
    std::vector<VimLineRows> rows;
    std::vector<nenenib::core::VimRowSpan> spans;
    VimEditorView view{start.text,    start.selection,
                       viewport,      VimKeySource::typed,
                       VimTabs{0, 1}, VimLayoutView{true, rows, unit, spans}};
    const auto all = vim_keys_of(keys);
    const VimState state = vim_state_after(keys.substr(0, keys.size() - 1), view);
    auto step = vim_step(state, view, all.back());
    for (std::size_t round = 0; round < 64 && answer_aligned_request(step, view, rows, spans);
         ++round)
    {
        step = vim_step(state, view, all.back());
    }
    return step;
}

[[nodiscard]] bool navigated_to(const nenenib::core::VimStep &step, LineNumber first,
                                std::size_t first_row, Offset caret)
{
    const auto *const navigate = std::get_if<VimNavigate>(&step.effect);
    return navigate != nullptr && navigate->first_visible == first &&
           navigate->first_row == first_row && navigate->selection.caret == caret &&
           !navigate->first_column.has_value();
}

// 格子の巨大な 1 行（400 字・50 画面行）では、zt zz zb
// がキャレットの画面行（25）を画面の上・中・下へ
// 置き、文書の先頭の画面行で止まる。キャレットは動かない。
void verify_vim_grid_alignment_rows()
{
    const auto text = TextBuffer::from_utf8(std::string(400, 'a'));
    expect(text.has_value(), "the grid alignment sample parses");
    const VimEditorView view{text.value(), collapsed_at(Offset{200}), std::nullopt};
    const VimViewport viewport{LineNumber{1}, 5, 20};
    constexpr auto row = nenenib::core::VimScrollUnit::row;
    expect(
        navigated_to(aligned_answered(view, viewport, row, "zt"), LineNumber{1}, 25, Offset{200}),
        "grid zt puts the caret screen row at the top of the screen");
    expect(
        navigated_to(aligned_answered(view, viewport, row, "zz"), LineNumber{1}, 23, Offset{200}),
        "grid zz puts the caret screen row in the middle of the screen");
    expect(
        navigated_to(aligned_answered(view, viewport, row, "zb"), LineNumber{1}, 21, Offset{200}),
        "grid zb puts the caret screen row at the bottom of the screen");
    const VimEditorView near_top{text.value(), collapsed_at(Offset{17}), std::nullopt};
    expect(
        navigated_to(aligned_answered(near_top, viewport, row, "zb"), LineNumber{1}, 0, Offset{17}),
        "grid zb stops at the first screen row of the document");
}

// 格子の z.
// は行の最初の非空白へ動き、その画面行を中央に置く（前の行をまたいで上へ歩く）。短い行だけの
// 文書では、格子の 3 鍵は wrap on の text 形と同じ先頭に着く（first_row は 0）。
void verify_vim_grid_alignment_lines()
{
    const auto indented = TextBuffer::from_utf8("a\nb\nc\nd\n   " + std::string(397, 'a'));
    expect(indented.has_value(), "the grid first non-blank sample parses");
    const Offset giant = indented.value().line_start(LineNumber{5});
    const VimEditorView view{indented.value(), collapsed_at(Offset{giant.value + 200}),
                             std::nullopt};
    constexpr auto row = nenenib::core::VimScrollUnit::row;
    expect(navigated_to(aligned_answered(view, VimViewport{LineNumber{5}, 5, 20}, row, "z."),
                        LineNumber{3}, 0, Offset{giant.value + 3}),
           "grid z. moves to the first non-blank and centres its screen row");
    const auto lines = TextBuffer::from_utf8(vim_lines(30));
    expect(lines.has_value(), "the short line sample parses");
    const VimEditorView short_lines{
        lines.value(), collapsed_at(lines.value().line_start(LineNumber{15})), std::nullopt};
    const VimViewport viewport{LineNumber{10}, 10, 0};
    for (const std::string_view keys : {"zt", "zz", "zb"})
    {
        const auto grid = aligned_answered(short_lines, viewport, row, keys);
        const auto wrapped =
            aligned_answered(short_lines, viewport, nenenib::core::VimScrollUnit::line, keys);
        const auto *const lined = std::get_if<VimNavigate>(&wrapped.effect);
        expect(lined != nullptr &&
                   navigated_to(grid, lined->first_visible, 0, short_lines.selection.caret),
               "grid alignment of short lines lands where the wrapped text form does");
    }
}

// 格子の z+ z^（ADR 0146 の決定 9）。巨大な 1 行の途中が先頭の画面では、窓の 1 つ下・上の画面行は
// 同じ行にあるので、z+ も z^ も同じ行の最初の非空白へ動いてその画面行（0）を上・下に置く。短い行
// だけの文書では、格子の z+ z^ は wrap on の text 形と同じ先頭と同じキャレットに着く。
void verify_vim_grid_window_edge_alignment()
{
    const auto giant = TextBuffer::from_utf8(std::string(400, 'a'));
    expect(giant.has_value(), "the grid window edge sample parses");
    const VimEditorView view{giant.value(), collapsed_at(Offset{200}), std::nullopt};
    const VimViewport viewport{LineNumber{1}, 5, 20};
    constexpr auto row = nenenib::core::VimScrollUnit::row;
    expect(navigated_to(aligned_answered(view, viewport, row, "z+"), LineNumber{1}, 0, Offset{0}),
           "grid z+ on a giant line puts the same line on top at its first non-blank");
    expect(navigated_to(aligned_answered(view, viewport, row, "z^"), LineNumber{1}, 0, Offset{0}),
           "grid z^ on a giant line puts the same line at the bottom at its first non-blank");
    const auto lines = TextBuffer::from_utf8(vim_lines(30));
    expect(lines.has_value(), "the short line window edge sample parses");
    const VimEditorView short_lines{
        lines.value(), collapsed_at(lines.value().line_start(LineNumber{15})), std::nullopt};
    const VimViewport window{LineNumber{10}, 10, 0};
    for (const std::string_view keys : {"z+", "z^", "5z+", "25z^"})
    {
        const auto grid = aligned_answered(short_lines, window, row, keys);
        const auto wrapped =
            aligned_answered(short_lines, window, nenenib::core::VimScrollUnit::line, keys);
        const auto *const lined = std::get_if<VimNavigate>(&wrapped.effect);
        expect(lined != nullptr &&
                   navigated_to(grid, lined->first_visible, 0, lined->selection.caret),
               "grid z+ z^ of short lines land where the wrapped text form does");
    }
}

// `t` を往復させて解き、問いが立つたびに状態を消費せず効果も無いことを確かめる。解いた一歩と、
// 答えた問いの種類（0 が行の画面行数・1 が画面行）を返す。
[[nodiscard]] std::pair<nenenib::core::VimStep, std::array<bool, 2>>
asked_while_aligning(const VimState &state, VimEditorView &view, std::vector<VimLineRows> &rows,
                     std::vector<nenenib::core::VimRowSpan> &spans)
{
    const VimKey last = vim_keys_of("t").front();
    auto step = vim_step(state, view, last);
    std::array<bool, 2> asked{};
    for (std::size_t round = 0; round < 64; ++round)
    {
        asked.at(0) = asked.at(0) || step.layout_request.has_value();
        asked.at(1) = asked.at(1) || step.row_request.has_value();
        const bool quiet =
            same_vim_memory(step.next, state) && std::holds_alternative<VimNoEffect>(step.effect);
        if (!answer_aligned_request(step, view, rows, spans))
        {
            break;
        }
        expect(quiet, "a counted alignment question consumes no count and has no effect");
        step = vim_step(state, view, last);
    }
    return {step, asked};
}

// `4zt` は回数で行を選んでから画面の先頭を決めるので、行の画面行数と画面行の問いが 1 打鍵の往復に
// 混ざる（ADR 0129 / 0146 の決定 5）。どの問いも状態を消費せず、格子と、行が画面より高い wrap on
// の text 形（今の first_row をキャレットの画面行が見える範囲に収める）が同じ先頭に着く。
void verify_vim_counted_alignment_round_trip()
{
    const auto text =
        TextBuffer::from_utf8("a\nb\nc\n" + std::string(40, 'x') + "\n" + std::string(40, 'y'));
    expect(text.has_value(), "the counted alignment sample parses");
    const Offset fifth{text.value().line_start(LineNumber{5}).value + 20};
    const Offset fourth{text.value().line_start(LineNumber{4}).value + 20};
    for (const auto unit : {nenenib::core::VimScrollUnit::row, nenenib::core::VimScrollUnit::line})
    {
        std::vector<VimLineRows> rows;
        std::vector<nenenib::core::VimRowSpan> spans;
        VimEditorView view{
            text.value(),        collapsed_at(fifth), VimViewport{LineNumber{5}, 2, 2},
            VimKeySource::typed, VimTabs{0, 1},       VimLayoutView{true, rows, unit, spans}};
        const VimState state = vim_state_after("4z", view);
        const auto [step, asked] = asked_while_aligning(state, view, rows, spans);
        expect(asked.at(0) && asked.at(1),
               "a counted alignment asks for both line rows and a screen row");
        expect(navigated_to(step, LineNumber{4}, 2, fourth),
               "4zt onto a line taller than the screen keeps the caret screen row visible");
    }
}

// gj gk の最初の欲しい列の切り詰め（ADR 0144 の決定 10）。格子の替え玉（grid_width 字ごと）で
// caret に立ち、欲しい列 wanted から keys（最後の鍵は往復させて解く）を打つ。
// 立つ所と打つ鍵の対。
using ScreenMove = std::pair<Offset, std::string_view>;

[[nodiscard]] nenenib::core::VimStep cut_screen_move(const TextBuffer &text, ScreenMove move,
                                                     std::size_t row_columns,
                                                     VimWantedColumn wanted)
{
    const auto [caret, keys] = move;
    std::vector<VimLineRows> rows;
    std::vector<nenenib::core::VimRowSpan> spans;
    VimEditorView view{
        text,
        collapsed_at(caret),
        VimViewport{LineNumber{1}, 5, 2},
        VimKeySource::typed,
        VimTabs{0, 1},
        VimLayoutView{true, rows, nenenib::core::VimScrollUnit::row, spans, row_columns}};
    VimState state =
        nenenib::core::vim_resting_state(VimRegister{std::string{}, VimRegisterKind::characters});
    state.wanted_column = wanted;
    const auto parsed = vim_keys_of(keys);
    for (std::size_t index = 0; index + 1 < parsed.size(); ++index)
    {
        state = vim_step(state, view, parsed.at(index)).next;
    }
    auto step = vim_step(state, view, parsed.back());
    for (std::size_t round = 0; round < 64 && answer_aligned_request(step, view, rows, spans);
         ++round)
    {
        step = vim_step(state, view, parsed.back());
    }
    return step;
}

[[nodiscard]] VimWantedColumn wanted_at(std::size_t column)
{
    return VimWantedColumn{nenenib::core::VimColumnWish::at_column,
                           nenenib::core::VirtualColumn{column}};
}

// 1 行目（12 字・2 画面行・n = 2 × 8 = 16）の 2 画面行目の 10 桁に立ち、31 桁を欲しい gj は
// 切った 15 桁 − 画面行の始まり 8 = 7 を 2 行目（4 字・最後の画面行）で保つ（Vim 9.1 の
// nv_screengo）。升の数 0 は切らずに 30 − 8 = 22 を保ち、$ の後は行末の印のまま。
void verify_vim_display_down_cut()
{
    const auto parsed = TextBuffer::from_utf8("aaaaaaaaaaaa\nbbbb\n" + std::string(40, 'c'));
    expect(parsed.has_value(), "the gj cut sample parses");
    const auto &text = parsed.value();
    expect(cut_screen_move(text, ScreenMove{Offset{10}, "gj"}, grid_width, wanted_at(31))
                   .next.wanted_column == std::optional{wanted_at(8)},
           "gj cuts the wanted column to the filled screen rows of the line minus one");
    expect(
        cut_screen_move(text, ScreenMove{Offset{10}, "gj"}, 0, wanted_at(31)).next.wanted_column ==
            std::optional{wanted_at(23)},
        "gj keeps the wanted column when the screen row has no cell count");
    const VimWantedColumn end{nenenib::core::VimColumnWish::at_line_end,
                              nenenib::core::VirtualColumn{1}};
    expect(
        cut_screen_move(text, ScreenMove{Offset{10}, "gj"}, grid_width, end).next.wanted_column ==
            std::optional{end},
        "gj does not cut the wanted column after $");
}

// 切るのは最初の行だけ（Vim 9.1 の nv_screengo は回数の周に入る前に 1 回）。1 行目（12 字・
// n = 16）から 2gj で短い 2 行目（2 字・n = 8）を通っても 15 − 8 = 7 を保ち、3 行目の 7 桁に着く
// （通った行で切り直すと 7 − 8 → 0 桁になる）。gk は 1 画面行の 2 行目（6 字・n = 8）から 31 桁を
// 7 に切り、1 行目（40 字）の最後の画面行の始まり 32 ＋ 7 = 39 桁に着く（切らなければ 62）。最後の
// 行（12 字）の 2 画面行目で歩き切れない gj も切った 15 桁を残す（Vim は失敗の後も curswant を
// 切ったまま・証跡 653-fix1-q1）。
void verify_vim_display_cut_first_line_only()
{
    const auto passed = TextBuffer::from_utf8("aaaaaaaaaaaa\nbb\n" + std::string(40, 'c'));
    expect(passed.has_value(), "the 2gj cut sample parses");
    const auto through =
        cut_screen_move(passed.value(), ScreenMove{Offset{10}, "2gj"}, grid_width, wanted_at(31));
    expect(through.next.wanted_column == std::optional{wanted_at(8)} &&
               std::holds_alternative<VimMoveTo>(through.effect) &&
               std::get<VimMoveTo>(through.effect).caret == Offset{16 + 7},
           "2gj cuts on the first line only and keeps the cut through a short line");
    const auto above = TextBuffer::from_utf8(std::string(40, 'c') + "\naaaaaa");
    expect(above.has_value(), "the gk cut sample parses");
    const auto up =
        cut_screen_move(above.value(), ScreenMove{Offset{41 + 5}, "gk"}, grid_width, wanted_at(31));
    expect(up.next.wanted_column == std::optional{wanted_at(40)} &&
               std::holds_alternative<VimMoveTo>(up.effect) &&
               std::get<VimMoveTo>(up.effect).caret == Offset{39},
           "gk cuts the wanted column to the filled screen rows of the line minus one");
    const auto last = TextBuffer::from_utf8(std::string(40, 'c') + "\naaaaaaaaaaaa");
    expect(last.has_value(), "the stuck gj sample parses");
    const auto stuck =
        cut_screen_move(last.value(), ScreenMove{Offset{41 + 10}, "gj"}, grid_width, wanted_at(31));
    expect(stuck.failure.has_value() && stuck.next.wanted_column == std::optional{wanted_at(16)},
           "a gj that cannot move keeps the cut wanted column");
}

// 鍵の後の着地（VimMoveTo）。効果が VimMoveTo でなければ無し。
[[nodiscard]] std::optional<Offset> moved_to(const nenenib::core::VimStep &step)
{
    const auto *const moved = std::get_if<VimMoveTo>(&step.effect);
    return moved != nullptr ? std::optional{moved->caret} : std::nullopt;
}

// 格子の g0 gm g$（ADR 0147 の決定 2・3）。替え玉は grid_width 字ごとに折り返す。1 行目（20 字・
// 3 画面行）の 2 画面行目の 10 桁に立つと、g0 は段の頭 8、gm は段の頭 + row_columns / 2（W を 8 に
// すれば 12、6 にすれば 11）、g$ は段の最後の文字 15 で欲しい列はその桁（MAXCOL でない）。短い
// 最後の段（4 字）の gm は最後の文字。3g$ は 2 画面行下（行をまたいで 2 行目の 1 画面行目の末尾）へ
// 行末の印で歩く。
void verify_vim_grid_display_line_edges()
{
    const auto parsed = TextBuffer::from_utf8(std::string(20, 'a') + "\n" + std::string(40, 'b'));
    expect(parsed.has_value(), "the grid g0 g$ gm sample parses");
    const auto &text = parsed.value();
    const auto at = [&text](ScreenMove move, std::size_t row_columns)
    { return moved_to(cut_screen_move(text, move, row_columns, wanted_at(1))); };
    expect(at(ScreenMove{Offset{10}, "g0"}, grid_width) == std::optional{Offset{8}},
           "grid g0 lands on the first character of the caret screen row");
    expect(at(ScreenMove{Offset{10}, "gm"}, grid_width) == std::optional{Offset{12}} &&
               at(ScreenMove{Offset{10}, "gm"}, 6) == std::optional{Offset{11}},
           "grid gm lands half of the row cells after the screen row start");
    expect(at(ScreenMove{Offset{18}, "gm"}, grid_width) == std::optional{Offset{19}},
           "grid gm on a short last screen row lands on the last character");
    const auto end = cut_screen_move(text, ScreenMove{Offset{10}, "g$"}, grid_width, wanted_at(1));
    expect(moved_to(end) == std::optional{Offset{15}} &&
               end.next.wanted_column == std::optional{wanted_at(16)},
           "grid g$ lands on the last character of the screen row and wants its column");
    const auto crossed =
        cut_screen_move(text, ScreenMove{Offset{10}, "3g$"}, grid_width, wanted_at(1));
    const VimWantedColumn line_end{nenenib::core::VimColumnWish::at_line_end,
                                   nenenib::core::VirtualColumn{1}};
    expect(moved_to(crossed) == std::optional{Offset{21 + 7}} && !crossed.failure.has_value() &&
               crossed.next.wanted_column == std::optional{line_end},
           "grid 3g$ walks two screen rows down across the line and wants the line end");
}

// 本文の末尾の画面行で歩き切れない {N}g$ は失敗し、行ける所（最後の画面行の末尾）まで動く。
// オペレータは打ち消して本文を変えない（Vim の nv_g_dollar_cmd・ADR 0147 の決定 3）。巨大な 1 行の
// 格子でも g0 g$ は段の端に着く。
void verify_vim_grid_display_line_failure()
{
    const auto parsed = TextBuffer::from_utf8(std::string(20, 'a') + "\n" + std::string(12, 'b'));
    expect(parsed.has_value(), "the grid 9g$ sample parses");
    const auto &text = parsed.value();
    const auto stuck =
        cut_screen_move(text, ScreenMove{Offset{22}, "9g$"}, grid_width, wanted_at(1));
    expect(stuck.failure.has_value() && moved_to(stuck) == std::optional{Offset{21 + 11}},
           "grid 9g$ past the document end fails after moving to the last screen row end");
    const auto removed =
        cut_screen_move(text, ScreenMove{Offset{22}, "d9g$"}, grid_width, wanted_at(1));
    expect(removed.failure.has_value() && moved_to(removed) == std::optional{Offset{21 + 11}},
           "grid d9g$ past the document end cancels the operator and moves the caret");
    const auto giant = TextBuffer::from_utf8(std::string(20'000, 'x'));
    expect(giant.has_value(), "the giant grid line parses");
    expect(moved_to(cut_screen_move(giant.value(), ScreenMove{Offset{16'390}, "g0"}, grid_width,
                                    wanted_at(1))) == std::optional{Offset{16'384}} &&
               moved_to(cut_screen_move(giant.value(), ScreenMove{Offset{16'390}, "g$"}, grid_width,
                                        wanted_at(1))) == std::optional{Offset{16'391}},
           "grid g0 g$ on a giant line land on the caret screen row edges");
}

// 格子の g<Home> g<End>（Issue #1522・ADR 0147 の決定 9）。g<Home> は g0 と同じ段の頭。g<End> は
// g$ の着地（段の最後の文字）から空白を左へ越えた最後の非空白で、欲しい列はその桁。段が空白だけなら
// 前の段の最後の非空白まで戻る。2g<End> は g$ と同じく 1 画面行下の段の端へ歩いてから戻り、戻った
// ので欲しい列は行末の印でなく着地の桁。巨大な 1 行の格子でも段の端に着く。
void verify_vim_grid_display_line_home_end()
{
    const auto parsed = TextBuffer::from_utf8("abcdefghij      klmn\nabcdefgh        xy");
    expect(parsed.has_value(), "the grid g<Home> g<End> sample parses");
    const auto &text = parsed.value();
    const auto at = [&text](ScreenMove move)
    { return cut_screen_move(text, move, grid_width, wanted_at(1)); };
    expect(moved_to(at(ScreenMove{Offset{10}, "g<Home>"})) == std::optional{Offset{8}},
           "grid g<Home> lands on the first character of the caret screen row like g0");
    const auto back = at(ScreenMove{Offset{10}, "g<End>"});
    expect(moved_to(back) == std::optional{Offset{9}} &&
               back.next.wanted_column == std::optional{wanted_at(10)},
           "grid g<End> walks back over the row's trailing blanks and wants that column");
    expect(moved_to(at(ScreenMove{Offset{21 + 10}, "g<End>"})) == std::optional{Offset{21 + 7}},
           "grid g<End> on a blank screen row walks back into the previous row");
    const auto counted = at(ScreenMove{Offset{2}, "2g<End>"});
    expect(moved_to(counted) == std::optional{Offset{9}} && !counted.failure.has_value() &&
               counted.next.wanted_column == std::optional{wanted_at(10)},
           "grid 2g<End> walks one screen row down, then back over the blanks");
    const auto giant = TextBuffer::from_utf8(std::string(20'000, 'x'));
    expect(giant.has_value(), "the giant grid line parses");
    expect(moved_to(cut_screen_move(giant.value(), ScreenMove{Offset{16'390}, "g<Home>"},
                                    grid_width, wanted_at(1))) == std::optional{Offset{16'384}} &&
               moved_to(cut_screen_move(giant.value(), ScreenMove{Offset{16'390}, "g<End>"},
                                        grid_width, wanted_at(1))) == std::optional{Offset{16'391}},
           "grid g<Home> g<End> on a giant line land on the caret screen row edges");
}

// 横に送る文書（巨大な行の窓の text 形・columns > 0）の g0 gm g$ は見えている升の左端・中・右端
// （ADR 0147 の決定 2）。文字組みの問いを立てない。wrap の文書の巨大な行の窓（文字組みが有効で
// row_columns を持つ）でも columns > 0 が先に見られ、画面行の範囲を問わない
// （#663 のレビュー I-1）。
void verify_vim_scrolled_display_line_edges()
{
    const auto giant = TextBuffer::from_utf8(std::string(20'000, 'x'));
    expect(giant.has_value(), "the giant window line parses");
    const Selection caret = collapsed_at(Offset{16'390});
    const VimEditorView view{giant.value(), caret, VimViewport{LineNumber{1}, 5, 0, 40, 16'380}};
    auto wrapped = view;
    wrapped.layout = VimLayoutView{true, {}, nenenib::core::VimScrollUnit::row, {}, grid_width};
    for (const auto &shown : std::array<const VimEditorView *, 2>{&view, &wrapped})
    {
        const VimState state = vim_state_after("g", *shown);
        for (const auto &[key, landing] : std::array<std::pair<std::string_view, std::size_t>, 3>{
                 {{"0", 16'380}, {"m", 16'400}, {"$", 16'419}}})
        {
            const auto step = vim_step(state, *shown, vim_keys_of(key).front());
            expect(
                !step.row_request.has_value() && !step.layout_request.has_value() &&
                    moved_to(step) == std::optional{Offset{landing}},
                "a scrolled window g0 gm g$ land in the visible cells without a layout question");
        }
    }
}

void verify_vim_viewport_request()
{
    const auto text = TextBuffer::from_utf8(vim_lines(30));
    expect(text.has_value(), "the viewport request sample parses");
    const auto &buffer = text.value();
    const Selection selection = collapsed_at(buffer.line_start(LineNumber{10}));
    const VimEditorView shown{buffer, selection, VimViewport{LineNumber{6}, 10, 0}};
    const VimEditorView hidden{buffer, selection, std::nullopt};
    verify_vim_viewport_reading_keys(shown, hidden);
    verify_vim_viewport_blind_keys(shown, hidden);
    verify_vim_wrapped_viewport_request();
    verify_vim_row_unit_pages();
    verify_vim_grid_alignment_rows();
    verify_vim_grid_alignment_lines();
    verify_vim_grid_window_edge_alignment();
    verify_vim_display_down_cut();
    verify_vim_display_cut_first_line_only();
    verify_vim_grid_display_line_edges();
    verify_vim_grid_display_line_failure();
    verify_vim_grid_display_line_home_end();
    verify_vim_scrolled_display_line_edges();
    verify_vim_counted_alignment_round_trip();
    verify_indexed_virtual_columns();
    verify_indexed_columns_across_chunks();
}

// 矩形の回数付き `I` の中の消す鍵（#1093 と #1042 の重なり）を CRLF の文書で流し直す（#1107）。
// LF の値は fixture `insert-count-control-block-` と `insert-count-join-block-` が Vim 9.1 で
// 守るので、ここは controller が矩形の編集を文書の改行で写す道と、前の行とつないでから改行で
// 1 行目へ戻った流し直しのキャレットを CRLF で見る。
void verify_vim_block_count_replay_crlf()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("abc def\r\nabc def\r\nabc def")});
    static_cast<void>(controller.apply_frame(VisibleLines{vim_visible_lines}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, "w<C-v>jj2Ixy<C-w>z<Esc>");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "abc zdef\r\nabc zdef\r\nabc zdef",
           "the replayed Ctrl-w in a counted block insert copies to every CRLF line");
    expect(controller.frame().caret.position == TextPosition{LineNumber{1}, Column{5}},
           "the caret rests on the top left of the block");
    vim_replay(controller, "u");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "abc def\r\nabc def\r\nabc def",
           "one undo takes back the block insert and its copies");
    vim_replay(controller, "ggdGiabc<CR>def<CR>ghi<Esc>gg");
    vim_replay(controller, "j0<C-v>j2Iz<C-u><C-u><CR>y<Esc>");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "abc\r\nydef\r\nyghi",
           "a replay that joins the line above and breaks back copies on CRLF lines");
    expect(controller.frame().caret.position == TextPosition{LineNumber{2}, Column{1}},
           "the caret rests on the top left of the block after the join and break");
}

// 矩形の回数付き `I` `C` の打った本文だけの繰り返し（VimInsertAt）の Esc のキャレットと `'^`（#1173
// の R3-3）。engine は本文を LF で数えるので、同じ鍵を LF と CRLF の文書で打ち、行と桁が同じかを
// 見る。改行を含む `I` の繰り返しは 1 行目を離れて写さない（op_insert）。VISUAL の `C` は回数を流し
// 直さず、改行を打っても 1 行目が伸びたぶんを写す（op_change）。
// この契約は「改行を含む VimInsertAt が矩形の写しの枝へ届かない」経路の不変条件を見張る。矩形の
// `c` `C` が回数を流し直すようになるか入口の問いが動いて赤になったら、block_copied の VimInsertAt
// の枝も document_caret_after に通す（#1173 の R5-1）。
[[nodiscard]] std::pair<TextPosition, TextPosition> block_repeat_rest(std::string_view newline,
                                                                      std::string_view keys)
{
    Editing editing;
    EditorController &controller = editing.controller();
    std::string text = "abc def";
    text += newline;
    text += "abc def";
    text += newline;
    text += "abc def";
    editing.files().hold(Bytes{std::move(text)});
    static_cast<void>(controller.apply_frame(VisibleLines{vim_visible_lines}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, keys);
    const TextPosition rest = controller.frame().caret.position;
    vim_replay(controller, "gg0`^");
    return {rest, controller.frame().caret.position};
}

void verify_vim_block_count_insert_at_line_endings()
{
    for (const std::string_view keys :
         {"w<C-v>jj2Ixy<Esc>", "w<C-v>j2Ixy<CR>z<Esc>", "w<C-v>j2Cxy<CR>z<Esc>"})
    {
        expect(block_repeat_rest("\r\n", keys) == block_repeat_rest("\n", keys),
               "a counted block insert rests and marks '^ at the same place on LF and CRLF");
    }
}

// 回数付き INSERT の流し直し（#1093）が CRLF の文書でも行をつなぎ、undo 1 回で戻ること。engine は
// LF で数えた置き換えを返し、controller が文書の改行へ直す。
void verify_vim_count_insert_replay_crlf()
{
    Editing editing;
    EditorController &controller = editing.controller();
    editing.files().hold(Bytes{std::string("foo bar\r\nbaz\r\nqux")});
    static_cast<void>(controller.apply_frame(VisibleLines{vim_visible_lines}));
    static_cast<void>(controller.apply_frame(OpenDocument{sample_path()}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    vim_replay(controller, "j$2i<C-u><Esc>");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "foo barz\r\nqux",
           "the replayed Ctrl-u joins the CRLF line above");
    expect(controller.frame().caret.position == TextPosition{LineNumber{1}, Column{7}},
           "Esc rests one character left of the join");
    vim_replay(controller, "u");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "foo bar\r\nbaz\r\nqux",
           "one undo takes back the first round and the replay");
    vim_replay(controller, "G3A<C-u><Esc>");
    static_cast<void>(controller.apply_frame(SaveDocument{sample_path(), TextEncoding::utf8}));
    expect(editing.files().written() == "foo bar\r\n",
           "each round of Ctrl-u erases the line or joins it to the one above");
    expect(controller.frame().caret.position == TextPosition{LineNumber{2}, Column{1}},
           "the caret rests on the emptied line");
}

// 特別な鍵の文字（VimKeyTable.hpp・#2013）: 窓の命令は Ctrl-v と Ctrl-w だけが 0x16 と 0x17、
// 数の増減は Ctrl-a と Ctrl-x だけが 0x01 と 0x18 で、ほかの特別な鍵は文字を持たない。
// 特別な鍵の数。鍵を足すと下の switch がコンパイルで落ちる（-Wswitch-enum・CPP-002）ので、数と
// 最後の鍵を直してから表を見直す（#2016 のレビュー 推奨 2）。
constexpr std::size_t special_key_count = 27;

[[nodiscard]] consteval bool named_special_key(VimSpecialKey key) noexcept
{
    switch (key)
    {
    case VimSpecialKey::escape:
    case VimSpecialKey::enter:
    case VimSpecialKey::backspace:
    case VimSpecialKey::arrow_left:
    case VimSpecialKey::arrow_right:
    case VimSpecialKey::arrow_up:
    case VimSpecialKey::arrow_down:
    case VimSpecialKey::control_r:
    case VimSpecialKey::home:
    case VimSpecialKey::end:
    case VimSpecialKey::page_up:
    case VimSpecialKey::page_down:
    case VimSpecialKey::control_d:
    case VimSpecialKey::control_u:
    case VimSpecialKey::control_f:
    case VimSpecialKey::control_b:
    case VimSpecialKey::control_v:
    case VimSpecialKey::control_w:
    case VimSpecialKey::control_a:
    case VimSpecialKey::control_x:
    case VimSpecialKey::control_o:
    case VimSpecialKey::control_e:
    case VimSpecialKey::control_y:
    case VimSpecialKey::delete_key:
    case VimSpecialKey::control_n:
    case VimSpecialKey::control_p:
    case VimSpecialKey::control_t:
        return true;
    }
    std::unreachable();
}

static_assert(named_special_key(VimSpecialKey::control_t) &&
                  std::to_underlying(VimSpecialKey::control_t) + 1U == special_key_count,
              "the special keys are counted to their last value");

void verify_vim_special_key_characters()
{
    for (std::size_t value = 0; value < special_key_count; ++value)
    {
        const auto key = static_cast<VimSpecialKey>(value);
        const auto window = core::vim_window_control_character(key);
        const auto number = core::vim_number_control_character(key);
        // `Ctrl-w` の後ろの Ctrl-o Ctrl-n Ctrl-x は素の鍵と同じ行の別名（#2191）。
        const bool window_key = key == VimSpecialKey::control_v ||
                                key == VimSpecialKey::control_w ||
                                key == VimSpecialKey::control_o ||
                                key == VimSpecialKey::control_n || key == VimSpecialKey::control_x;
        const bool number_key = key == VimSpecialKey::control_a || key == VimSpecialKey::control_x;
        expect(window.has_value() == window_key && number.has_value() == number_key,
               "only Ctrl-v Ctrl-w Ctrl-o Ctrl-n Ctrl-x name a window character and only "
               "Ctrl-a Ctrl-x a number one");
        expect(core::vim_window_command_for(key).has_value() == window_key,
               "a special key reaches a window command only through its character");
    }
    expect(core::vim_window_control_character(VimSpecialKey::control_v) == U'\x16' &&
               core::vim_window_control_character(VimSpecialKey::control_w) == U'\x17' &&
               core::vim_number_control_character(VimSpecialKey::control_a) == U'\x01' &&
               core::vim_number_control_character(VimSpecialKey::control_x) == U'\x18',
           "the control characters are the ASCII codes");
}

// `f` の後の Ctrl の鍵はその制御文字を探し（Vim の nv_csearch は打った文字をそのまま探す）、
// 文字を持たない鍵と確定した検索は待ちを解くだけ。
void verify_vim_character_search_control_targets()
{
    const auto buffer = TextBuffer::from_utf8("a\x05\x19\x14\x10\x01\x18z").value();
    const Selection caret = collapsed_at(Offset{0});
    const VimEditorView view{buffer, caret, VimViewport{LineNumber{1}, 3, 0}};
    const auto waiting = vim_step(empty_vim_state(), view, VimKey{VimCharacter{U'f'}});
    constexpr std::array<std::pair<VimSpecialKey, std::size_t>, 6> targets{{
        {VimSpecialKey::control_e, 1},
        {VimSpecialKey::control_y, 2},
        {VimSpecialKey::control_t, 3},
        {VimSpecialKey::control_p, 4},
        {VimSpecialKey::control_a, 5},
        {VimSpecialKey::control_x, 6},
    }};
    for (const auto &[key, at] : targets)
    {
        const auto found = vim_step(waiting.next, view, VimKey{key});
        const auto *const moved = std::get_if<VimMoveTo>(&found.effect);
        expect(moved != nullptr && moved->caret == Offset{at} &&
                   !found.next.input_wait.has_value(),
               "f with a control key finds that control character");
    }
    const auto deleted = vim_step(waiting.next, view, VimKey{VimSpecialKey::delete_key});
    const auto searched = vim_step(
        waiting.next, view,
        VimKey{core::VimSearchPattern{"z", core::VimSearchDirection::forward, std::nullopt}});
    expect(std::holds_alternative<VimNoEffect>(deleted.effect) &&
               !deleted.next.input_wait.has_value() &&
               std::holds_alternative<VimNoEffect>(searched.effect) &&
               !searched.next.input_wait.has_value(),
           "f with Del or a committed search ends the wait without moving");
}

// `g` `z` `Ctrl-w` の後の 1 鍵の待ちに確定した検索が届いても、表に無い鍵として待ちを解くだけで
// 本文もキャレットも動かさない。
void verify_vim_prefix_search_pattern()
{
    const auto buffer = TextBuffer::from_utf8("ab\ncd").value();
    const Selection caret = collapsed_at(Offset{0});
    const VimEditorView view{buffer, caret, VimViewport{LineNumber{1}, 3, 0}};
    const VimKey pattern{
        core::VimSearchPattern{"c", core::VimSearchDirection::forward, std::nullopt}};
    for (const std::string_view prefix : {"g", "z", "<C-w>"})
    {
        const auto waiting = vim_step(empty_vim_state(), view, vim_keys_of(prefix).front());
        const auto step = vim_step(waiting.next, view, pattern);
        expect(waiting.next.input_wait.has_value() &&
                   std::holds_alternative<VimNoEffect>(step.effect) &&
                   !step.next.input_wait.has_value(),
               "a committed search after g z or Ctrl-w ends the wait without moving");
    }
}

// 位置合わせは位置合わせの動作だけ。`g~~` `guu` `gUU` は 2 打目が `~` `u` `U` のときだけ重ねで、
// `gUu` `gu~` は重ねではない（Vim の nv_operator の同じ鍵の 2 度打ち）。
void verify_vim_operator_tables()
{
    using core::VimAction;
    using core::VimOperator;
    // `zz` は中央に置いてキャレットは動かさない、`z.` は中央に置いて最初の非空白へ（ADR 0146）。
    const auto centre = core::vim_screen_alignment_for(VimAction::align_center);
    const auto dotted = core::vim_screen_alignment_for(VimAction::align_center_first_non_blank);
    expect(
        centre.has_value() && centre.value().place == core::VimScreenPlace::center &&
            !centre.value().first_non_blank && centre.value().line == core::VimAlignedLine::caret &&
            dotted.has_value() && dotted.value().place == core::VimScreenPlace::center &&
            dotted.value().first_non_blank && dotted.value().line == core::VimAlignedLine::caret &&
            !core::vim_screen_alignment_for(VimAction::move_left).has_value(),
        "zz and z. centre the caret line and only an alignment action has an alignment");
    expect(core::vim_operator_doubles(VimOperator::toggle_case, VimAction::toggle_case_character) &&
               core::vim_operator_doubles(VimOperator::lower_case, VimAction::undo) &&
               core::vim_operator_doubles(VimOperator::upper_case, VimAction::undo_line),
           "g~~ guu gUU double their operator");
    expect(!core::vim_operator_doubles(VimOperator::upper_case, VimAction::undo) &&
               !core::vim_operator_doubles(VimOperator::lower_case,
                                           VimAction::toggle_case_character) &&
               !core::vim_operator_doubles(VimOperator::toggle_case, VimAction::undo_line),
           "gUu gu~ g~U are not doubled");
}
} // namespace

// scope 専用の契約は verify_vim_scope_contracts の表が回す（Issue #97）。ここは scope を持たない
// Vim の共通部分だけを見る。
void verify_vim_engine()
{
    verify_vim_word_motions();
    verify_vim_forward_word_failures();
    verify_vim_caret_rules();
    verify_vim_redo_caret();
    verify_vim_step_edges();
    verify_vim_viewport_half_edges();
    verify_vim_viewport_page_edges();
    verify_vim_viewport_mode_edges();
    verify_vim_viewport_state_lifetime();
    verify_vim_viewport_request();
    verify_vim_visual_scroll_recovers_viewport();
    verify_vim_follow_at_document_end();
    verify_vim_insert_page_move_breaks_undo();
    verify_vim_visual_step_edges();
    verify_vim_key_notation();
    verify_vim_mode_labels();
    verify_vim_caret_shapes();
    verify_vim_visual_selection_and_clipboard();
    verify_vim_mode_entry();
    verify_vim_caret_placement();
    verify_vim_undo_boundaries();
    verify_vim_insert_undo_unit();
    verify_vim_change_undo_unit();
    verify_vim_insert_motion_breaks_the_unit();
    verify_vim_put_line_endings();
    verify_vim_count_insert_replay_crlf();
    verify_vim_block_count_replay_crlf();
    verify_vim_block_count_insert_at_line_endings();
    verify_vim_crlf();
    verify_vim_other_keys();
    verify_vim_normal_stops_at_failure();
    verify_vim_tab_steps();
    verify_vim_special_key_characters();
    verify_vim_character_search_control_targets();
    verify_vim_prefix_search_pattern();
    verify_vim_operator_tables();
    verify_vim_fixtures();
}
} // namespace nenenib::tests
