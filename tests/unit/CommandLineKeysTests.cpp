// scope `--command-line-edit` の続き（#2192・Vim の `:` `/` `?` の行の編集の鍵）。fixture
// （cmdline-keys-）が engine の鍵の道を oracle と突き合わせ、ここは fixture で測れない所を守る。
// 1. core: c_<S-Left> c_<C-Left> / c_<S-Right> c_<C-Right> は空白で切る語の左右（Vim 9.1 の
//    ex_getln.c の写し・Nib の鍵の表に名前が無いので fixture にできない）。c_CTRL-B / c_CTRL-E は
//    行頭・行末。c_CTRL-P / c_CTRL-N は接頭辞で絞らない履歴の前・次。
// 2. 窓の意図: Ctrl+R の後の文字はレジスタの名前で、Esc・Enter・Ctrl+V は待ちだけを終える。Ctrl+R
//    Ctrl+W は語、Ctrl+R Ctrl+R は待ちを続ける。`"+` は替え玉のクリップボードから読む（実機の
//    クリップボードに触れない）。複数行のレジスタは改行を断る今の差し込みのまま（Vim は ^M
//    を入れる）。
// 3. 通常モードの「検索: 」と Ctrl+P の面は新しい編集で変わらない（D82）。
// 4. 録画（Vim 9.1 の feedkeys(…, 'xt') の実測: `qa:s/\<C-r>b/X/\<CR>q` は `:s/^Rb/X/^M`）と、
//    `@a` の再生が同じ待ちを通ること。
#include "BeginFind.hpp"
#include "CancelCommand.hpp"
#include "CommandEdit.hpp"
#include "CommandText.hpp"
#include "EditCommand.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "InputHistory.hpp"
#include "InputText.hpp"
#include "Offset.hpp"
#include "OpenCommandPalette.hpp"
#include "PasteCommand.hpp"
#include "Scopes.hpp"
#include "ScriptedClipboard.hpp"
#include "SelectEditMode.hpp"
#include "SubmitCommand.hpp"
#include "TestSupport.hpp"
#include "VimNamedRegisters.hpp"
#include "VimRegister.hpp"
#include "VimState.hpp"
#include "VimTestSupport.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using app::EditorController;
using core::CommandEdit;

[[nodiscard]] core::InputText input_at(std::string text, std::size_t caret)
{
    return core::InputText{std::move(text), core::Offset{caret}};
}

[[nodiscard]] std::string shown_text(const app::EditorFrame &frame)
{
    return frame.command_line.has_value() ? frame.command_line.value().text
                                          : std::string{"<closed>"};
}

[[nodiscard]] std::size_t shown_caret(const app::EditorFrame &frame)
{
    return frame.command_line.has_value() ? frame.command_line.value().caret.value : 0;
}

[[nodiscard]] app::EditorFrame edited(EditorController &controller, CommandEdit edit)
{
    return controller.apply_frame(app::EditCommand{edit});
}

[[nodiscard]] app::EditorFrame typed(EditorController &controller, std::string text)
{
    return controller.apply_frame(app::CommandText{std::move(text)});
}

// 1 行: 文字列・キャレット・編集・後のキャレット・説明。
using CaretCase =
    std::tuple<std::string_view, std::size_t, CommandEdit, std::size_t, std::string_view>;
constexpr std::array<CaretCase, 11> caret_cases{{
    {"ab cd", 0, CommandEdit::word_right, 2, "S-Right stops on the next space"},
    {"ab cd", 2, CommandEdit::word_right, 5, "S-Right from a space walks to the line end"},
    {"ab cd", 5, CommandEdit::word_right, 5, "S-Right at the line end does not move"},
    {"ab cd", 5, CommandEdit::word_left, 3, "S-Left stops after the space"},
    {"ab cd", 3, CommandEdit::word_left, 0, "S-Left from a word start reaches the line start"},
    {"ab cd", 0, CommandEdit::word_left, 0, "S-Left at the line start does not move"},
    {"ab  cd", 4, CommandEdit::word_left, 3,
     "S-Left from after two spaces stops after the first one (Vim checks the byte before)"},
    {"\xE3\x81\x82\xE3\x81\x84 \xE3\x81\x86", 10, CommandEdit::word_left, 7,
     "S-Left walks whole code points"},
    {"\xE3\x81\x82\xE3\x81\x84 \xE3\x81\x86", 0, CommandEdit::word_right, 6,
     "S-Right walks whole code points"},
    {"ab cd", 3, CommandEdit::line_start, 0, "Ctrl-B goes to the line start"},
    {"ab cd", 1, CommandEdit::line_end, 5, "Ctrl-E goes to the line end"},
}};

