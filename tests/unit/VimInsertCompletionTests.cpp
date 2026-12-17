// 契約 --completion-face の Vim の側（Issue #1845・ADR 0169 の決定 3・ADR 0190 の決定 5）。Vim の
// INSERT の Ctrl-n / Ctrl-p / Ctrl-e / Ctrl-y を、窓が送るのと同じ意図 VimKeyPress
// で流し、補完の面の 行と engine の状態と本文が合うこと・undo の 1 単位・`.`
// の記録・変換中は始まらない・他のタブの語・ 後から届いた LSP
// の候補が列の先頭側に足されて選んでいる語が動かないことを固定する。本文と キャレットとレジスタが
// Vim と合うことは fixture（insert-complete-）が oracle と突き合わせる。 替え玉
// ScriptedLanguageServer だけを使い、本物のサーバーも窓も使わない。
#include "CaretMotion.hpp"
#include "ChooseCompletion.hpp"
#include "CloseCompletion.hpp"
#include "CompletionDirection.hpp"
#include "CompletionFace.hpp"
#include "CompletionFaceLayout.hpp"
#include "CompletionFaceRequest.hpp"
#include "CompletionSource.hpp"
#include "CompletionView.hpp"
#include "ComposeText.hpp"
#include "Composition.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorSettings.hpp"
#include "FilePath.hpp"
#include "LayoutRect.hpp"
#include "MapRow.hpp"
#include "MoveCaret.hpp"
#include "NewTab.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenDocument.hpp"
#include "OpenSettings.hpp"
#include "Scopes.hpp"
#include "ScrollCompletion.hpp"
#include "SelectEditMode.hpp"
#include "Selection.hpp"
#include "SelectionAnchoring.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "VimCharacter.hpp"
#include "VimCompletionOffer.hpp"
#include "VimEditorView.hpp"
#include "VimInsertCompletion.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimModeSet.hpp"
#include "VimNamedRegisters.hpp"
#include "VimNoEffect.hpp"
#include "VimRegister.hpp"
#include "VimRegisterSnapshot.hpp"
#include "VimRemoveRange.hpp"
#include "VimReplaceRange.hpp"
#include "VimSpecialKey.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;

constexpr std::string_view words_text = "a1 a2 a1 x a3 a2";
constexpr std::string_view source_path = "C:\\work\\main.cpp";
constexpr std::string_view clangd_command = R"("C:\LLVM\bin\clangd.exe" --log=error)";
constexpr std::string_view capable_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":[".","->"]}}}})";
// trigger に `-` を持つサーバー（Ctrl-r の名前の鍵 `-` が入れる文字と同じ・#1962）。
constexpr std::string_view dash_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["-"]}}}})";
constexpr std::string_view completion_method = "textDocument/completion";
constexpr std::size_t shown_lines = 4;

// 窓と同じに、鍵を 1 つずつ意図 VimKeyPress で送る。最後の frame を返す。
app::EditorFrame pressed(Editing &editing, std::string_view keys)
{
    app::EditorFrame frame = editing.controller().frame();
    for (const core::VimKey &key : vim_keys_of(keys))
    {
        frame = editing.controller().apply_frame(app::VimKeyPress{key});
    }
    return frame;
}

// 面の表示値（面が無ければ行の無い値）。
[[nodiscard]] app::CompletionView face_of(const app::EditorFrame &frame)
{
    return frame.completion.value_or(
        app::CompletionView{0, {}, 0, 0, 0, false, core::Column{1}, std::nullopt});
}

[[nodiscard]] std::vector<std::string> rows(const app::EditorFrame &frame)
{
    std::vector<std::string> labels;
    if (frame.completion.has_value())
    {
        for (const app::CompletionRowView &row : frame.completion.value().rows)
        {
            labels.push_back(row.label);
        }
    }
    return labels;
}

// 選んでいる行の名前。面が無ければ "<closed>"、どの行も選んでいなければ "<none>"。
[[nodiscard]] std::string chosen(const app::EditorFrame &frame)
{
    if (!frame.completion.has_value())
    {
        return "<closed>";
    }
    const app::CompletionView &view = frame.completion.value();
    return view.selected < view.rows.size() ? view.rows.at(view.selected).label : "<none>";
}

[[nodiscard]] std::string message(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : "";
}

// 見えている行の本文（意図を流さない: 面を閉じる意図を挟まずに読む）。
[[nodiscard]] std::string body(Editing &editing)
{
    return vim_body(editing.controller().frame());
}

[[nodiscard]] bool completing(Editing &editing)
{
    return editing.controller().vim_state().insert_completion != nullptr;
}

// 面が開く・選ぶたびに本文に入る・輪の端で元の接頭辞へ戻る（どの行も選ばない）・Ctrl-p は逆へ。
void verify_ring()
{
    Editing editing;
    open_vim_document(editing, std::string(words_text));
    const auto first = pressed(editing, "fxcwa<C-n>");
    expect(rows(first) == std::vector<std::string>{"a3", "a2", "a1"} && chosen(first) == "a3" &&
               body(editing) == "a1 a2 a1 a3 a3 a2" && completing(editing) &&
               face_of(first).rows.front().source == core::CompletionSource::buffer,
           "Ctrl-n in INSERT opens the face, chooses the nearest word and puts it into the text");
    const auto second = pressed(editing, "<C-n>");
    expect(chosen(second) == "a2" && body(editing) == "a1 a2 a1 a2 a3 a2" &&
               face_of(second).session == face_of(first).session,
           "the next Ctrl-n chooses the next row of the same face and replaces the word");
    const auto original = pressed(editing, "<C-n><C-n>");
    expect(chosen(original) == "<none>" && rows(original).size() == 3 &&
               body(editing) == "a1 a2 a1 a a3 a2" && completing(editing),
           "past the last word the prefix comes back and no row is chosen while the face stays");
    const auto back = pressed(editing, "<C-p>");
    expect(chosen(back) == "a1" && body(editing) == "a1 a2 a1 a1 a3 a2",
           "Ctrl-p walks the ring the other way");
    expect(editing.language_server().touches() == 0,
           "a document without a language server touches no language server port");
}

