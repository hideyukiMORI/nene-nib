// 契約 --completion-face のスニペットの穴埋め（#2258・ADR 0200 の 2026-12-11
// の追補）。言語サーバーの
// 補完のスニペットを確定すると、通常モードは最初の場所の既定の字を選び、Vim の INSERT は場所の頭に
// 置いて既定の字を選択の面の色で描く。Tab / Shift+Tab で場所を回り、最後の場所・Esc・場所の外の
// キャレット・undo で終わる。スイッチ snippets がオフ・Vim の録画中は今までどおりの平文（1 バイトも
// 変えない）。替え玉 ScriptedLanguageServer だけを使い、本物のサーバーも窓も使わない。
#include "AutosaveTick.hpp"
#include "CancelSelection.hpp"
#include "CaretMotion.hpp"
#include "ChooseCompletion.hpp"
#include "Column.hpp"
#include "CommandText.hpp"
#include "CommitText.hpp"
#include "ComposeText.hpp"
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
#include "LineNumber.hpp"
#include "MapTimeout.hpp"
#include "MoveCaret.hpp"
#include "NewTab.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "SelectionPresence.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "ShiftIndent.hpp"
#include "SnippetSession.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "SubmitCommand.hpp"
#include "SwitchPane.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "TextPosition.hpp"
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

// Vim の穴埋めの途中の Ctrl+Z / Ctrl+Shift+Z は `u` / `Ctrl-R`（#2188 のレビュー 2）。本文に字を
// 打たず、戻してやり直すと元の本文。
void verify_vim_history_keys()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", true);
    pressed(editing, "ox.");
    answer(editing, call_item);
    pressed(editing, "<Tab>");
    const std::string before = body(editing);
    const bool walking = active(editing) && inserting(editing);
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
    const std::string undone = body(editing);
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::redo});
    expect(walking && undone != before && undone.find("u") == std::string::npos &&
               body(editing) == before,
           "Ctrl+Z and Ctrl+Shift+Z in a Vim snippet undo and redo without typing (#2188)");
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
// 通常モードで確定して場所 2 へ行く（レビュー M1 の試験の頭）。
void confirmed_at_second(Editing &editing)
{
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing, call_item);
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    tab(editing, false);
}

constexpr std::string_view called = "int main() {}|x.call(int a, int b)";

// レビュー M1: キャレットが最後の場所（`$0`）に入れば、End・→・クリックのどれでも終わり、その後の
// Tab は字下げの道（行の終わりでは Tab の文字）に戻る。Tab で着く道は verify_ordinary_walk。
void verify_ordinary_final_stop()
{
    Editing end(lsp_settings(true));
    confirmed_at_second(end);
    applied(end.controller(),
            app::MoveCaret{core::CaretMotion::line_end, core::SelectionAnchoring::collapse});
    expect(!active(end), "End into the final stop ends the snippet");
    tab(end, false);
    expect(text_of(end) == std::string(called) + "\t", "Tab after End puts a tab in");

    Editing right(lsp_settings(true));
    confirmed_at_second(right);
    applied(right.controller(),
            app::MoveCaret{core::CaretMotion::next_character, core::SelectionAnchoring::collapse});
    expect(active(right), "the right arrow onto the end of the field stays in the snippet");
    applied(right.controller(),
            app::MoveCaret{core::CaretMotion::next_character, core::SelectionAnchoring::collapse});
    tab(right, false);
    expect(text_of(right) == std::string(called) + "\t",
           "the right arrow into the final stop ends the snippet and Tab puts a tab in");

    Editing click(lsp_settings(true));
    confirmed_at_second(click);
    applied(click.controller(),
            app::PlaceCaret{core::TextPosition{core::LineNumber{2}, core::Column{21}},
                            core::SelectionAnchoring::collapse});
    expect(!active(click), "a click into the final stop ends the snippet");
    tab(click, false);
    expect(text_of(click) == std::string(called) + "\t", "Tab after the click puts a tab in");
}

// Vim の INSERT で確定して場所 1 にいる窓（m1・m2・m3・M1 の試験の頭）。ex は NORMAL で先に流す
// Ex の行（`map` の設定・空なら流さない）。
void vim_confirmed(Editing &editing, std::string_view ex = {})
{
    capable(editing, "int main() {}\n", true);
    if (!ex.empty())
    {
        static_cast<void>(run_ex(editing.controller(), std::string(ex)));
    }
    pressed(editing, "ox.");
    answer(editing, call_item);
    pressed(editing, "<Tab>");
}

