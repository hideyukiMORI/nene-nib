// 補完の確定の `completionItem/resolve`（#2270・ADR 0200 の 2026-12-16 の追補・段 R1 と R2）。
// core の読み（--lsp-answers の中）と application の確定の道（--completion-face の中）。通常
// モード: 答える・時間切れ・古さ・誤り・崩れた形・スイッチのオフ・名乗り・待つ間に子が落ちる・
// 打鍵だけの道では送らない。Vim の INSERT: 語が入る前と後に頼む道・頼まない道。替え玉
// ScriptedLanguageServer だけを使い、時計は読まない。
#include "ChooseCompletion.hpp"
#include "CompletionNoteTick.hpp"
#include "CompletionNoteTimer.hpp"
#include "CompletionStep.hpp"
#include "CompletionView.hpp"
#include "Editing.hpp"
#include "EditorDelivery.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InsertText.hpp"
#include "JsonNull.hpp"
#include "JsonParse.hpp"
#include "JsonValue.hpp"
#include "LanguageServerLink.hpp"
#include "LanguageServerTick.hpp"
#include "LspAnswers.hpp"
#include "LspJsonRead.hpp"
#include "MoveCaret.hpp"
#include "OpenCompletion.hpp"
#include "OpenDocument.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "StepCompletion.hpp"
#include "TestSupport.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimRegister.hpp"
#include "VimState.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;

constexpr std::string_view resolve_method = "completionItem/resolve";

// ------------------------------------------------------------------ core の読み

[[nodiscard]] core::JsonValue json(std::string_view text)
{
    auto parsed = core::parse_json(text);
    expect(parsed.has_value(), "the test JSON parses");
    return parsed.has_value() ? std::move(parsed).value() : core::JsonValue{core::JsonNull{}};
}

void verify_resolve_reading()
{
    const auto items = core::lsp_completion_items(
        json(R"([{"label":"a","data":{"k":1}},{"label":"b"},{"label":"c","data":null}])"));
    expect(items.has_value() && items.value().items.at(0).resolve_item != nullptr &&
               items.value().items.at(1).resolve_item == nullptr &&
               items.value().items.at(2).resolve_item != nullptr,
           "an item with a data member keeps its JSON for the resolve and the others do not");
    const auto &kept = items.value().items.at(0).resolve_item;
    expect(kept != nullptr && core::json_object_of(*kept) != nullptr &&
               core::json_text_member(*core::json_object_of(*kept), "label") != nullptr,
           "the kept JSON is the whole item");
    const auto edits = core::lsp_resolved_item(json(
        R"({"label":"a","additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"use x;\n"}]})"));
    expect(edits.has_value() && edits.value().additional_edits.size() == 1U &&
               edits.value().additional_edits.front().new_text == "use x;\n",
           "the resolve answer's additional edits are read by the same reader as the list");
    const auto bare = core::lsp_resolved_item(json(R"({"label":"a"})"));
    const auto broken =
        core::lsp_resolved_item(json(R"({"label":"a","additionalTextEdits":[{"newText":"x"}]})"));
    expect(!core::lsp_resolved_item(json("null")).has_value() && bare.has_value() &&
               bare.value().additional_edits.empty() && broken.has_value() &&
               broken.value().additional_edits.empty() &&
               !core::lsp_resolved_item(json(R"({"additionalTextEdits":[]})")).has_value(),
           "null and an item without a label give no item, no edits and a broken list no edits");
    const auto noted = core::lsp_resolved_item(json(
        R"({"label":"a","detail":"(function) def a() -> None","documentation":{"kind":"markdown","value":"Says *a*."}})"));
    expect(noted.has_value() && noted.value().detail == "(function) def a() -> None" &&
               noted.value().documentation.text == "Says *a*." &&
               noted.value().documentation.markdown,
           "the resolve answer's detail and documentation are read as in the list (#2347)");
}

// ------------------------------------------------------------------ application の確定の道

constexpr std::string_view source_path = "C:\\work\\main.cpp";
constexpr std::string_view clangd_command = R"("C:\LLVM\bin\clangd.exe" --log=error)";
// resolveProvider を名乗る（#2347・名乗らないサーバーには頼まない）。
constexpr std::string_view capabilities_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["."],"resolveProvider":true}}}})";
// resolveProvider を名乗らない（`additionalTextEdits` だけを名乗る client に rust-analyzer
// が返す形）。
constexpr std::string_view unresolving_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["."],"resolveProvider":false}}}})";
constexpr std::string_view completion_method = "textDocument/completion";
constexpr std::size_t shown_lines = 6;

// `data` を持ち、追加の編集の無い候補（flyimport の形）と、`data` の無い候補。
constexpr std::string_view resolvable_items =
    R"([{"label":"fakeresolve","insertText":"fakeresolve","data":{"imports":[{"path":"fake"}]}},{"label":"plain"}])";
// resolve の答え（0 行目の頭に `#include <fake>` の 1 行を足す）。
constexpr std::string_view resolved_item =
    R"({"label":"fakeresolve","insertText":"fakeresolve","data":{"imports":[{"path":"fake"}]},"additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"#include <fake>\n"}]})";