// Ctrl-e は元の接頭辞へ戻して閉じ、Ctrl-y は確定して閉じ、文字は確定して入り、Esc は確定して
// NORMAL へ。全部が INSERT の undo の 1 単位。
void verify_closing_keys()
{
    Editing editing;
    open_vim_document(editing, std::string(words_text));
    const auto cancelled = pressed(editing, "fxcwa<C-n><C-n><C-e>");
    expect(!cancelled.completion.has_value() && !completing(editing) &&
               !editing.controller().completion_open() && body(editing) == "a1 a2 a1 a a3 a2",
           "Ctrl-e closes the face and puts the prefix back");
    const auto accepted = pressed(editing, "<C-n><C-y>");
    expect(!accepted.completion.has_value() && !completing(editing) &&
               body(editing) == "a1 a2 a1 a3 a3 a2" &&
               editing.controller().vim_state().mode == core::VimMode::insert,
           "Ctrl-y closes the face, keeps the word and stays in INSERT");
    const auto typed = pressed(editing, "<BS><C-n><C-n>.");
    expect(!typed.completion.has_value() && body(editing) == "a1 a2 a1 a2. a3 a2",
           "a typed character accepts the chosen word and goes in after it");
    const auto escaped = pressed(editing, "<BS><BS><C-n><Esc>");
    expect(!escaped.completion.has_value() && body(editing) == "a1 a2 a1 a3 a3 a2" &&
               editing.controller().vim_state().mode == core::VimMode::normal,
           "Esc accepts the chosen word and leaves INSERT");
    static_cast<void>(pressed(editing, "u"));
    expect(body(editing) == words_text, "the whole insert with its completions is one undo unit");
}

// `.` と回数は確定した語を打った本文として繰り返す（Vim の redo・補完をやり直さない）。
void verify_repeat()
{
    Editing editing;
    open_vim_document(editing, std::string(words_text));
    static_cast<void>(pressed(editing, "fxcwa<C-n><Esc>"));
    expect(dot_record_is(editing.controller().vim_state(), std::nullopt, "cwa3<Esc>"),
           "the dot record holds the completed word as typed text, not the Ctrl-n key");
    static_cast<void>(pressed(editing, "0."));
    expect(body(editing) == "a3 a2 a1 a3 a3 a2",
           "the dot command puts the same word in without completing again");
    Editing counted;
    open_vim_document(counted, std::string(words_text));
    static_cast<void>(pressed(counted, "fx3ia<C-n><Esc>"));
    expect(body(counted) == "a1 a2 a1 a3a3a3x a3 a2",
           "a counted insert repeats the completed word");
}

// 面の行と engine の状態は 1 歩ごとに合う（候補が面の 8 行を超えても窓が選んだ行を追う）。
void verify_face_follows_engine()
{
    Editing editing;
    std::string text;
    for (std::size_t index = 0; index < 12; ++index)
    {
        text += "w" + std::string(1, static_cast<char>('a' + index)) + "x ";
    }
    open_vim_document(editing, text + "w");
    static_cast<void>(pressed(editing, "A"));
    bool follows = true;
    for (std::size_t step = 0; step < 12; ++step)
    {
        const auto frame = pressed(editing, "<C-n>");
        const auto &engine = *editing.controller().vim_state().insert_completion;
        const app::CompletionView view = face_of(frame);
        follows = follows && engine.selected == step && view.total == 12 &&
                  view.rows.size() == core::completion_face_rows &&
                  view.first + view.selected == engine.selected &&
                  chosen(frame) == engine.words->at(engine.selected) &&
                  body(editing) == text + chosen(frame);
    }
    expect(follows, "the chosen row, the engine's position and the text agree at every step");
    const auto ended = pressed(editing, "<C-n>");
    expect(chosen(ended) == "<none>" && body(editing) == text + "w",
           "after the twelfth word the prefix comes back");
}

// 変換中は始まらない。候補が無ければ 1 行知らせて何もしない。engine の外の出来事で面を閉じると
// 選んでいた語は確定し、`.` の記録に残る。
void verify_refusals_and_outside_close()
{
    Editing composing;
    open_vim_document(composing, std::string(words_text));
    static_cast<void>(pressed(composing, "fxcwa"));
    static_cast<void>(
        composing.controller().apply_frame(app::ComposeText{composed_of("\xE3\x81\x82", {}, 1)}));
    const auto refused = pressed(composing, "<C-n>");
    expect(!refused.completion.has_value() && !completing(composing),
           "Ctrl-n does not start a completion while the IME is composing");

    Editing empty;
    open_vim_document(empty, "fo");
    const auto nothing = pressed(empty, "A<C-n>");
    expect(!nothing.completion.has_value() && !completing(empty) && body(empty) == "fo" &&
               message(nothing) == core::ui_text(core::UiMessage::notice_completion_none,
                                                 empty.controller().display_language()),
           "with no candidate Ctrl-n changes nothing and says there are no completions");

    Editing editing;
    open_vim_document(editing, std::string(words_text));
    static_cast<void>(pressed(editing, "fxcwa<C-n>"));
    const auto closed = editing.controller().apply_frame(app::CloseCompletion{});
    expect(!closed.completion.has_value() && !completing(editing) &&
               body(editing) == "a1 a2 a1 a3 a3 a2" &&
               editing.controller().vim_state().mode == core::VimMode::insert,
           "closing the face from outside keeps the chosen word and INSERT");
    static_cast<void>(pressed(editing, "z<Esc>"));
    expect(dot_record_is(editing.controller().vim_state(), std::nullopt, "cwa3z<Esc>"),
           "the word accepted by the outside close is in the dot record");
}

