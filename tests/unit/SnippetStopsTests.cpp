// 契約 --completion-face のスニペットの穴埋め（#2258・ADR 0200 の 2026-12-11
// の追補）。言語サーバーの
// 補完のスニペットを確定すると、通常モードは最初の場所の既定の字を選び、Vim の INSERT は場所の頭に
// 置いて既定の字を選択の面の色で描く。Tab / Shift+Tab で場所を回り、最後の場所・Esc・場所の外の
// キャレット・undo で終わる。スイッチ snippets がオフ・Vim の録画中は今までどおりの平文（1 バイトも
// 変えない）。替え玉 ScriptedLanguageServer だけを使い、本物のサーバーも窓も使わない。
#include "CancelSelection.hpp"
#include "CaretMotion.hpp"
#include "ChooseCompletion.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentShift.hpp"
#include "InsertText.hpp"
#include "MoveCaret.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenDocument.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "SelectionPresence.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "ShiftIndent.hpp"
#include "TestSupport.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimNamedRegisters.hpp"
#include "VimRegister.hpp"
#include "VimState.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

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
namespace core = nenenib::core;

constexpr std::string_view source_path = "C:\\work\\main.cpp";
constexpr std::string_view clangd_command = R"("C:\LLVM\bin\clangd.exe" --log=error)";
constexpr std::string_view capable_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["."]}}}})";
constexpr std::string_view completion_method = "textDocument/completion";
constexpr std::string_view call_item =
    R"([{"label":"call","insertTextFormat":2,"insertText":"call(${1:int a}, ${2:int b})$0"}])";
constexpr std::size_t shown_lines = 6;

[[nodiscard]] SettingsReading lsp_settings(bool snippets)
{
    auto settings = core::default_editor_settings();
    settings.lsp = true;
    settings.lsp_commands = {{"cpp", std::string{clangd_command}}};
    settings = core::feature_set(std::move(settings), core::EditorFeature::snippets, snippets);
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

void capable(Editing &editing, std::string_view text, bool vim)
{
    editing.files().hold_at(std::string(source_path), Bytes{std::string(text)});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    editing.language_server().serve(app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    editing.language_server().serve(app::ServerMessage{std::string{capable_answer}});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    static_cast<void>(editing.controller().apply(app::VisibleLines{shown_lines}));
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
    if (vim)
    {
        applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    }
}

void answer(Editing &editing, std::string_view result)
{
    auto &server = editing.language_server();
    server.answer(server.requests(completion_method).back(), result);
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
}

void typed(Editing &editing, std::string_view text)
{
    for (const char byte : text)
    {
        static_cast<void>(editing.controller().apply_frame(app::InsertText{std::string(1, byte)}));
    }
}

void pressed(Editing &editing, std::string_view keys)
{
    for (const core::VimKey &key : vim_keys_of(keys))
    {
        static_cast<void>(editing.controller().apply_frame(app::VimKeyPress{key}));
    }
}

void tab(Editing &editing, bool back)
{
    static_cast<void>(editing.controller().apply_frame(
        app::ShiftIndent{back ? core::IndentShift::shallower : core::IndentShift::deeper}));
}

// 通常モードの本文（行は | で区切る）。
[[nodiscard]] std::string text_of(Editing &editing)
{
    return applied(editing.controller(), app::WorkCompleted{});
}

[[nodiscard]] std::string body(Editing &editing)
{
    return vim_body(editing.controller().frame());
}

// frame に選択の面の色で描く字（行をまたがない試験だけ・無ければ空）。
[[nodiscard]] std::string drawn(Editing &editing)
{
    std::string text;
    for (const app::LineView &line : editing.controller().frame().lines)
    {
        if (line.selection.presence == core::SelectionPresence::present)
        {
            const std::size_t begin = line.selection.begin.value - 1U;
            text += line.text.substr(begin, line.selection.end.value - 1U - begin);
        }
    }
    return text;
}

// キャレットの行の中の桁（1 から）。
[[nodiscard]] std::size_t caret_column(Editing &editing)
{
    return editing.controller().frame().caret.position.column.value;
}

[[nodiscard]] bool active(Editing &editing)
{
    return editing.controller().snippet_active();
}

[[nodiscard]] bool inserting(Editing &editing)
{
    return editing.controller().vim_state().mode == core::VimMode::insert;
}

[[nodiscard]] std::string macro_of(Editing &editing, char32_t name)
{
    const core::VimState &vim = editing.controller().vim_state();
    return vim.registers.registers.at(core::vim_register_index(name).value_or(0)).value().text;
}

// 通常モード: 確定で最初の場所を選び、打てば置き換わる。Tab は次・Shift+Tab
// は前、最後の場所に着くと 終わる。確定は undo 1 回で確定の前に戻る。
void verify_ordinary_walk()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing, call_item);
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    expect(text_of(editing) == "int main() {}|x.call(int a, int b)" && drawn(editing) == "int a" &&
               active(editing),
           "the commit puts the snippet text in and chooses the first field");
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
    expect(text_of(editing) == "int main() {}|x." && !active(editing),
           "one undo goes back to before the commit and ends the snippet");
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::redo});
    typed(editing, " y.");
    answer(editing, call_item);
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    typed(editing, "q");
    expect(text_of(editing) == "int main() {}|x.call(int a, int b) y.call(q, int b)" &&
               active(editing),
           "typing replaces the chosen default text and stays in the snippet");
    tab(editing, false);
    expect(drawn(editing) == "int b", "Tab chooses the next field after the typing moved it");
    tab(editing, true);
    expect(drawn(editing) == "q", "Shift+Tab goes back to the previous field");
    tab(editing, true);
    expect(drawn(editing) == "q" && active(editing), "Shift+Tab on the first field stays there");
    tab(editing, false);
    tab(editing, false);
    expect(!active(editing) && drawn(editing).empty() &&
               caret_column(editing) ==
                   std::string("x.call(int a, int b) y.call(q, int b)").size() + 1U,
           "Tab onto the final stop puts the caret there and ends the snippet");
    tab(editing, false);
    expect(text_of(editing) == "int main() {}|x.call(int a, int b) y.call(q, int b)\t",
           "after the snippet Tab indents again");
}