[[nodiscard]] SettingsReading lsp_settings(bool auto_import)
{
    auto settings = core::default_editor_settings();
    settings.lsp = true;
    settings.lsp_commands = {{"cpp", std::string{clangd_command}}};
    settings =
        core::feature_set(std::move(settings), core::EditorFeature::auto_import, auto_import);
    settings = core::feature_set(std::move(settings), core::EditorFeature::quick_suggest, false);
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

void capable(Editing &editing, std::string_view text, bool vim,
             std::string_view capabilities = capabilities_answer)
{
    editing.files().hold_at(std::string(source_path), Bytes{std::string(text)});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    editing.language_server().serve(app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    editing.language_server().serve(app::ServerMessage{std::string{capabilities}});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    static_cast<void>(editing.controller().apply(app::VisibleLines{shown_lines}));
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
    if (vim)
    {
        applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    }
}

void typed(Editing &editing, std::string_view text)
{
    for (const char byte : text)
    {
        static_cast<void>(editing.controller().apply_frame(app::InsertText{std::string(1, byte)}));
    }
}

// x. を打って候補の答えを受ける。
void listed(Editing &editing, std::string_view items = resolvable_items)
{
    typed(editing, "x.");
    auto &server = editing.language_server();
    server.answer(server.requests(completion_method).back(), items);
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
}

void chosen(Editing &editing)
{
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
}

[[nodiscard]] std::string text_of(Editing &editing)
{
    return applied(editing.controller(), app::WorkCompleted{});
}

[[nodiscard]] std::size_t resolves(Editing &editing)
{
    return editing.language_server().requests(resolve_method).size();
}

// 名乗り（D1・E1・#2347）: スイッチ autoimport がオンなら `additionalTextEdits` を名乗り、オフなら
// 名乗らない。選んでいる行の説明の `documentation` はいつも名乗り、`detail` は名乗らない（名乗ると
// 最初の答えから行の右の補足を外すサーバーがある）。
void verify_resolve_offer()
{
    Editing on(lsp_settings(true));
    capable(on, "int main() {}\n", false);
    expect(
        on.language_server().sent().front().find(
            R"("completionItem":{"snippetSupport":true,"documentationFormat":["plaintext"],"resolveSupport":{"properties":["additionalTextEdits","documentation"]}})") !=
            std::string::npos,
        "initialize offers completionItem/resolve for additionalTextEdits and the note");
    Editing off(lsp_settings(false));
    capable(off, "int main() {}\n", false);
    expect(off.language_server().sent().front().find(
               R"("resolveSupport":{"properties":["documentation"]})") != std::string::npos,
           "with the switch off initialize offers the resolve of the note only");
}

// 答える: resolveProvider を名乗らないサーバーにも、`data` を持つ候補の確定で項目の全体を送り、
// 届いた追加の編集を確定と一緒に当てる。undo 1 回で両方が戻る。予算は 1 か所の定数。
void verify_resolve_answered()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    listed(editing);
    editing.language_server().await_result(resolved_item);
    chosen(editing);
    auto &server = editing.language_server();
    const auto sent = server.notifications(resolve_method);
    expect(
        sent.size() == 1U &&
            sent.front().find(
                R"("params":{"label":"fakeresolve","insertText":"fakeresolve","data":{"imports":[{"path":"fake"}]}})") !=
                std::string::npos,
        "the commit sends the whole item, data included, to completionItem/resolve");
    expect(server.awaits() == server.requests(resolve_method) &&
               server.budgets().front() == app::completion_resolve_budget,
           "the controller waits for that request with the one budget");
    expect(text_of(editing) == "#include <fake>|int main() {}|x.fakeresolve" &&
               !editing.controller().frame().command_message.has_value(),
           "the resolved import goes in with the commit and nothing is said");
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
    expect(text_of(editing) == "int main() {}|x.", "one undo takes back the word and the import");
    expect(server.cancelled().empty(), "an answered resolve is not cancelled");
    listed(editing);
    editing.language_server().await_result(resolved_item);
    chosen(editing);
    expect(resolves(editing) == 2U, "the next commit asks again (the answered one left the list)");
}

// 時間切れ: 本体だけを入れ、取り消しを送る（知らせなし）。遅れた答えが届くまでその席では頼まず、
// 届いたら（取り消しの答えでも）また頼む。
void verify_resolve_timed_out()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    listed(editing);
    chosen(editing);
    auto &server = editing.language_server();
    expect(text_of(editing) == "int main() {}|x.fakeresolve" &&
               !editing.controller().frame().command_message.has_value(),
           "a resolve that times out commits the word only and says nothing");
    expect(server.cancelled() == server.requests(resolve_method),
           "the timed out resolve is cancelled");
    typed(editing, " ");
    listed(editing);
    chosen(editing);
    expect(resolves(editing) == 1U && server.awaits().size() == 1U &&
               text_of(editing) == "int main() {}|x.fakeresolve x.fakeresolve",
           "while the late answer is due the next commit does not wait again");
    server.serve(app::ServerMessage{R"({"jsonrpc":"2.0","id":)" +
                                    std::to_string(server.requests(resolve_method).front()) +
                                    R"(,"error":{"code":-32800,"message":"canceled"}})"});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    typed(editing, " ");
    listed(editing);
    server.await_result(resolved_item);
    chosen(editing);
    expect(resolves(editing) == 2U &&
               text_of(editing) ==
                   "#include <fake>|int main() {}|x.fakeresolve x.fakeresolve x.fakeresolve",
           "after the late (cancelled) answer the commit asks and waits again");
}