// レビュー M1 の Vim の INSERT: <End> と <Right> で最後の場所に入れば終わり、Tab は Tab の文字。
void verify_vim_final_stop()
{
    Editing end(lsp_settings(true));
    vim_confirmed(end);
    pressed(end, "<End>");
    expect(!active(end) && inserting(end), "<End> into the final stop ends the snippet");
    pressed(end, "<Tab>");
    expect(body(end) == "int main() {}\nx.call(int a, int b)\t\n",
           "Tab after <End> puts a tab character in");

    Editing right(lsp_settings(true));
    vim_confirmed(right);
    pressed(right, "<Tab><Right><Right><Right><Right><Right>");
    expect(active(right), "the arrows inside the second field stay in the snippet");
    pressed(right, "<Right><Tab>");
    expect(!active(right) && body(right) == "int main() {}\nx.call(int a, int b)\t\n",
           "the arrow into the final stop ends the snippet and Tab puts a tab character in");
}

// レビュー m1・m3・n5: IME の確定と Enter はまだ触っていない場所の既定の字を消してから入る。
// `<C-r><Tab>` の Tab は engine が待つ鍵なので、穴埋めは取らず既定の字も消さない。
void verify_vim_untouched_inputs()
{
    Editing ime(lsp_settings(true));
    vim_confirmed(ime);
    static_cast<void>(ime.controller().apply_frame(app::CommitText{"なまえ"}));
    expect(body(ime) == "int main() {}\nx.call(なまえ, int b)\n" && active(ime),
           "an IME commit on an untouched field replaces its default text");

    Editing enter(lsp_settings(true));
    vim_confirmed(enter);
    pressed(enter, "<CR>");
    expect(body(enter) == "int main() {}\nx.call(\n, int b)\n",
           "Enter on an untouched field replaces its default text with the line break");

    // INSERT の Ctrl+V は窓が OS の貼付のまま扱う（ADR 0035）ので、1 鍵を待つのは Ctrl-r。Tab は
    // レジスタの名前にならないので何も入らず、待ちが終わる。
    Editing waiting(lsp_settings(true));
    vim_confirmed(waiting);
    pressed(waiting, "<C-r><Tab>");
    expect(body(waiting) == "int main() {}\nx.call(int a, int b)\n" && inserting(waiting) &&
               active(waiting) && caret_column(waiting) == 8U && drawn(waiting) == "int a",
           "the Tab that Ctrl-r waits for goes to the engine and neither moves nor clears");
}

// レビュー m2: `inoremap jk <Esc>` の `j` の待ちでは既定の字を消さない。待ちが解けて <Esc> が
// 流れれば既定の字は残り、`j` の後に別の字が来れば、流れる `j` の前に消す。
void verify_vim_map_waiting()
{
    Editing escaped(lsp_settings(true));
    vim_confirmed(escaped, "inoremap jk <Esc>");
    pressed(escaped, "jk");
    expect(body(escaped) == "int main() {}\nx.call(int a, int b)\n" && !inserting(escaped) &&
               !active(escaped),
           "jk mapped to Esc leaves the default text and ends the snippet");

    Editing flushed(lsp_settings(true));
    vim_confirmed(flushed, "inoremap jk <Esc>");
    pressed(flushed, "jx");
    expect(body(flushed) == "int main() {}\nx.call(jx, int b)\n" && inserting(flushed),
           "a waiting j flushed by another key replaces the default text");

    Editing timed(lsp_settings(true));
    vim_confirmed(timed, "inoremap jk <Esc>");
    pressed(timed, "j");
    static_cast<void>(timed.controller().apply_frame(app::MapTimeout{}));
    expect(body(timed) == "int main() {}\nx.call(j, int b)\n" && inserting(timed),
           "a waiting j flushed by the map timeout replaces the default text");

    Editing ime(lsp_settings(true));
    vim_confirmed(ime, "inoremap jk <Esc>");
    pressed(ime, "j");
    static_cast<void>(ime.controller().apply_frame(app::CommitText{"あ"}));
    expect(body(ime) == "int main() {}\nx.call(jあ, int b)\n",
           "a waiting j flushed by an IME commit replaces the default text first");

    Editing clicked(lsp_settings(true));
    vim_confirmed(clicked, "inoremap jk <Esc>");
    pressed(clicked, "j");
    applied(clicked.controller(),
            app::PlaceCaret{core::TextPosition{core::LineNumber{1}, core::Column{1}},
                            core::SelectionAnchoring::collapse});
    expect(body(clicked) == "int main() {}\nx.call(j, int b)\n" && !active(clicked),
           "a waiting j flushed by a click outside the fields replaces the default text, then "
           "the click ends the snippet");
}