void verify_core_carets()
{
    for (const auto &[text, caret, edit, after, what] : caret_cases)
    {
        const auto next = core::edited_input(input_at(std::string{text}, caret), edit);
        expect(next.text == text && next.caret.value == after, std::string{what}.c_str());
    }
    const auto waiting = core::edited_input(input_at("abc", 1), CommandEdit::register_paste);
    expect(waiting.text == "abc" && waiting.caret.value == 1,
           "Ctrl-R changes neither the text nor the caret of the line");
}

// c_CTRL-P / c_CTRL-N は接頭辞で絞らず、末尾の次は歩きを始めたときの入力（Vim の
// cmdline_browse_history・fixture の cmdline-keys-ctrl-p- の実測）。
void verify_core_history()
{
    const auto history =
        core::InputHistory::empty().remembered("set a").remembered("colorscheme x");
    const core::InputText typed_text{"set", core::Offset{3}};
    auto walk = history.stepped(typed_text, std::nullopt, CommandEdit::history_older);
    expect(walk.has_value() && history.shown(walk.value()).text == "colorscheme x",
           "Ctrl-P recalls the newest entry without the typed prefix");
    walk = history.stepped(typed_text, walk, CommandEdit::history_older);
    expect(walk.has_value() && history.shown(walk.value()).text == "set a",
           "Ctrl-P goes on to the older entry");
    expect(!history.stepped(typed_text, walk, CommandEdit::history_older).has_value(),
           "Ctrl-P at the oldest entry does not move");
    walk = history.stepped(typed_text, walk, CommandEdit::history_newer);
    walk = history.stepped(typed_text, walk, CommandEdit::history_newer);
    expect(walk.has_value() && history.shown(walk.value()).text == "set" &&
               history.shown(walk.value()).caret.value == 3,
           "Ctrl-N past the newest returns to the typed input");
    expect(!history.stepped(typed_text, std::nullopt, CommandEdit::history_newer).has_value(),
           "Ctrl-N before walking does not move");
}

// 窓の意図で打つ `Ctrl+R {name}` と、待ちの間のほかの鍵（Vim は名前にならない鍵を捨て、行を閉じ
// ない・fixture の cmdline-keys-ctrl-r- の実測）。
void verify_window_register()
{
    Editing editing;
    open_vim_document(editing, "foo bar foo");
    auto &controller = editing.controller();
    vim_replay(controller, "\"ayiw:s/");
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    auto frame = typed(controller, "a/X/g");
    expect(shown_text(frame) == "s/foo/X/g" && shown_caret(frame) == 9,
           "Ctrl+R a inserts the register and the rest of the typed text follows it");
    static_cast<void>(controller.apply_frame(app::SubmitCommand{}));
    expect(whole_vim_body(controller) == "X bar X", "the line with the register ran");

    vim_replay(controller, ":ab");
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    static_cast<void>(controller.apply_frame(app::SubmitCommand{}));
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    static_cast<void>(controller.apply_frame(app::PasteCommand{}));
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    static_cast<void>(edited(controller, CommandEdit::backspace));
    frame = typed(controller, "c");
    expect(shown_text(frame) == "abc",
           "Esc, Enter, Ctrl+V and Backspace after Ctrl+R are taken and keep the line open");
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    frame = typed(controller, "a");
    expect(shown_text(frame) == "abcfoo", "Ctrl+R Ctrl+R a inserts the register as well");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
}