// 古さ: 時間切れの resolve に答えが来なくても、古さ（LanguageServerTick の 2 回）で答えを待つ列から
// 外れ、次の確定からまた頼む（頼まない期間が終わる・#2312 のレビューの試験の穴）。
void verify_resolve_aged()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    listed(editing);
    chosen(editing);
    auto &server = editing.language_server();
    static_cast<void>(editing.controller().apply_frame(app::LanguageServerTick{}));
    typed(editing, " ");
    listed(editing);
    chosen(editing);
    expect(resolves(editing) == 1U && server.awaits().size() == 1U,
           "one tick is not yet old enough and the next commit does not ask");
    static_cast<void>(editing.controller().apply_frame(app::LanguageServerTick{}));
    typed(editing, " ");
    listed(editing);
    server.await_result(resolved_item);
    chosen(editing);
    expect(resolves(editing) == 2U && server.awaits().size() == 2U &&
               text_of(editing) ==
                   "#include <fake>|int main() {}|x.fakeresolve x.fakeresolve x.fakeresolve",
           "after the second tick the unanswered resolve is dropped and the commit asks again");
}

// 誤りの答え・崩れた形・子が待つ間に終わる: 本体だけ（知らせなし）。誤りと終わりは取り消さない。
void verify_resolve_refused()
{
    Editing error(lsp_settings(true));
    capable(error, "int main() {}\n", false);
    listed(error);
    error.language_server().await_error();
    chosen(error);
    expect(text_of(error) == "int main() {}|x.fakeresolve" &&
               !error.controller().frame().command_message.has_value() &&
               error.language_server().cancelled().empty(),
           "an error answer commits the word only, says nothing and cancels nothing");

    Editing broken(lsp_settings(true));
    capable(broken, "int main() {}\n", false);
    listed(broken);
    broken.language_server().await_result(
        R"({"label":"fakeresolve","additionalTextEdits":[{"newText":"#include <fake>\n"}]})");
    chosen(broken);
    expect(text_of(broken) == "int main() {}|x.fakeresolve",
           "a broken additionalTextEdits answer commits the word only");

    Editing overlapping(lsp_settings(true));
    capable(overlapping, "int main() {}\n", false);
    listed(overlapping);
    overlapping.language_server().await_result(
        R"({"label":"fakeresolve","additionalTextEdits":[{"range":{"start":{"line":9,"character":0},"end":{"line":9,"character":0}},"newText":"far"}]})");
    chosen(overlapping);
    expect(text_of(overlapping) == "int main() {}|x.fakeresolve",
           "a resolved edit against the rules (outside the document) is dropped as in #2266");

    Editing ended(lsp_settings(true));
    capable(ended, "int main() {}\n", false);
    listed(ended);
    ended.language_server().await_ended();
    chosen(ended);
    expect(text_of(ended) == "int main() {}|x.fakeresolve" &&
               ended.language_server().cancelled().empty(),
           "a child that ends while waiting commits the word only and is not sent a cancel");
}

// 頼まない道: スイッチのオフ・`data` の無い候補・追加の編集をもう持つ候補・打鍵だけ（面を開いて
// 絞る）。
void verify_resolve_not_asked()
{
    Editing off(lsp_settings(false));
    capable(off, "int main() {}\n", false);
    listed(off);
    chosen(off);
    expect(resolves(off) == 0U && off.language_server().awaits().empty() &&
               text_of(off) == "int main() {}|x.fakeresolve",
           "with the switch off the commit does not ask and commits the word");

    Editing typing(lsp_settings(true));
    capable(typing, "int main() {}\n", false);
    listed(typing);
    typed(typing, "fake");
    expect(resolves(typing) == 0U && typing.language_server().awaits().empty(),
           "typing with the list open sends no resolve");

    Editing plain(lsp_settings(true));
    capable(plain, "int main() {}\n", false);
    listed(plain);
    typed(plain, "pl");
    chosen(plain);
    expect(resolves(plain) == 0U && text_of(plain) == "int main() {}|x.plain",
           "an item without data commits without a resolve");

    Editing held(lsp_settings(true));
    capable(held, "int main() {}\n", false);
    listed(held, std::string("[") + std::string(resolved_item) + "]");
    chosen(held);
    expect(resolves(held) == 0U && text_of(held) == "#include <fake>|int main() {}|x.fakeresolve",
           "an item that already has additional edits commits them without a resolve");
}

// ------------------------------------------------------------------ Vim の INSERT（段 R2）

void pressed(Editing &editing, std::string_view keys)
{
    for (const core::VimKey &key : vim_keys_of(keys))
    {
        static_cast<void>(editing.controller().apply_frame(app::VimKeyPress{key}));
    }
}

[[nodiscard]] std::string body_of(Editing &editing)
{
    return vim_body(editing.controller().frame());
}

// Vim の INSERT で x. を打ち（打鍵で面が開く）、候補の答えを受ける。
void vim_listed(Editing &editing, std::string_view keys = "ox.",
                std::string_view items = resolvable_items)
{
    pressed(editing, keys);
    auto &server = editing.language_server();
    server.answer(server.requests(completion_method).back(), items);
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
}

// resolve の要求より前に、確定の語の入った本文の didChange を送ったか（送った本文の順で読む）。
[[nodiscard]] bool word_sent_before_resolve(Editing &editing)
{
    bool word = false;
    for (const std::string &body : editing.language_server().sent())
    {
        if (body.find(resolve_method) != std::string::npos)
        {
            return word;
        }
        word = word || (body.find("textDocument/didChange") != std::string::npos &&
                        body.find("fakeresolve") != std::string::npos);
    }
    return word;
}

// resolve の答え（追加の編集 1 つ・edit は LSP の TextEdit の JSON）。
[[nodiscard]] std::string resolved_with(std::string_view edit)
{
    return R"({"label":"fakeresolve","insertText":"fakeresolve","data":{"imports":[{"path":"fake"}]},"additionalTextEdits":[)" +
           std::string{edit} + "]}";
}

// 語が本文に入る前に頼む道: 打鍵で開いた面の Tab（choose_auto_vim_row）と行のクリック。届いた
// import を確定と一緒に当て、INSERT のまま。Esc の後の u 1 回で両方戻る。
void verify_vim_resolve_before_word()
{
    Editing tabbed(lsp_settings(true));
    capable(tabbed, "int main() {}\n", true);
    vim_listed(tabbed);
    tabbed.language_server().await_result(resolved_item);
    pressed(tabbed, "<Tab>");
    auto &server = tabbed.language_server();
    expect(resolves(tabbed) == 1U && server.awaits() == server.requests(resolve_method) &&
               server.budgets().front() == app::completion_resolve_budget,
           "the Vim Tab on the list opened by typing asks with the one budget");
    expect(!word_sent_before_resolve(tabbed),
           "the Tab asks before the engine puts the word in the text");
    expect(body_of(tabbed) == "#include <fake>\nint main() {}\nx.fakeresolve\n" &&
               tabbed.controller().vim_state().mode == core::VimMode::insert &&
               !tabbed.controller().frame().command_message.has_value(),
           "the resolved import goes in with the word, INSERT goes on and nothing is said");
    pressed(tabbed, "<Esc>u");
    expect(body_of(tabbed) == "int main() {}\n", "one u after Esc takes back the word and import");

    Editing clicked(lsp_settings(true));
    capable(clicked, "int main() {}\n", true);
    vim_listed(clicked);
    clicked.language_server().await_result(resolved_item);
    static_cast<void>(clicked.controller().apply_frame(app::ChooseCompletion{0}));
    expect(resolves(clicked) == 1U && !word_sent_before_resolve(clicked) &&
               body_of(clicked) == "#include <fake>\nint main() {}\nx.fakeresolve\n",
           "a click on the row asks before the word goes in and applies the import");

    Editing timed_out(lsp_settings(true));
    capable(timed_out, "int main() {}\n", true);
    vim_listed(timed_out);
    pressed(timed_out, "<Tab>");
    expect(body_of(timed_out) == "int main() {}\nx.fakeresolve\n" &&
               timed_out.language_server().cancelled() ==
                   timed_out.language_server().requests(resolve_method) &&
               !timed_out.controller().frame().command_message.has_value(),
           "a Vim resolve that times out commits the word only, cancels and says nothing");
}

// 語がもう本文に入っている道（Ctrl-n の歩の後の Ctrl-y・Enter・行のクリック）: 頼む前に語の入った
// 本文の didChange を送るので、届く編集の位置は今の本文の位置。語の頭より前（同じ行）の編集は
// その位置に当たり、本体より後ろに掛かる編集は Vim の INSERT では当てない（本体だけ）。
void verify_vim_resolve_after_word()
{
    Editing control_y(lsp_settings(true));
    capable(control_y, "int main() {}\n", true);
    vim_listed(control_y, "oab x.");
    pressed(control_y, "<C-n>");
    control_y.language_server().await_result(resolved_with(
        R"({"range":{"start":{"line":1,"character":0},"end":{"line":1,"character":0}},"newText":"// "})"));
    pressed(control_y, "<C-y>");
    expect(resolves(control_y) == 1U && word_sent_before_resolve(control_y),
           "Ctrl-y asks after the text with the word has gone to the server");
    expect(body_of(control_y) == "int main() {}\n// ab x.fakeresolve\n" &&
               control_y.controller().vim_state().mode == core::VimMode::insert,
           "an edit before the word on the same line lands where the current text has it");
    pressed(control_y, "<Esc>u");
    expect(body_of(control_y) == "int main() {}\n", "one u after Esc takes both back");

    Editing entered(lsp_settings(true));
    capable(entered, "int main() {}\n", true);
    vim_listed(entered);
    pressed(entered, "<C-n>");
    entered.language_server().await_result(resolved_item);
    pressed(entered, "<CR>");
    expect(resolves(entered) == 1U && word_sent_before_resolve(entered) &&
               body_of(entered) == "#include <fake>\nint main() {}\nx.fakeresolve\n" &&
               entered.controller().vim_state().mode == core::VimMode::insert,
           "Enter on the chosen word asks after it went in and applies the import");

    Editing clicked(lsp_settings(true));
    capable(clicked, "int main() {}\n", true);
    vim_listed(clicked);
    pressed(clicked, "<C-n>");
    clicked.language_server().await_result(resolved_item);
    static_cast<void>(clicked.controller().apply_frame(app::ChooseCompletion{0}));
    expect(resolves(clicked) == 1U &&
               body_of(clicked) == "#include <fake>\nint main() {}\nx.fakeresolve\n",
           "a click on the engine list applies the import");

    Editing after(lsp_settings(true));
    capable(after, "int main() {}\n", true);
    vim_listed(after);
    pressed(after, "<C-n>");
    after.language_server().await_result(resolved_with(
        R"({"range":{"start":{"line":1,"character":13},"end":{"line":1,"character":13}},"newText":";"})"));
    pressed(after, "<C-y>");
    expect(body_of(after) == "int main() {}\nx.fakeresolve\n",
           "an edit after the word is not applied in the Vim INSERT (the word only)");
}

// 頼まない・当てない道（#2266 の限界のまま）: Ctrl-n の暗の確定・矩形の INSERT・`@a` の再生・
// `.`。録画は打った鍵だけで、録画中に届いた字を消す編集は当てない。
void verify_vim_resolve_not_asked()
{
    Editing implicit(lsp_settings(true));
    capable(implicit, "int main() {}\n", true);
    vim_listed(implicit);
    pressed(implicit, "<C-n>;");
    expect(resolves(implicit) == 0U && body_of(implicit) == "int main() {}\nx.fakeresolve;\n",
           "the implicit Ctrl-n commit (typing on) does not ask");

    Editing block(lsp_settings(true));
    capable(block, "int main() {}\nab\ncd", true);
    pressed(block, "ggj<C-v>jIx.");
    auto &block_server = block.language_server();
    block_server.answer(block_server.requests(completion_method).back(), resolvable_items);
    static_cast<void>(block.controller().apply_frame(app::WorkCompleted{}));
    pressed(block, "<Tab><Esc>");
    expect(resolves(block) == 0U && block_server.awaits().empty() &&
               body_of(block) == "int main() {}\nx.fakeresolveab\nx.fakeresolvecd",
           "a block INSERT does not ask and Esc copies the word");

    Editing recording(lsp_settings(true));
    capable(recording, "int main() {}\n", true);
    vim_listed(recording, "qaox.");
    recording.language_server().await_result(resolved_item);
    pressed(recording, "<Tab><Esc>q");
    expect(resolves(recording) == 1U &&
               body_of(recording) == "#include <fake>\nint main() {}\nx.fakeresolve\n",
           "the import goes in while recording");
    const core::VimState &vim = recording.controller().vim_state();
    expect(vim.registers.registers.at(core::vim_register_index(U'a').value_or(0)).value().text ==
               "ox.fakeresolve\x1b",
           "the macro holds the typed word only");
    pressed(recording, "@a.");
    expect(resolves(recording) == 1U && recording.language_server().awaits().size() == 1U &&
               body_of(recording) ==
                   "#include <fake>\nint main() {}\nx.fakeresolve\nx.fakeresolve\nx.fakeresolve\n",
           "the replay and the repeat neither ask nor wait");

    Editing removing(lsp_settings(true));
    capable(removing, "int main() {}\n", true);
    vim_listed(removing, "qaox.");
    removing.language_server().await_result(resolved_with(
        R"({"range":{"start":{"line":1,"character":0},"end":{"line":1,"character":2}},"newText":""})"));
    pressed(removing, "<Tab><Esc>q");
    expect(resolves(removing) == 1U && body_of(removing) == "int main() {}\nx.fakeresolve\n",
           "while recording a resolved edit that deletes text is not applied");
}
// #2315 のレビューの試験の穴: Vim でスイッチがオフなら頼まない・Ctrl-o を挟んだ後の undo・回数つき
// の INSERT（3i）・スニペットの場所を持つ候補。
void verify_vim_resolve_more()
{
    Editing off(lsp_settings(false));
    capable(off, "int main() {}\n", true);
    vim_listed(off);
    pressed(off, "<Tab>");
    expect(resolves(off) == 0U && off.language_server().awaits().empty() &&
               body_of(off) == "int main() {}\nx.fakeresolve\n",
           "with the switch off the Vim commit does not ask and commits the word");

    Editing control_o(lsp_settings(true));
    capable(control_o, "int main() {}\n", true);
    vim_listed(control_o);
    control_o.language_server().await_result(resolved_item);
    pressed(control_o, "<Tab><C-o>0y<Esc>");
    expect(body_of(control_o) == "#include <fake>\nint main() {}\nyx.fakeresolve\n",
           "Ctrl-o and more typing after the commit keep the import");
    pressed(control_o, "u");
    expect(body_of(control_o) == "#include <fake>\nint main() {}\nx.fakeresolve\n",
           "the first u takes back the typing after Ctrl-o only");
    pressed(control_o, "u");
    expect(body_of(control_o) == "int main() {}\n",
           "the next u takes back the word and the import together");

    Editing counted(lsp_settings(true));
    capable(counted, "int main() {}\n", true);
    vim_listed(counted, "3ix.");
    counted.language_server().await_result(resolved_item);
    pressed(counted, "<Tab><Esc>");
    expect(resolves(counted) == 1U &&
               body_of(counted) ==
                   "#include <fake>\nint main() {x.fakeresolvex.fakeresolvex.fakeresolve}\n",
           "3i asks once, the import goes in once and Esc repeats the typed word");
    pressed(counted, "u");
    expect(body_of(counted) == "int main() {}\n", "one u takes back the whole 3i with the import");

    Editing snippet(lsp_settings(true));
    capable(snippet, "int main() {}\n", true);
    pressed(snippet, "ox.");
    auto &server = snippet.language_server();
    server.answer(
        server.requests(completion_method).back(),
        R"j([{"label":"foo","insertTextFormat":2,"insertText":"foo(${1:a})","data":{"k":1}}])j");
    static_cast<void>(snippet.controller().apply_frame(app::WorkCompleted{}));
    server.await_result(
        R"j({"label":"foo","insertTextFormat":2,"insertText":"foo(${1:a})","data":{"k":1},"additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"#include <fake>\n"}]})j");
    pressed(snippet, "<Tab>");
    expect(resolves(snippet) == 1U &&
               body_of(snippet) == "#include <fake>\nint main() {}\nx.foo(a)\n" &&
               snippet.controller().snippet_active(),
           "a snippet item asks, the import goes in and the field is chosen");
}