// 穴埋めの途中でスイッチを切れば終わる（2 回目のレビュー n3）。
void verify_switch_off_midway()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing, call_item);
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    static_cast<void>(editing.controller().apply(app::OpenCommandPalette{}));
    static_cast<void>(editing.controller().apply(app::CommandText{":set nosnippets"}));
    static_cast<void>(editing.controller().apply(app::SubmitCommand{}));
    expect(!active(editing), "turning the switch off ends the running snippet");
}

// Vim の Ctrl-n の列の Ctrl-y と、行のクリックの確定も穴埋めを始める（決める事 2）。
void verify_vim_other_commits()
{
    Editing control_y(lsp_settings(true));
    capable(control_y, "int main() {}\n", true);
    pressed(control_y, "ox.");
    answer(control_y, call_item);
    pressed(control_y, "<C-n><C-y>");
    expect(active(control_y) && inserting(control_y) && drawn(control_y) == "int a",
           "Ctrl-y after Ctrl-n starts the snippet");

    Editing clicked(lsp_settings(true));
    capable(clicked, "int main() {}\n", true);
    pressed(clicked, "ox.");
    answer(clicked, call_item);
    static_cast<void>(clicked.controller().apply_frame(app::ChooseCompletion{std::size_t{0}}));
    expect(active(clicked) && drawn(clicked) == "int a", "a click on the row starts the snippet");
}

// 終わり方の残り（レビュー m5）: タブの切り替え・2 枠で枠を移って場所の外へ・合図では
// 終わらない・穴埋めの途中の確定は新しい穴埋めに入れ替わる（積まない）。
void verify_ordinary_other_endings()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing, call_item);
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    applied(editing.controller(), app::WorkCompleted{});
    applied(editing.controller(), app::AutosaveTick{});
    expect(active(editing) && drawn(editing) == "int a", "the signals do not end the snippet");
    typed(editing, "y.");
    answer(editing, call_item);
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    expect(active(editing) && drawn(editing) == "int a" &&
               text_of(editing) == "int main() {}|x.call(y.call(int a, int b), int b)",
           "a snippet committed inside a field replaces the running one");
    tab(editing, false);
    tab(editing, false);
    expect(!active(editing), "the new snippet ends at its own final stop without going back");
    // redo は試験しない: 確定は redo の列を消すので、穴埋めの途中の redo は起きない（2
    // 回目のレビュー）。

    Editing tabs(lsp_settings(true));
    confirmed_at_second(tabs);
    applied(tabs.controller(), app::NewTab{});
    applied(tabs.controller(), app::SwitchTab{0});
    expect(!active(tabs), "switching tabs ends the snippet");

    Editing panes(lsp_settings(true));
    confirmed_at_second(panes);
    static_cast<void>(panes.controller().apply_frame(app::SplitPane{core::SplitLayout::vertical}));
    static_cast<void>(panes.controller().apply_frame(app::SwitchPane{}));
    applied(panes.controller(),
            app::MoveCaret{core::CaretMotion::document_start, core::SelectionAnchoring::collapse});
    static_cast<void>(panes.controller().apply_frame(app::SwitchPane{}));
    expect(!active(panes), "the caret of the other pane outside the fields ends the snippet");
}

// 行頭の Tab の写しは字下げの 1 段（vim_shift_columns の 1 本・sw=0 は tabstop に従う・#2264 の
// 2 回目のレビュー M1）。通常モードの入口と Vim の言語サーバーの確定の両方。
constexpr std::string_view block_item =
    R"([{"label":"call","insertTextFormat":2,"insertText":"call {\n\t$0\n}"}])";

[[nodiscard]] std::string ordinary_block(std::string_view ex)
{
    Editing editing(lsp_settings(true));
    capable(editing, "", false);
    static_cast<void>(run_ex(editing.controller(), std::string(ex)));
    editing.controller().insert_snippet(core::OffsetRange{core::Offset{0}, core::Offset{0}},
                                        "if (${1:c}) {\n\t$0\n}");
    return text_of(editing);
}

[[nodiscard]] std::string vim_block(std::string_view ex)
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", true);
    static_cast<void>(run_ex(editing.controller(), std::string(ex)));
    pressed(editing, "ox.");
    answer(editing, block_item);
    pressed(editing, "<Tab>");
    return body(editing);
}