// Ctrl+R Ctrl+W（`*` と同じ語）・空の行の E348（行は開いたまま）・複数行のレジスタ。
void verify_window_word()
{
    Editing editing;
    open_vim_document(editing, "foo bar\n\nzz");
    auto &controller = editing.controller();
    vim_replay(controller, "w:s/");
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    auto frame = edited(controller, CommandEdit::erase_word);
    expect(shown_text(frame) == "s/bar", "Ctrl+R Ctrl+W inserts the word under the cursor");
    frame = edited(controller, CommandEdit::cursor_big_word);
    expect(shown_text(frame) == "s/bar", "Ctrl+A outside the register wait leaves the line");
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    frame = edited(controller, CommandEdit::cursor_big_word);
    expect(shown_text(frame) == "s/barbar", "Ctrl+R Ctrl+A inserts the WORD under the cursor");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));

    vim_replay(controller, "j:x");
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    frame = edited(controller, CommandEdit::erase_word);
    expect(shown_text(frame) == "x" && frame.command_message.has_value(),
           "Ctrl+R Ctrl+W on an empty line reports E348 and keeps the line");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));

    vim_replay(controller, "gg\"ayy:x");
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    frame = typed(controller, "a");
    expect(shown_text(frame) == "x" && frame.command_message.has_value(),
           "a linewise register is refused by the line (Vim would insert ^M)");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
}

// `"+` は替え玉のクリップボードから読む（ADR 0051・実機に触れない）。
void verify_window_clipboard()
{
    Editing editing;
    open_vim_document(editing, "abc");
    auto &controller = editing.controller();
    editing.clipboard().hold(Content{std::string{"clip"}});
    vim_replay(controller, "/");
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    const auto frame = typed(controller, "+");
    expect(shown_text(frame) == "clip" && editing.clipboard().reads() == 1U,
           "Ctrl+R + reads the clipboard once and inserts its text");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
}

// 窓の Ctrl+B / Ctrl+E・語の左右・Ctrl+N（Vim の `:` の行）。
void verify_window_moves()
{
    Editing editing;
    open_vim_document(editing, "a1 a\na2 a");
    auto &controller = editing.controller();
    expect(!controller.vim_command_line_active(), "no line is open");
    vim_replay(controller, ":s/a/X");
    expect(controller.vim_command_line_active(), "the : line is a Vim line");
    static_cast<void>(edited(controller, CommandEdit::line_start));
    static_cast<void>(typed(controller, "%"));
    static_cast<void>(edited(controller, CommandEdit::line_end));
    auto frame = typed(controller, "/g");
    expect(shown_text(frame) == "%s/a/X/g", "Ctrl+B and Ctrl+E move to the line ends");
    static_cast<void>(edited(controller, CommandEdit::word_left));
    frame = edited(controller, CommandEdit::word_left);
    expect(shown_caret(frame) == 0, "S-Left without a space reaches the line start");
    frame = edited(controller, CommandEdit::word_right);
    expect(shown_caret(frame) == 8, "S-Right without a space reaches the line end");
    frame = edited(controller, CommandEdit::history_newer);
    expect(shown_text(frame) == "%s/a/X/g", "Ctrl+N before walking leaves the line");
    static_cast<void>(controller.apply_frame(app::SubmitCommand{}));
    expect(whole_vim_body(controller) == "X1 X\nX2 X", "the edited line ran");
}

// 通常モードの「検索: 」と Ctrl+P の面は新しい編集で変わらない（Windows の標準のまま・D82）。
constexpr std::array<CommandEdit, 8> vim_only_edits{
    CommandEdit::line_start,     CommandEdit::line_end,       CommandEdit::word_left,
    CommandEdit::word_right,     CommandEdit::history_older,  CommandEdit::history_newer,
    CommandEdit::register_paste, CommandEdit::cursor_big_word};

void verify_ordinary_lines_unchanged()
{
    Editing editing;
    open_vim_document(editing, "abc");
    auto &controller = editing.controller();
    static_cast<void>(controller.apply_frame(app::SelectEditMode{core::EditMode::ordinary}));
    static_cast<void>(controller.apply_frame(app::BeginFind{}));
    static_cast<void>(typed(controller, "foo bar"));
    expect(!controller.vim_command_line_active(), "the find line is not a Vim line");
    for (const CommandEdit edit : vim_only_edits)
    {
        static_cast<void>(edited(controller, edit));
    }
    auto frame = typed(controller, "x");
    expect(shown_text(frame) == "foo barx" && shown_caret(frame) == 8,
           "the find line ignores the Vim line keys (no move, no register wait)");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));

    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(typed(controller, "ab cd"));
    expect(!controller.vim_command_line_active(), "the palette is not a Vim line");
    for (const CommandEdit edit : vim_only_edits)
    {
        static_cast<void>(edited(controller, edit));
    }
    frame = typed(controller, "e");
    expect(shown_text(frame) == "ab cde", "the palette ignores the Vim line keys");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
}