// ------------------------------------------------------------------ 選んでいる行の説明（#2347）

// `data` を持ち説明の無い候補 2 つと、`data` の無い候補。
constexpr std::string_view noted_items =
    R"([{"label":"fakeresolve","insertText":"fakeresolve","data":{"imports":[{"path":"fake"}]}},{"label":"other","insertText":"other","data":{"k":2}},{"label":"plain"}])";
// 説明の resolve の答え（`detail` と `documentation`）。with_edit なら追加の編集も持つ。
[[nodiscard]] std::string described(std::string_view documentation, bool with_edit)
{
    std::string answer =
        R"j({"label":"fakeresolve","insertText":"fakeresolve","data":{"imports":[{"path":"fake"}]},"detail":"fake()","documentation":")j" +
        std::string{documentation} + "\"";
    if (with_edit)
    {
        answer +=
            R"(,"additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"#include <fake>\n"}])";
    }
    return answer + "}";
}

[[nodiscard]] app::EditorDelivery stepped(Editing &editing,
                                          app::CompletionStep step = app::CompletionStep::next)
{
    return editing.controller().apply(app::StepCompletion{step});
}

[[nodiscard]] bool settling(const app::EditorDelivery &delivery)
{
    return delivery.completion_note_timer == std::optional{app::CompletionNoteTimer::start};
}