// 面の行のクリックはその候補を入れて確定する（INSERT のまま・`.` の記録に残る）。面のホイールは
// 窓だけを送り、選んでいる語を変えない。
void verify_click()
{
    Editing editing;
    open_vim_document(editing, std::string(words_text));
    static_cast<void>(pressed(editing, "fxcwa<C-n>"));
    const auto scrolled = editing.controller().apply_frame(app::ScrollCompletion{1});
    expect(scrolled.completion.has_value() && completing(editing) &&
               body(editing) == "a1 a2 a1 a3 a3 a2",
           "the wheel on the face keeps the completion and the chosen word");
    const auto clicked = editing.controller().apply_frame(app::ChooseCompletion{2});
    expect(!clicked.completion.has_value() && !completing(editing) &&
               body(editing) == "a1 a2 a1 a1 a3 a2" &&
               editing.controller().vim_state().mode == core::VimMode::insert,
           "a click on a row puts that candidate in, closes the face and stays in INSERT");
    static_cast<void>(pressed(editing, "z<Esc>"));
    expect(dot_record_is(editing.controller().vim_state(), std::nullopt, "cwa1z<Esc>"),
           "the clicked candidate is in the dot record as typed text");
    static_cast<void>(pressed(editing, "u"));
    expect(body(editing) == words_text, "the click is part of the one undo unit of the insert");
}

// 設定の面との排他: 設定の面が開いている間に届いた Ctrl-n は設定の面を閉じるだけで、補完を
// 始めない（その次の Ctrl-n は始める）。
void verify_settings_exclusive()
{
    Editing editing;
    open_vim_document(editing, std::string(words_text));
    static_cast<void>(pressed(editing, "fxcwa"));
    static_cast<void>(editing.controller().apply_frame(app::OpenSettings{}));
    const auto refused = pressed(editing, "<C-n>");
    expect(!refused.completion.has_value() && !completing(editing) &&
               body(editing) == "a1 a2 a1 a a3 a2",
           "Ctrl-n that arrives while the settings face is open starts no completion");
    const auto started = pressed(editing, "<C-n>");
    expect(started.completion.has_value() && completing(editing),
           "the next Ctrl-n starts the completion once the settings face is closed");
}

// 他のタブの語（語の表を持つタブだけ・ADR 0169 の決定 1）は今の文書の語の後ろに並ぶ。
void verify_other_tabs()
{
    Editing editing;
    open_vim_document(editing, "zeta1 zeta2 ze");
    static_cast<void>(pressed(editing, "A<C-n><Esc>"));
    static_cast<void>(editing.controller().apply_frame(app::NewTab{}));
    const auto face = pressed(editing, "ize<C-n>");
    expect(rows(face) == std::vector<std::string>{"zeta1", "zeta2"} && chosen(face) == "zeta1" &&
               face_of(face).rows.front().source == core::CompletionSource::other_buffers &&
               body(editing) == "zeta1",
           "the words of another tab are offered after the words of this document");
}