[[nodiscard]] std::string register_text(const EditorController &controller, char32_t name)
{
    const auto &held =
        controller.vim_state().registers.registers.at(core::vim_register_index(name).value_or(0));
    return held.value().text;
}

// Tab の巡回の途中の Ctrl-P / Ctrl-N は前・次の候補、候補が 1 つか巡回の外なら履歴（Vim 9.1 の
// feedkeys の実測・wildmenu の有無に依らない・D:/NeNeNib/scripts/20261207/2192-at-colon/
// results2.txt の tab-ctrl-*）。
void verify_completion_cycle()
{
    Editing editing;
    open_vim_document(editing, "abc");
    auto &controller = editing.controller();
    vim_replay(controller, ":set ws<CR>:tab");
    const auto first = shown_text(edited(controller, CommandEdit::complete_next));
    const auto second = shown_text(edited(controller, CommandEdit::complete_next));
    expect(first != second, "two Tabs on :tab walk two different candidates");
    auto frame = edited(controller, CommandEdit::history_older);
    expect(shown_text(frame) == first, "Ctrl-P while cycling goes to the previous candidate");
    frame = edited(controller, CommandEdit::history_newer);
    expect(shown_text(frame) == second, "Ctrl-N while cycling goes to the next candidate");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));

    vim_replay(controller, ":colorsch");
    frame = edited(controller, CommandEdit::complete_next);
    expect(shown_text(frame) == "colorscheme", "one candidate is filled in without cycling");
    frame = edited(controller, CommandEdit::history_older);
    expect(shown_text(frame) == "set ws", "Ctrl-P after a single candidate recalls the history");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
}

// `Ctrl-R Ctrl-O {reg}` は `Ctrl-R Ctrl-R` と同じくもう 1 鍵待つ。`Ctrl-R Ctrl-P` は 'path' で探す
// ファイル名で、Nib は探さないので「見つからない」と同じく断る（打った鍵では待ちだけが終わる・
// Vim 9.1 の feedkeys の実測。再生の形は fixture cmdline-keys-ctrl-r-ctrl-o-named と
// cmdline-keys-ctrl-r-ctrl-p-not-a-name）。
void verify_register_literally()
{
    Editing editing;
    open_vim_document(editing, "foo bar foo");
    auto &controller = editing.controller();
    vim_replay(controller, "\"ayiw:s/<C-r><C-o>a/X/g<CR>");
    expect(whole_vim_body(controller) == "X bar X", "Ctrl-R Ctrl-O a inserts the register");
    vim_replay(controller, "u:s/");
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    static_cast<void>(edited(controller, CommandEdit::history_older));
    auto frame = typed(controller, "a/X/g");
    expect(shown_text(frame) == "s/a/X/g",
           "typed Ctrl+R Ctrl+P ends the wait without a file name and a is typed as text");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
}

// 録画は打った鍵（`^R` と名前）で、`@a` の再生は同じ待ちを engine の鍵の道で通る。
void verify_recording()
{
    Editing editing;
    open_vim_document(editing, "foo bar\nfoo bar");
    auto &controller = editing.controller();
    vim_replay(controller, "\"byiwqa:s/");
    static_cast<void>(edited(controller, CommandEdit::register_paste));
    static_cast<void>(typed(controller, "b/X/"));
    static_cast<void>(controller.apply_frame(app::SubmitCommand{}));
    vim_replay(controller, "q");
    expect(register_text(controller, U'a') == ":s/\x12"
                                              "b/X/\r",
           "Ctrl+R b on the recorded : line is recorded as ^Rb");
    vim_replay(controller, "j@a");
    expect(whole_vim_body(controller) == "X bar\nX bar", "@a replays ^Rb through the same wait");
}
} // namespace

void verify_command_line_keys()
{
    verify_core_carets();
    verify_core_history();
    verify_window_register();
    verify_window_word();
    verify_window_clipboard();
    verify_window_moves();
    verify_ordinary_lines_unchanged();
    verify_recording();
    verify_completion_cycle();
    verify_register_literally();
}
} // namespace nenenib::tests