void settled(Editing &editing)
{
    static_cast<void>(editing.controller().apply_frame(app::CompletionNoteTick{}));
}

void served(Editing &editing, std::string_view body)
{
    editing.language_server().serve(app::ServerMessage{std::string{body}});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
}

[[nodiscard]] std::string answer_body(std::int64_t id, std::string_view result)
{
    return R"({"jsonrpc":"2.0","id":)" + std::to_string(id) + R"(,"result":)" +
           std::string{result} + "}";
}

[[nodiscard]] std::string error_body(std::int64_t id)
{
    return R"({"jsonrpc":"2.0","id":)" + std::to_string(id) +
           R"(,"error":{"code":-32601,"message":"Unhandled method completionItem/resolve"}})";
}

[[nodiscard]] app::CompletionView face(Editing &editing)
{
    const auto frame = editing.controller().frame();
    return frame.completion.has_value() ? frame.completion.value() : app::CompletionView{};
}

[[nodiscard]] std::int64_t last_resolve(Editing &editing)
{
    const auto ids = editing.language_server().requests(resolve_method);
    return ids.empty() ? -1 : ids.back();
}

// 落ち着くまで頼まない: 選びを動かすたびに待ちを張り直させ、送らない（打鍵も矢印も頼みを待た
// ない）。合図でその行だけを頼み、飛んでいる間の合図は送らない。答えは説明の欄だけを替え、同じ行
// は 2 度頼まない。`data` の無い行は待ちを張らない。スイッチ autoimport がオフでも頼む。
void verify_note_settles()
{
    Editing editing(lsp_settings(false));
    capable(editing, "int main() {}\n", false);
    listed(editing, noted_items);
    expect(resolves(editing) == 0U, "a face with no chosen row asks nothing");
    const auto first = stepped(editing);
    const auto second = stepped(editing);
    const auto back = stepped(editing, app::CompletionStep::previous);
    expect(settling(first) && settling(second) && settling(back) && resolves(editing) == 0U &&
               editing.language_server().awaits().empty(),
           "each move re-arms the wait and nothing is asked or awaited while the row moves");
    settled(editing);
    const auto sent = editing.language_server().notifications(resolve_method);
    expect(sent.size() == 1U &&
               sent.front().find(R"("params":{"label":"fakeresolve")") != std::string::npos,
           "once the row settles only the chosen row is asked");
    settled(editing);
    expect(resolves(editing) == 1U, "a tick while the row's resolve flies sends no second one");
    served(editing, answer_body(last_resolve(editing), described("Fakes it.", false)));
    const auto shown = face(editing);
    expect(shown.note != nullptr && shown.note->documentation == "Fakes it." &&
               shown.note->signature == "fake()" && shown.selected == 0U &&
               shown.rows.size() == 3U && !shown.detailed && shown.rows.at(0).detail.empty() &&
               !editing.controller().frame().command_message.has_value(),
           "the answer fills the note and moves neither the row, the face nor its width");
    const auto other = stepped(editing);
    const auto plain = stepped(editing);
    const auto answered = stepped(editing, app::CompletionStep::next);
    expect(settling(other) && !settling(plain) && !settling(answered) &&
               face(editing).selected == 0U,
           "a row without data or with its answer does not arm the wait");
    settled(editing);
    expect(resolves(editing) == 1U && face(editing).note != nullptr,
           "the answered row is not asked again and keeps its note");
    typed(editing, "f");
    const auto narrowed = face(editing);
    expect(narrowed.rows.size() == 1U && narrowed.rows.at(0).detail.empty() && !narrowed.detailed,
           "a key after the answer does not widen the face with the answer's detail");
}