// 入口 insert_snippet の形の残り: スイッチがオフは平文（キャレットは終わり）・最後の場所 `${0:x}`
// だけの本体は既定の字を選んで終わる（続く場所が無い）。
void verify_entry_shapes()
{
    Editing off(lsp_settings(false));
    capable(off, "", false);
    off.controller().insert_snippet(core::OffsetRange{core::Offset{0}, core::Offset{0}},
                                    "f(${1:a})$0");
    expect(text_of(off) == "f(a)" && !active(off) && off.controller().snippet() == nullptr &&
               caret_column(off) == 5U && drawn(off).empty(),
           "with the switch off the entry inserts the plain text and the caret goes to its end");
    Editing final_only(lsp_settings(true));
    capable(final_only, "", false);
    final_only.controller().insert_snippet(core::OffsetRange{core::Offset{0}, core::Offset{0}},
                                           "a${0:x}");
    expect(text_of(final_only) == "ax" && drawn(final_only) == "x" && !active(final_only),
           "a body with only a final stop with default text chooses it and ends at once");
}

// クリックで別の場所へ入ると今の場所が移り、Tab はそこから次へ進む。モードを切り替えると終わる。
void verify_click_and_mode()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing, call_item);
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    applied(editing.controller(),
            app::PlaceCaret{core::TextPosition{core::LineNumber{2}, core::Column{16}},
                            core::SelectionAnchoring::collapse});
    const app::SnippetSession *session = editing.controller().snippet();
    expect(session != nullptr && session->current == 1U && active(editing),
           "a click into the second field makes it the current one");
    tab(editing, false);
    expect(!active(editing) &&
               caret_column(editing) == std::string("x.call(int a, int b)").size() + 1U,
           "Tab from the clicked field goes on to the final stop");
    Editing vim(lsp_settings(true));
    vim_confirmed(vim);
    applied(vim.controller(), app::SelectEditMode{core::EditMode::ordinary});
    expect(!active(vim), "switching from Vim to the ordinary mode ends the snippet");
}

// 今の場所の番号（穴埋めが無ければ大きな値）。
[[nodiscard]] std::size_t editing_field(Editing &editing)
{
    const app::SnippetSession *session = editing.controller().snippet();
    return session != nullptr ? session->current : std::size_t{99};
}

// Vim の INSERT の残り: まだ触っていない場所の Delete・Ctrl-n の列の間・`map` の待ちの Tab・
// IME の変換中。
void verify_vim_more_keys()
{
    Editing erased(lsp_settings(true));
    vim_confirmed(erased);
    pressed(erased, "<Del>");
    expect(body(erased) == "int main() {}\nx.call(, int b)\n" && active(erased) &&
               inserting(erased),
           "Delete on an untouched field removes its default text only");
    Editing listed(lsp_settings(true));
    vim_confirmed(listed);
    pressed(listed, "<C-n><Tab>");
    expect(body(listed) == "int main() {}\nx.call(int\tint a, int b)\n" && active(listed) &&
               editing_field(listed) == 0U,
           "while the Ctrl-n list is open Tab is a tab character and does not walk");
    Editing mapped(lsp_settings(true));
    vim_confirmed(mapped, "inoremap jk <Esc>");
    pressed(mapped, "j<Tab>");
    expect(body(mapped) == "int main() {}\nx.call(j\t, int b)\n" && active(mapped) &&
               editing_field(mapped) == 0U,
           "a Tab that flushes a waiting map goes in as a character after the j");
    Editing composing(lsp_settings(true));
    confirmed_at_second(composing);
    applied(composing.controller(), app::ComposeText{composed_of("あ", {}, 0)});
    tab(composing, false);
    expect(active(composing) && editing_field(composing) == 1U,
           "while the IME composes the field walk does not take Tab");
}

void verify_indent_steps()
{
    expect(ordinary_block("set sw=0 et") == "if (c) {|        |}" &&
               ordinary_block("set sw=0 noet") == "if (c) {|\t|}" &&
               ordinary_block("set sw=2 et") == "if (c) {|  |}",
           "a leading tab follows shiftwidth, and tabstop when shiftwidth is 0");
    expect(vim_block("set sw=0 et") == "int main() {}\nx.call {\n        \n}\n" &&
               vim_block("set sw=0 noet") == "int main() {}\nx.call {\n\t\n}\n" &&
               vim_block("set sw=2 et") == "int main() {}\nx.call {\n  \n}\n",
           "the Vim commit of a server snippet takes the same indent step");
}
} // namespace

void verify_completion_snippets()
{
    verify_ordinary_walk();
    verify_ordinary_endings();
    verify_switch_off();
    verify_indent_and_entry();
    verify_indent_steps();
    verify_vim_walk();
    verify_vim_history_keys();
    verify_vim_escape_and_recording();
    verify_ordinary_final_stop();
    verify_vim_final_stop();
    verify_vim_untouched_inputs();
    verify_vim_map_waiting();
    verify_vim_other_commits();
    verify_ordinary_other_endings();
    verify_switch_off_midway();
    verify_entry_shapes();
    verify_click_and_mode();
    verify_vim_more_keys();
}
} // namespace nenenib::tests