// 通常モードの終わり方: Esc は選択を外さず状態だけ終える。場所の外へ出るキャレットも終える。
void verify_ordinary_endings()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing, call_item);
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    static_cast<void>(editing.controller().apply_frame(app::CancelSelection{}));
    expect(!active(editing) && drawn(editing) == "int a",
           "Esc ends the snippet and keeps the chosen field selected");
    static_cast<void>(editing.controller().apply_frame(app::CancelSelection{}));
    typed(editing, " y.");
    answer(editing, call_item);
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_start, core::SelectionAnchoring::collapse});
    expect(!active(editing), "a caret outside every field ends the snippet");
    tab(editing, false);
    expect(text_of(editing).starts_with("\tint main()"), "Tab then indents as before");
}

// スイッチがオフなら今までどおりの平文（キャレットは終わり・状態なし）で、能力も名乗らない。
void verify_switch_off()
{
    Editing editing(lsp_settings(false));
    capable(editing, "int main() {}\n", false);
    expect(editing.language_server().sent().front().find(R"("snippetSupport":false)") !=
               std::string::npos,
           "with the switch off initialize does not offer snippets");
    typed(editing, "x.");
    answer(editing, call_item);
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    expect(text_of(editing) == "int main() {}|x.call(int a, int b)" && !active(editing) &&
               drawn(editing).empty() &&
               caret_column(editing) == std::string("x.call(int a, int b)").size() + 1U,
           "with the switch off the commit inserts the plain text and puts the caret at its end");
}

// 複数行のスニペットは 2 行目から確定した行の字下げを足す。本文の字と範囲を渡す入口
// insert_snippet（言語サーバーに依らない）も同じ穴埋めを始める。
void verify_indent_and_entry()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n    \n", false);
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
    const std::string before = text_of(editing);
    const std::size_t end = std::string("int main() {}\n    ").size();
    editing.controller().insert_snippet(core::OffsetRange{core::Offset{end}, core::Offset{end}},
                                        "if (${1:c}) {\n\t$0\n}");
    expect(text_of(editing) == "int main() {}|    if (c) {|    \t|    }|" &&
               drawn(editing) == "c" && active(editing),
           "the later lines take the indent of the line and the first field is chosen");
    tab(editing, false);
    expect(!active(editing) && editing.controller().frame().caret.position.line.value == 3U &&
               caret_column(editing) == 6U,
           "Tab goes to the final stop inside the block and ends");
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
    expect(text_of(editing) == before, "the snippet is one undo unit");
}