// 取り消し・古い答え: 選びが動いたら飛んでいる頼みを取り消し、後から届いた答えは捨てる。
void verify_note_cancelled()
{
    Editing editing(lsp_settings(false));
    capable(editing, "int main() {}\n", false);
    listed(editing, noted_items);
    static_cast<void>(stepped(editing));
    settled(editing);
    const std::int64_t first = last_resolve(editing);
    const auto moved = stepped(editing);
    expect(settling(moved) &&
               editing.language_server().cancelled() == std::vector<std::int64_t>{first},
           "moving off the asked row cancels its resolve and re-arms the wait");
    settled(editing);
    expect(resolves(editing) == 2U && last_resolve(editing) != first,
           "the new row is asked once it settles");
    served(editing, answer_body(first, described("Old.", false)));
    const auto returned = stepped(editing, app::CompletionStep::previous);
    expect(settling(returned) && face(editing).note == nullptr,
           "the late answer of the cancelled resolve is dropped and the row is still wanted");
}

// 確定: 答えが在ればそれを使い、同じ行の頼みが飛んでいればそれを同じ予算で待つ（新しく頼まない）。
// 違う行の頼みは取り消して確定の行を頼む。待ちが時間切れなら確定の時の resolve と同じに数える。
void verify_note_commit()
{
    Editing held(lsp_settings(true));
    capable(held, "int main() {}\n", false);
    listed(held, noted_items);
    static_cast<void>(stepped(held));
    settled(held);
    served(held, answer_body(last_resolve(held), described("Fakes it.", true)));
    chosen(held);
    expect(resolves(held) == 1U && held.language_server().awaits().empty() &&
               text_of(held) == "#include <fake>|int main() {}|x.fakeresolve",
           "a commit after the answer uses its additional edits and asks nothing");

    Editing flying(lsp_settings(true));
    capable(flying, "int main() {}\n", false);
    listed(flying, noted_items);
    static_cast<void>(stepped(flying));
    settled(flying);
    const std::int64_t asked = last_resolve(flying);
    flying.language_server().await_result(described("Fakes it.", true));
    chosen(flying);
    expect(resolves(flying) == 1U &&
               flying.language_server().awaits() == std::vector<std::int64_t>{asked} &&
               flying.language_server().budgets().front() == app::completion_resolve_budget &&
               flying.language_server().cancelled().empty() &&
               text_of(flying) == "#include <fake>|int main() {}|x.fakeresolve",
           "a commit on the row whose resolve flies waits for it with the one budget");

    Editing elsewhere(lsp_settings(true));
    capable(elsewhere, "int main() {}\n", false);
    listed(elsewhere, noted_items);
    static_cast<void>(stepped(elsewhere));
    static_cast<void>(stepped(elsewhere));
    settled(elsewhere);
    const std::int64_t other = last_resolve(elsewhere);
    elsewhere.language_server().await_result(resolved_item);
    static_cast<void>(elsewhere.controller().apply_frame(app::ChooseCompletion{0}));
    expect(resolves(elsewhere) == 2U &&
               elsewhere.language_server().cancelled() == std::vector<std::int64_t>{other} &&
               text_of(elsewhere) == "#include <fake>|int main() {}|x.fakeresolve",
           "a commit on another row cancels the flying resolve and asks for its own row");

    Editing late(lsp_settings(true));
    capable(late, "int main() {}\n", false);
    listed(late, noted_items);
    static_cast<void>(stepped(late));
    settled(late);
    const std::int64_t due = last_resolve(late);
    chosen(late);
    typed(late, " ");
    listed(late, noted_items);
    chosen(late);
    expect(late.language_server().cancelled() == std::vector<std::int64_t>{due} &&
               resolves(late) == 1U && late.language_server().awaits().size() == 1U &&
               text_of(late) == "int main() {}|x.fakeresolve x.fakeresolve",
           "a timed out wait on the flying resolve is cancelled and counts as overdue");
}