[[nodiscard]] SettingsReading lsp_settings(std::vector<core::MapRow> maps)
{
    auto settings = core::default_editor_settings();
    settings.lsp = true;
    settings.lsp_commands = {{"cpp", std::string{clangd_command}}};
    settings.maps = std::move(maps);
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

[[nodiscard]] SettingsReading lsp_settings()
{
    return lsp_settings({});
}

// main.cpp を開いて補完の能力つきで `initialize` に答え、Vim のモードにする（eol の文書なので
// Vim の本文は 1 行。試験は `o` で 2 行目を開いて打つ）。
// answer は `initialize` の答え（既定は trigger `.` `->`）。
void capable(Editing &editing, std::string_view answer)
{
    editing.files().hold_at(std::string(source_path), Bytes{std::string("int main() {}\n")});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    editing.language_server().serve(app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    editing.language_server().serve(app::ServerMessage{std::string{answer}});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    static_cast<void>(editing.controller().apply(app::VisibleLines{shown_lines}));
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
}

void capable(Editing &editing)
{
    capable(editing, capable_answer);
}

// 打ったときの粒（#1979）もオンの言語サーバーつきの設定。
[[nodiscard]] SettingsReading sparks_lsp_settings()
{
    auto settings = core::default_editor_settings();
    settings.lsp = true;
    settings.lsp_commands = {{"cpp", std::string{clangd_command}}};
    settings.caret_sparks = true;
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

// main.cpp を開いて子は起きたが `initialize` に答えていない（awake だが running でない）窓。
void starting(Editing &editing)
{
    editing.files().hold_at(std::string(source_path), Bytes{std::string("int main() {}\n")});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    editing.language_server().serve(app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    static_cast<void>(editing.controller().apply(app::VisibleLines{shown_lines}));
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
}

[[nodiscard]] app::EditorFrame answered(Editing &editing, std::string_view result)
{
    auto &server = editing.language_server();
    server.answer(server.requests(completion_method).back(), result);
    return editing.controller().apply_frame(app::WorkCompleted{});
}

[[nodiscard]] bool contains(std::string_view text, std::string_view part)
{
    return text.find(part) != std::string_view::npos;
}

// 送った補完の要求のどれかが、手で開いた形（triggerKind 1）で position を持つか。
[[nodiscard]] bool asked_at(const std::vector<std::string> &sent, std::string_view position)
{
    for (const std::string &message : sent)
    {
        if (contains(message, completion_method) && contains(message, position) &&
            contains(message, R"("context":{"triggerKind":1})"))
        {
            return true;
        }
    }
    return false;
}

// LSP が動いている文書: 始める鍵で要求を 1 つ送り、後から届いた候補を列の先頭側に足す。選んで
// いる語は動かない（同じ綴りは LSP の 1 つ）。
void verify_server_candidates()
{
    Editing editing(lsp_settings());
    capable(editing);
    auto &server = editing.language_server();
    const auto face = pressed(editing, "omap ma<C-n><C-n>");
    expect(rows(face) == std::vector<std::string>{"main", "map"} && chosen(face) == "map" &&
               server.requests(completion_method).size() == 1 &&
               asked_at(server.sent(), R"("position":{"line":1,"character":6})"),
           "the first Ctrl-n shows the buffer words at once and asks the server once at the caret");
    const auto filled = answered(
        editing,
        R"j([{"label":"max","sortText":"b"},{"label":"main","sortText":"a","detail":"int ()"},{"label":"zeta"},{"label":"myArray"}])j");
    const app::CompletionView view = face_of(filled);
    expect(rows(filled) == std::vector<std::string>{"main", "max", "map"} &&
               chosen(filled) == "map" && body(editing) == "int main() {}\nmap map\n" &&
               view.rows.front().source == core::CompletionSource::language_server &&
               view.rows.front().detail == "int ()" && view.detailed &&
               view.rows.back().source == core::CompletionSource::buffer,
           "the answer goes before the buffer words, narrowed by the prefix only (a fuzzy match "
           "such as myArray stays out of Vim's list), and the chosen word and the text do not "
           "move");
    expect(!editing.controller().language_answers().completion.has_value(),
           "the answer is taken out of the state once the face has it");
    const auto stepped = pressed(editing, "<C-p>");
    expect(chosen(stepped) == "max" && body(editing) == "int main() {}\nmap max\n" &&
               server.requests(completion_method).size() == 1,
           "the next key walks the merged list without asking again");
    const auto closed = pressed(editing, "<Esc>");
    expect(!closed.completion.has_value() && body(editing) == "int main() {}\nmap max\n",
           "Esc accepts the server candidate and closes the face");
}

// 本文の語が無くても答えを待ち、届いた候補で面が出る（どの行も選ばない）。空の答えは知らせる。
// 答えを待つ間に閉じたら要求を取り消す。
void verify_waiting()
{
    Editing editing(lsp_settings());
    capable(editing);
    auto &server = editing.language_server();
    const auto waiting = pressed(editing, "oap<C-n>");
    expect(!waiting.completion.has_value() && message(waiting).empty() && completing(editing) &&
               editing.controller().completion_open() && body(editing) == "int main() {}\nap\n",
           "with no buffer word the completion waits for the answer without touching the text");
    // 答えの前の 2 回目の Ctrl-n・Ctrl-p は本文を変えないので、履歴に何も積まず未保存にしない
    // （#1850 の S1）。
    const std::size_t revision = editing.controller().history().revision();
    const auto again = pressed(editing, "<C-n><C-p>");
    expect(!again.completion.has_value() && completing(editing) &&
               editing.controller().history().revision() == revision &&
               body(editing) == "int main() {}\nap\n",
           "stepping a completion that only waits for the answer puts nothing on the history");
    const auto shown = answered(editing, R"([{"label":"Apple"},{"label":"other"}])");
    expect(rows(shown) == std::vector<std::string>{"Apple"} && chosen(shown) == "<none>" &&
               body(editing) == "int main() {}\nap\n",
           "the answer opens the waiting face with no row chosen");
    static_cast<void>(pressed(editing, "<C-n><Esc>0."));
    expect(body(editing) == "int main() {}\nApple\nApple\n",
           "a candidate that does not start with the typed prefix replaces it, and the dot "
           "command repeats the replacement");
    static_cast<void>(pressed(editing, "A zz<C-n>"));
    const auto nothing = answered(editing, "[]");
    expect(!nothing.completion.has_value() && !completing(editing) &&
               message(nothing) == core::ui_text(core::UiMessage::notice_completion_none,
                                                 editing.controller().display_language()),
           "an empty answer to a waiting completion closes it and says there are no completions");
    static_cast<void>(pressed(editing, "<C-n>"));
    const std::size_t waiting_revision = editing.controller().history().revision();
    static_cast<void>(pressed(editing, "<C-e><C-n>"));
    expect(completing(editing) && editing.controller().history().revision() == waiting_revision,
           "Ctrl-e on a waiting completion closes it without touching the history");
    const auto id = server.requests(completion_method).back();
    static_cast<void>(pressed(editing, "x"));
    expect(!server.cancelled().empty() && server.cancelled().back() == id && !completing(editing),
           "a key that ends a waiting completion cancels its request");
}

// `textEdit` の範囲: 語の頭から始まる範囲はそのまま、語の頭より前から始まり入れる本文がその間の
// 本文で始まる範囲は残りを入れ、直せない範囲の候補は列に入れない。
void verify_text_edit_range()
{
    Editing editing(lsp_settings());
    capable(editing);
    static_cast<void>(pressed(editing, "ox.ma<C-n>"));
    const auto filled = answered(
        editing,
        R"j([{"label":"mango","sortText":"a","textEdit":{"range":{"start":{"line":1,"character":2},"end":{"line":1,"character":4}},"newText":"mango()"}},{"label":"mast","sortText":"b","textEdit":{"range":{"start":{"line":1,"character":0},"end":{"line":1,"character":4}},"newText":"x.mast"}},{"label":"mad","sortText":"c","textEdit":{"range":{"start":{"line":1,"character":1},"end":{"line":1,"character":4}},"newText":"->mad"}},{"label":"maze","sortText":"d","textEdit":{"range":{"start":{"line":1,"character":2},"end":{"line":1,"character":6}},"newText":"maze"}}])j");
    expect(rows(filled) == std::vector<std::string>{"mango", "mast", "main"} &&
               chosen(filled) == "main",
           "a candidate whose text edit cannot be written from the word start to the caret is "
           "left out");
    static_cast<void>(pressed(editing, "<C-p>"));
    expect(body(editing) == "int main() {}\nx.mast\n",
           "a text edit that starts before the word start puts in the rest of its text");
    static_cast<void>(pressed(editing, "<C-p>"));
    expect(body(editing) == "int main() {}\nx.mango()\n",
           "a text edit that starts at the word start puts in its whole text");
}

// 送った補完の要求の数（打鍵が自動に開く面の試験・#1962）。
[[nodiscard]] std::size_t completion_requests(Editing &editing)
{
    return editing.language_server().requests(completion_method).size();
}

// #1962: INSERT で triggerCharacters の 1 文字を打つと、自動の形（triggerKind 2）の要求が 1
// 通出て、 答えで面が開く（どの行も選ばず本文を変えない）。語の文字で絞り、Ctrl-n
// で選ぶたびに本文へ入れ （ADR 0169 の形）、Esc で確定して NORMAL へ。`.` の記録は打った文字 ＋
// 確定した語、undo は 1 単位。
void verify_triggered_face()
{
    Editing editing(lsp_settings());
    capable(editing);
    const auto waiting = pressed(editing, "ox.");
    const auto &sent = editing.language_server().sent();
    expect(completion_requests(editing) == 1 && !waiting.completion.has_value() &&
               editing.controller().completion_open() && !completing(editing) &&
               contains(sent.back(), R"("context":{"triggerKind":2,"triggerCharacter":"."})") &&
               body(editing) == "int main() {}\nx.\n",
           "a trigger character typed in INSERT asks the server once and waits for the answer");
    const auto shown =
        answered(editing, R"([{"label":"size"},{"label":"swap"},{"label":"empty"}])");
    expect(rows(shown) == std::vector<std::string>{"empty", "size", "swap"} &&
               chosen(shown) == "<none>" && !completing(editing) &&
               face_of(shown).rows.front().source == core::CompletionSource::language_server &&
               body(editing) == "int main() {}\nx.\n",
           "the answer opens the face with no row chosen and the text untouched");
    const auto narrowed = pressed(editing, "s");
    expect(rows(narrowed) == std::vector<std::string>{"size", "swap"} &&
               chosen(narrowed) == "<none>" && completion_requests(editing) == 1 &&
               body(editing) == "int main() {}\nx.s\n",
           "a word character narrows the face by the prefix");
    const auto stepped = pressed(editing, "<C-n>");
    expect(chosen(stepped) == "size" && completing(editing) &&
               body(editing) == "int main() {}\nx.size\n",
           "Ctrl-n chooses the first row and puts it into the text");
    const auto next = pressed(editing, "<C-n>");
    expect(chosen(next) == "swap" && body(editing) == "int main() {}\nx.swap\n",
           "the next Ctrl-n replaces the word with the next row");
    const auto escaped = pressed(editing, "<Esc>");
    expect(!escaped.completion.has_value() && !editing.controller().completion_open() &&
               editing.controller().vim_state().mode == core::VimMode::normal &&
               body(editing) == "int main() {}\nx.swap\n",
           "Esc accepts the chosen word and leaves INSERT");
    expect(dot_record_is(editing.controller().vim_state(), std::nullopt, "ox.swap<Esc>"),
           "the dot record holds the typed characters and the accepted word");
    static_cast<void>(pressed(editing, "u"));
    expect(body(editing) == "int main() {}\n", "the insert with its completion is one undo unit");
}

// #1962: 何も選んでいない面の Ctrl-e と Ctrl-y は本文を変えずに面を閉じ、INSERT のまま。Enter は
// Vim のまま改行を入れて面を閉じ、語の文字でない文字は閉じる。2 文字の trigger（`->`）でも開く。
void verify_triggered_keys()
{
    Editing editing(lsp_settings());
    capable(editing);
    static_cast<void>(pressed(editing, "ox."));
    static_cast<void>(answered(editing, R"([{"label":"size"}])"));
    const std::size_t revision = editing.controller().history().revision();
    const auto cancelled = pressed(editing, "<C-e>");
    expect(!cancelled.completion.has_value() && !editing.controller().completion_open() &&
               editing.controller().vim_state().mode == core::VimMode::insert &&
               editing.controller().history().revision() == revision &&
               body(editing) == "int main() {}\nx.\n",
           "Ctrl-e on a face with no chosen row closes it without touching the text");
    static_cast<void>(pressed(editing, "<BS>."));
    static_cast<void>(answered(editing, R"([{"label":"size"}])"));
    const auto accepted = pressed(editing, "<C-y>");
    expect(!accepted.completion.has_value() && completion_requests(editing) == 2 &&
               editing.controller().vim_state().mode == core::VimMode::insert &&
               body(editing) == "int main() {}\nx.\n",
           "Ctrl-y on a face with no chosen row closes it without touching the text");
    static_cast<void>(pressed(editing, "."));
    static_cast<void>(answered(editing, R"([{"label":"size"}])"));
    const auto entered = pressed(editing, "<CR>");
    expect(!entered.completion.has_value() && !editing.controller().completion_open() &&
               body(editing) == "int main() {}\nx..\n\n",
           "Enter breaks the line as in Vim and closes the face");
    static_cast<void>(pressed(editing, "y."));
    static_cast<void>(answered(editing, R"([{"label":"size"}])"));
    const auto spaced = pressed(editing, " ");
    expect(!spaced.completion.has_value() && !editing.controller().completion_open() &&
               body(editing) == "int main() {}\nx..\ny. \n",
           "a character that is not a word character closes the face");
    static_cast<void>(pressed(editing, "p->"));
    expect(completion_requests(editing) == 5 && editing.controller().completion_open(),
           "a two-character trigger opens the face when its last character is typed");
}

// #1962: 答えを待つ間の鍵は Vim のまま。Ctrl-n は待っていた要求を取り消して本文の語の補完を開き、
// INSERT を抜けると待っていた要求を取り消す。
void verify_triggered_waiting()
{
    Editing editing(lsp_settings());
    capable(editing);
    auto &server = editing.language_server();
    static_cast<void>(pressed(editing, "omain x."));
    const auto waited = server.requests(completion_method).back();
    static_cast<void>(pressed(editing, "<C-n>"));
    expect(!server.cancelled().empty() && server.cancelled().back() == waited &&
               completing(editing) && completion_requests(editing) == 2,
           "Ctrl-n while the triggered request waits cancels it and opens the buffer completion");
    static_cast<void>(pressed(editing, "<C-e><Esc>A."));
    const auto left = server.requests(completion_method).back();
    static_cast<void>(pressed(editing, "<Esc>"));
    expect(server.cancelled().back() == left && !editing.controller().completion_open(),
           "leaving INSERT cancels the triggered request");
}

// #1962: 再生（`.` `@`）と :normal!（press_vim_keys）の鍵では要求を出さず面を開かない。録るのは
// 打った鍵だけで、再生の結果は言語サーバーに依らない。
void verify_triggered_replays()
{
    Editing editing(lsp_settings());
    capable(editing);
    static_cast<void>(pressed(editing, "ox.<Esc>"));
    expect(completion_requests(editing) == 1, "the typed trigger asks once");
    static_cast<void>(pressed(editing, "."));
    expect(completion_requests(editing) == 1 && !editing.controller().completion_open() &&
               body(editing) == "int main() {}\nx.\nx.\n",
           "the dot command repeats the text without asking the server");
    static_cast<void>(pressed(editing, "qaoy.<Esc>q"));
    expect(completion_requests(editing) == 2, "the trigger typed while recording asks once");
    static_cast<void>(pressed(editing, "@a"));
    expect(completion_requests(editing) == 2 && !editing.controller().completion_open(),
           "replaying the macro asks nothing and opens no face");
    expect(editing.controller().text().text() == "int main() {}\nx.\nx.\ny.\ny.\n",
           "replaying the macro puts the recorded text in");
    static_cast<void>(editing.controller().press_vim_keys(vim_keys_of("oz.")));
    expect(completion_requests(editing) == 2 && !editing.controller().completion_open(),
           "keys fed as :normal! ask nothing");
}

constexpr core::VimModeSet insert_modes{false, true, false, false, false};

// #1962: 打った文字として数えるのは、出どころが typed で 1 鍵の引数を待たずに INSERT が受けた
// 文字の鍵だけ。`map` の右辺（`inoremap x .`）と Ctrl-r のレジスタの名前（`-` を持つ `"-` の
// `<C-r>-`・名前の鍵と入る文字が同じで、キャレットも 1 字だけ進む）で入った trigger は頼まない。
void verify_triggered_not_typed()
{
    Editing mapped(lsp_settings({core::MapRow{insert_modes, "x", ".", false}}));
    capable(mapped);
    static_cast<void>(pressed(mapped, "ox"));
    expect(completion_requests(mapped) == 0 && !mapped.controller().completion_open() &&
               body(mapped) == "int main() {}\n.\n",
           "a trigger put in by the right side of a map asks nothing");
    Editing named(lsp_settings());
    capable(named, dash_answer);
    static_cast<void>(pressed(named, "o--<Esc>x"));
    expect(completion_requests(named) == 2 && body(named) == "int main() {}\n-\n",
           "each typed trigger asks once");
    static_cast<void>(pressed(named, "a<C-r>-"));
    expect(completion_requests(named) == 2 && !named.controller().completion_open() &&
               body(named) == "int main() {}\n--\n",
           "a trigger put in by the register named after Ctrl-r asks nothing");
}

// #1962: 左辺の待ち（`inoremap jk <Esc>` の `j`）の後に打った trigger は、待っていた鍵と一度に
// 流れても打った文字として頼む。左辺は今までどおり効く。
void verify_triggered_after_pending()
{
    Editing editing(lsp_settings({core::MapRow{insert_modes, "jk", "<Esc>", false}}));
    capable(editing);
    static_cast<void>(pressed(editing, "oxj"));
    expect(completion_requests(editing) == 0 && body(editing) == "int main() {}\nx\n",
           "the first key of a map waits without putting anything in");
    static_cast<void>(pressed(editing, "."));
    expect(completion_requests(editing) == 1 && editing.controller().completion_open() &&
               body(editing) == "int main() {}\nxj.\n",
           "a trigger typed after a waiting key asks once when both go in together");
    static_cast<void>(pressed(editing, "jk"));
    expect(editing.controller().vim_state().mode == core::VimMode::normal &&
               !editing.controller().completion_open() && body(editing) == "int main() {}\nxj.\n",
           "the map still leaves INSERT and the waiting request ends");
}

// #1962: 何も選んでいない面を閉じる Ctrl-e と Ctrl-y は録画に積まない（レジスタは打った文字と Esc
// だけ）。
void verify_triggered_recording()
{
    Editing editing(lsp_settings());
    capable(editing);
    static_cast<void>(pressed(editing, "qaox."));
    static_cast<void>(answered(editing, R"([{"label":"size"}])"));
    static_cast<void>(pressed(editing, "<C-e>y."));
    static_cast<void>(answered(editing, R"([{"label":"size"}])"));
    static_cast<void>(pressed(editing, "<C-y><Esc>q"));
    const core::VimState &vim = editing.controller().vim_state();
    const core::VimRegister &held =
        vim.registers.registers.at(core::vim_register_index(U'a').value_or(0)).value();
    expect(completion_requests(editing) == 2 && held.text == "ox.y.\x1b" &&
               body(editing) == "int main() {}\nx.y.\n",
           "Ctrl-e and Ctrl-y that only close the face are not recorded");
}

// #1962: LSP がオフの文書では、同じ鍵の列が言語サーバーの port に触れず、面を開かない。
void verify_triggered_off()
{
    Editing editing;
    open_vim_document(editing, "a");
    static_cast<void>(pressed(editing, "ox.y<Esc>"));
    expect(editing.language_server().touches() == 0 && !editing.controller().completion_open() &&
               body(editing) == "a\nx.y",
           "with the language server off a trigger character only inserts itself");
}

// #1979: 打ったときの粒がオンで見張りが立っても、言語サーバーへ渡すのは鍵を流す前に running だった
// ときだけで、1 つの trigger に 1 回だけ（#1988 のレビュー R2）。打った文字は粒の番号に数える。
void verify_triggered_with_sparks()
{
    Editing waiting(sparks_lsp_settings());
    starting(waiting);
    static_cast<void>(pressed(waiting, "ox."));
    expect(completion_requests(waiting) == 0 && !waiting.controller().completion_open() &&
               waiting.controller().frame().typed == 2 && body(waiting) == "int main() {}\nx.\n",
           "with the sparks on a starting server is asked nothing while the typed keys count");
    Editing running(sparks_lsp_settings());
    capable(running);
    static_cast<void>(pressed(running, "ox."));
    expect(completion_requests(running) == 1 && running.controller().completion_open() &&
               running.controller().frame().typed == 2,
           "with the sparks on a running server is asked once for the trigger");
}

using CompletionWords = std::shared_ptr<const std::vector<std::string>>;

[[nodiscard]] core::VimState opened_completion(std::string original, CompletionWords words)
{
    core::VimState state = empty_vim_state();
    state.mode = core::VimMode::insert;
    state.insert_completion = std::make_shared<const core::VimInsertCompletion>(
        core::VimInsertCompletion{std::move(words), std::move(original), core::Offset{0}, 0,
                                  core::CompletionDirection::forward});
    return state;
}

// 公開の口の端（#1845 / #1971）: 開いていない補完・範囲の外の候補・新しい列に無い語は状態を
// 変えない。
void verify_engine_edges()
{
    const auto buffer = core::TextBuffer::from_utf8("ab x").value();
    const core::Selection caret = core::collapsed_at(core::Offset{2});
    const core::VimEditorView view{buffer, caret, std::nullopt};
    core::VimState idle = empty_vim_state();
    idle.mode = core::VimMode::insert;
    const auto words =
        std::make_shared<const std::vector<std::string>>(std::vector<std::string>{"ac", "ad"});
    expect(core::vim_completion_typed(idle, std::nullopt).empty() &&
               core::vim_completion_reoffered(idle, words).insert_completion == nullptr &&
               std::holds_alternative<core::VimNoEffect>(
                   core::vim_completion_chosen(idle, view, 0).effect) &&
               core::vim_completion_settled(idle).completion_offer == nullptr,
           "with no open completion nothing is typed, offered again or chosen");
    const core::VimState offered =
        core::vim_completion_offered(idle, core::VimCompletionOffer{words, core::Offset{0}});
    expect(core::vim_completion_settled(offered).completion_offer == nullptr,
           "settling drops a waiting offer that never opened");
    const core::VimState open = opened_completion("ab", words);
    for (const auto key : {core::VimSpecialKey::control_f, core::VimSpecialKey::control_b,
                           core::VimSpecialKey::control_a, core::VimSpecialKey::control_x})
    {
        expect(core::vim_completion_ends(open, core::VimKey{key}),
               "a key that is not a completion key closes the open completion");
    }
    expect(
        core::vim_completion_reoffered(open, nullptr).insert_completion == open.insert_completion &&
            core::vim_completion_reoffered(open, std::make_shared<const std::vector<std::string>>(
                                                     std::vector<std::string>{"zz"}))
                    .insert_completion == open.insert_completion &&
            std::holds_alternative<core::VimNoEffect>(
                core::vim_completion_chosen(open, view, 2).effect),
        "a new list without the chosen word and an index past the list change nothing");
    const auto chosen_step = core::vim_completion_chosen(open, view, 1);
    const auto *const put = std::get_if<core::VimReplaceRange>(&chosen_step.effect);
    expect(put != nullptr && put->utf8 == "ad" && chosen_step.next.insert_completion == nullptr,
           "choosing a row without a recording puts the word in and closes the completion");
}

// 確定した語を打った鍵の列は、元の接頭辞と違う分を Vim の 1 文字の頭から消して打ち直す（Vim の
// ins_compl_fixRedoBufForLeader の mb_head_off・#1971）。
void verify_typed_heads()
{
    const core::VimState open = opened_completion(
        "ab", std::make_shared<const std::vector<std::string>>(std::vector<std::string>{"ac"}));
    expect(core::vim_completion_typed(open, std::nullopt) ==
               std::vector<core::VimKey>{core::VimKey{core::VimSpecialKey::backspace},
                                         core::VimKey{core::VimCharacter{U'c'}}},
           "the typed keys erase the differing tail of the prefix and type the rest");
    const core::VimState wide = opened_completion(
        "\xE3\x81\x82\xE3\x81\x84", std::make_shared<const std::vector<std::string>>(
                                        std::vector<std::string>{"\xE3\x81\x82\xE3\x81\x86"}));
    expect(core::vim_completion_typed(wide, std::nullopt) ==
               std::vector<core::VimKey>{core::VimKey{core::VimSpecialKey::backspace},
                                         core::VimKey{core::VimCharacter{U'う'}}},
           "a shared head inside a character is cut back to the character start");
    const core::VimState combined = opened_completion(
        "e\xCC\x81",
        std::make_shared<const std::vector<std::string>>(std::vector<std::string>{"ex"}));
    expect(core::vim_completion_typed(combined, std::nullopt) ==
               std::vector<core::VimKey>{core::VimKey{core::VimSpecialKey::backspace},
                                         core::VimKey{core::VimCharacter{U'e'}},
                                         core::VimKey{core::VimCharacter{U'x'}}},
           "a shared head before a combining mark is cut back to the base character");
}

// スニペットの欄を空ける口は INSERT でキャレットから始まる本文の中の範囲だけを消す（#1845）。
void verify_snippet_field_edges()
{
    const auto buffer = core::TextBuffer::from_utf8("ab x").value();
    const core::Selection caret = core::collapsed_at(core::Offset{2});
    const core::VimEditorView view{buffer, caret, std::nullopt};
    core::VimState insert = empty_vim_state();
    insert.mode = core::VimMode::insert;
    const auto cleared = [&](const core::VimState &state, std::size_t begin, std::size_t end)
    {
        return core::vim_snippet_field_cleared(
            state, view, core::OffsetRange{core::Offset{begin}, core::Offset{end}});
    };
    expect(std::holds_alternative<core::VimNoEffect>(cleared(empty_vim_state(), 2, 3).effect) &&
               std::holds_alternative<core::VimNoEffect>(cleared(insert, 1, 3).effect) &&
               std::holds_alternative<core::VimNoEffect>(cleared(insert, 2, 2).effect) &&
               std::holds_alternative<core::VimNoEffect>(cleared(insert, 2, 9).effect),
           "outside INSERT, away from the caret, empty or past the text nothing is cleared");
    const auto removed = cleared(insert, 2, 3);
    const auto *const range = std::get_if<core::VimRemoveRange>(&removed.effect);
    expect(range != nullptr && range->range.end == core::Offset{3} && removed.change.has_value(),
           "a field from the caret inside the text is removed as a change");
}

// 補完の写しが使えないときの Ctrl-n と、開いていない補完への Ctrl-e Ctrl-y は本文に触れない
// （INSERT の「上 / 下の行の文字を写す」は入れない・VimSpecialKey の control_e）。
void verify_unopened_completion_keys()
{
    const auto buffer = core::TextBuffer::from_utf8("ab x").value();
    const core::Selection caret = core::collapsed_at(core::Offset{2});
    const core::VimEditorView view{buffer, caret, std::nullopt};
    core::VimState insert = empty_vim_state();
    insert.mode = core::VimMode::insert;
    const auto words =
        std::make_shared<const std::vector<std::string>>(std::vector<std::string>{"ac"});
    for (const core::VimCompletionOffer &offer :
         {core::VimCompletionOffer{nullptr, core::Offset{0}},
          core::VimCompletionOffer{words, core::Offset{3}}})
    {
        const auto step = core::vim_step(core::vim_completion_offered(insert, offer), view,
                                         core::VimKey{core::VimSpecialKey::control_n});
        expect(std::holds_alternative<core::VimNoEffect>(step.effect) &&
                   step.next.insert_completion == nullptr && step.next.completion_offer == nullptr,
               "Ctrl-n without usable words or with the head after the caret opens nothing");
    }
    Editing editing;
    open_vim_document(editing, "ab\ncd");
    static_cast<void>(pressed(editing, "i<C-e><C-y>x<Esc>"));
    expect(body(editing) == "xab\ncd" && !completing(editing),
           "Ctrl-e and Ctrl-y without an open completion copy nothing into the text");
}

// 面の配置: 選んでいる行が無い（rows 以上）ときは先頭から出す。
void verify_layout_without_choice()
{
    const core::LayoutRect tight{0, 0, 300, 150};
    const core::LayoutRect middle{20, 60, 22, 80};
    const auto layout = core::completion_face_layout(
        core::CompletionFaceRequest{middle, 20, tight, 8, 8, false, 96});
    expect(layout.rows == 2 && layout.first == 0,
           "a face with no chosen row shows its rows from the first");
}
} // namespace

void verify_vim_insert_completion()
{
    verify_ring();
    verify_closing_keys();
    verify_repeat();
    verify_face_follows_engine();
    verify_refusals_and_outside_close();
    verify_click();
    verify_settings_exclusive();
    verify_other_tabs();
    verify_server_candidates();
    verify_waiting();
    verify_text_edit_range();
    verify_layout_without_choice();
    verify_engine_edges();
    verify_typed_heads();
    verify_snippet_field_edges();
    verify_unopened_completion_keys();
    verify_triggered_face();
    verify_triggered_keys();
    verify_triggered_waiting();
    verify_triggered_replays();
    verify_triggered_off();
    verify_triggered_with_sparks();
    verify_triggered_not_typed();
    verify_triggered_after_pending();
    verify_triggered_recording();
}
} // namespace nenenib::tests