// Vim の INSERT: INSERT のまま回る。まだ触っていない場所は選択の面の色で描き、最初の字・Backspace
// が 既定の字を消す。Tab で最後の場所に着くと終わる。undo は場所ごと（移動で切れる・限界）。
void verify_vim_walk()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", true);
    pressed(editing, "ox.");
    answer(editing, call_item);
    pressed(editing, "<Tab>");
    expect(body(editing) == "int main() {}\nx.call(int a, int b)\n" && inserting(editing) &&
               active(editing) && drawn(editing) == "int a" && caret_column(editing) == 8U,
           "Tab commits the snippet, stays in INSERT and puts the caret at the untouched field");
    pressed(editing, "q");
    expect(body(editing) == "int main() {}\nx.call(q, int b)\n" && drawn(editing).empty(),
           "the first typed character replaces the untouched default text");
    pressed(editing, "<Tab>");
    expect(drawn(editing) == "int b" && inserting(editing), "Tab goes to the next field");
    pressed(editing, "<BS>");
    expect(body(editing) == "int main() {}\nx.call(q, )\n" && inserting(editing) && active(editing),
           "Backspace on an untouched field removes its default text only");
    pressed(editing, "r");
    tab(editing, true);
    expect(caret_column(editing) == 8U && drawn(editing) == "q" && active(editing),
           "Shift+Tab goes back to the previous field and shows it untouched again");
    pressed(editing, "<Tab><Tab>");
    expect(!active(editing) && inserting(editing) &&
               caret_column(editing) == std::string("x.call(q, r)").size() + 1U,
           "Tab onto the final stop ends the snippet in INSERT");
    pressed(editing, "<Esc>u");
    expect(body(editing) == "int main() {}\nx.call(q, int b)\n",
           "undo goes back one field at a time (the moves seal the units like the arrow keys)");
    pressed(editing, "uu");
    expect(body(editing) == "int main() {}\n", "the commit and the typing before it are one unit");
}

// Vim の Esc は穴埋めを終えて NORMAL へ。録画中は今までどおりの平文で、録った鍵も変わらない。
void verify_vim_escape_and_recording()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", true);
    pressed(editing, "ox.");
    answer(editing, call_item);
    pressed(editing, "<Tab><Esc>");
    expect(!active(editing) && !inserting(editing) &&
               body(editing) == "int main() {}\nx.call(int a, int b)\n",
           "Esc ends the snippet and goes to NORMAL");

    Editing recording(lsp_settings(true));
    capable(recording, "int main() {}\n", true);
    pressed(recording, "qaox.");
    answer(recording, call_item);
    pressed(recording, "<Tab>");
    expect(!active(recording) && body(recording) == "int main() {}\nx.call(int a, int b)\n" &&
               caret_column(recording) == std::string("x.call(int a, int b)").size() + 1U,
           "while recording the commit inserts the plain text with no fields");
    pressed(recording, "<Esc>q");
    expect(macro_of(recording, U'a') == "ox.call(int a, int b)\x1b",
           "the macro holds the plain text as before");
    pressed(recording, "@a");
    expect(body(recording) == "int main() {}\nx.call(int a, int b)\nx.call(int a, int b)\n",
           "the replay puts the same plain text in");

    Editing off(lsp_settings(false));
    capable(off, "int main() {}\n", true);
    pressed(off, "ox.");
    answer(off, call_item);
    pressed(off, "<Tab>");
    expect(!active(off) && body(off) == "int main() {}\nx.call(int a, int b)\n" &&
               caret_column(off) == std::string("x.call(int a, int b)").size() + 1U,
           "with the switch off Vim inserts the plain text");
}
} // namespace

void verify_completion_snippets()
{
    verify_ordinary_walk();
    verify_ordinary_endings();
    verify_switch_off();
    verify_indent_and_entry();
    verify_vim_walk();
    verify_vim_escape_and_recording();
}
} // namespace nenenib::tests