// 失敗・resolve を持たないサーバー（誤りの答え）:
// 黙って何もしない。その行の説明は面が開いている間に
// 頼み直さない。確定は今までどおり頼む（説明の頼みが取り消された行も）。
void verify_note_refused()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    listed(editing, noted_items);
    static_cast<void>(stepped(editing));
    settled(editing);
    served(editing, error_body(last_resolve(editing)));
    expect(face(editing).note == nullptr &&
               !editing.controller().frame().command_message.has_value(),
           "an error answer shows no note and says nothing");
    static_cast<void>(stepped(editing));
    const auto returned = stepped(editing, app::CompletionStep::previous);
    settled(editing);
    expect(!settling(returned) && resolves(editing) == 1U,
           "the failed row is not asked again while the face is open");
    editing.language_server().await_result(resolved_item);
    chosen(editing);
    expect(resolves(editing) == 2U && editing.language_server().awaits().size() == 1U &&
               text_of(editing) == "#include <fake>|int main() {}|x.fakeresolve",
           "the commit of the failed row still asks and applies the import");

    Editing cancelled(lsp_settings(true));
    capable(cancelled, "int main() {}\n", false);
    listed(cancelled, noted_items);
    static_cast<void>(stepped(cancelled));
    settled(cancelled);
    static_cast<void>(stepped(cancelled));
    static_cast<void>(stepped(cancelled, app::CompletionStep::previous));
    cancelled.language_server().await_result(resolved_item);
    chosen(cancelled);
    expect(cancelled.language_server().cancelled().size() == 1U && resolves(cancelled) == 2U &&
               text_of(cancelled) == "#include <fake>|int main() {}|x.fakeresolve",
           "the commit of a row whose note resolve was cancelled asks and applies the import");
}

// 列の世代: 面の答えが新しくなって候補の列を作り直したら、前の列の候補に頼んだ答えは新しい列に
// 足さず、新しい列の行をまた待つ。
void verify_note_generation()
{
    Editing editing(lsp_settings(false));
    capable(editing, "int main() {}\n", false);
    typed(editing, "fa");
    static_cast<void>(editing.controller().apply_frame(app::OpenCompletion{}));
    auto &server = editing.language_server();
    const std::string incomplete =
        R"({"isIncomplete":true,"items":)" + std::string{noted_items} + "}";
    server.answer(server.requests(completion_method).back(), incomplete);
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    settled(editing);
    const std::int64_t old = last_resolve(editing);
    typed(editing, "k");
    expect(server.cancelled() == std::vector<std::int64_t>{old},
           "asking for a new list cancels the flying note resolve");
    settled(editing);
    expect(resolves(editing) == 1U, "no note is asked while the list request flies");
    server.answer(server.requests(completion_method).back(), incomplete);
    server.answer(old, described("Old.", false));
    const auto renewed = editing.controller().apply(app::WorkCompleted{});
    expect(settling(renewed) && face(editing).note == nullptr,
           "the answer for the earlier list does not land on the new list and its row waits again");
    settled(editing);
    expect(resolves(editing) == 2U, "the new list's row is asked once it settles");
}

// resolveProvider を名乗らないサーバー: 説明も確定も頼まない（1 本の判断・#2347）。
void verify_note_unresolving()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false, unresolving_answer);
    listed(editing, noted_items);
    static_cast<void>(stepped(editing));
    settled(editing);
    expect(resolves(editing) == 0U, "a server without resolveProvider is not asked for the note");
    chosen(editing);
    expect(resolves(editing) == 0U && editing.language_server().awaits().empty() &&
               text_of(editing) == "int main() {}|x.fakeresolve",
           "nor for the commit, which puts the word only");
}

// Vim の engine の面: Ctrl-n 2 回で選んだ行を頼み、その答えの追加の編集は確定で使わない（語は既に
// 本文にあり、確定までに本文が動く）。確定の resolve がもう一度頼み、import は 1 回だけ入る。
void verify_note_engine_face()
{
    constexpr std::string_view other_items =
        R"([{"label":"fakeresolve","insertText":"fakeresolve","data":{"imports":[{"path":"fake"}]}},{"label":"other","insertText":"other","data":{"k":2}}])";
    const auto other_with = [](std::string_view header)
    {
        return R"j({"label":"other","insertText":"other","data":{"k":2},"documentation":"Other.","additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":")j" +
               std::string{header} + R"(\n"}]})";
    };
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", true);
    vim_listed(editing, "ox.", other_items);
    pressed(editing, "<C-n><C-n>");
    settled(editing);
    const auto sent = editing.language_server().notifications(resolve_method);
    expect(resolves(editing) == 1U && sent.size() == 1U &&
               sent.front().find(R"("label":"other")") != std::string::npos,
           "Ctrl-n twice and a settled tick ask for the second row only");
    served(editing, answer_body(last_resolve(editing), other_with("#include <stale>")));
    editing.language_server().await_result(other_with("#include <other>"));
    pressed(editing, "<C-y>");
    expect(resolves(editing) == 2U &&
               body_of(editing) == "#include <other>\nint main() {}\nx.other\n",
           "the commit asks again and puts the import in once, not the note answer's edits");
}

// 面が閉じた後: 閉じると飛んでいる説明の resolve を取り消し、後から届いた答えは何もしない。
void verify_note_closed()
{
    Editing editing(lsp_settings(false));
    capable(editing, "int main() {}\n", false);
    listed(editing, noted_items);
    static_cast<void>(stepped(editing));
    settled(editing);
    const std::int64_t asked = last_resolve(editing);
    static_cast<void>(editing.controller().apply_frame(app::CloseCompletion{}));
    expect(editing.language_server().cancelled() == std::vector<std::int64_t>{asked},
           "closing the face cancels the flying note resolve");
    served(editing, answer_body(asked, described("Late.", false)));
    expect(!editing.controller().frame().completion.has_value() &&
               !editing.controller().frame().command_message.has_value(),
           "an answer after the face closed shows nothing and says nothing");
}

// 待ちの頼みは意図ごとの値: 選びを動かした意図が張った start は、次の意図（選びを動かさない）の
// 配達には載らない（入口で空にする）。
void verify_note_timer_cleared()
{
    Editing editing(lsp_settings(false));
    capable(editing, "int main() {}\n", false);
    listed(editing, noted_items);
    const auto moved = stepped(editing);
    const auto next = editing.controller().apply(app::WorkCompleted{});
    expect(settling(moved) && !next.completion_note_timer.has_value(),
           "the wait asked by one intent is not repeated by the next intent's delivery");
}

// 言語サーバーがオフ: 本文の語だけの面は待ちを張らず、何も送らない。
void verify_note_without_server()
{
    auto settings = core::default_editor_settings();
    settings.lsp = false;
    Editing editing(SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}});
    editing.files().hold_at(std::string(source_path), Bytes{std::string("gustav\n")});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
    typed(editing, "gu");
    const auto opened = editing.controller().apply(app::OpenCompletion{});
    expect(face(editing).rows.size() == 1U && !opened.completion_note_timer.has_value() &&
               editing.language_server().sent().empty(),
           "with the language server off a face of buffer words arms nothing");
}
} // namespace

void verify_completion_resolve_reading()
{
    verify_resolve_reading();
}

void verify_completion_resolve()
{
    verify_resolve_offer();
    verify_resolve_answered();
    verify_resolve_timed_out();
    verify_resolve_aged();
    verify_resolve_refused();
    verify_resolve_not_asked();
    verify_vim_resolve_before_word();
    verify_vim_resolve_after_word();
    verify_vim_resolve_not_asked();
    verify_vim_resolve_more();
    verify_note_settles();
    verify_note_cancelled();
    verify_note_commit();
    verify_note_refused();
    verify_note_generation();
    verify_note_without_server();
    verify_note_unresolving();
    verify_note_engine_face();
    verify_note_closed();
    verify_note_timer_cleared();
}
} // namespace nenenib::tests
