// 補完の確定の `completionItem/resolve`（#2270・ADR 0200 の 2026-12-16 の追補・段 R1）。core の
// 読み（--lsp-answers の中: `data` を持つ項目の JSON・resolve の答えの追加の編集）と、application
// の通常モードの確定の道（--completion-face の中: 答える・時間切れ・誤り・崩れた形・スイッチの
// オフ・名乗り・待つ間に子が落ちる・打鍵だけの道では送らない・Vim の INSERT では送らない）。替え玉
// ScriptedLanguageServer だけを使い、時計は読まない。
#include "ChooseCompletion.hpp"
#include "Editing.hpp"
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
#include "OpenDocument.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "TestSupport.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <cstddef>
#include <cstdint>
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
    const auto edits = core::lsp_resolved_additional_edits(json(
        R"({"label":"a","additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"use x;\n"}]})"));
    expect(edits.size() == 1U && edits.front().new_text == "use x;\n",
           "the resolve answer's additional edits are read by the same reader as the list");
    expect(core::lsp_resolved_additional_edits(json("null")).empty() &&
               core::lsp_resolved_additional_edits(json(R"({"label":"a"})")).empty() &&
               core::lsp_resolved_additional_edits(
                   json(R"({"label":"a","additionalTextEdits":[{"newText":"x"}]})"))
                   .empty() &&
               core::lsp_resolved_additional_edits(json(R"({"additionalTextEdits":[]})")).empty(),
           "null, no edits, a broken list and an item without a label give no edits");
}

// ------------------------------------------------------------------ application の確定の道

constexpr std::string_view source_path = "C:\\work\\main.cpp";
constexpr std::string_view clangd_command = R"("C:\LLVM\bin\clangd.exe" --log=error)";
// resolveProvider を名乗らない（rust-analyzer が `additionalTextEdits` だけの client に返す形）。
constexpr std::string_view capabilities_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["."]}}}})";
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

void capable(Editing &editing, std::string_view text, bool vim)
{
    editing.files().hold_at(std::string(source_path), Bytes{std::string(text)});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    editing.language_server().serve(app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    editing.language_server().serve(app::ServerMessage{std::string{capabilities_answer}});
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

// 名乗り（D1・E1）: スイッチ autoimport がオンなら `additionalTextEdits` だけを名乗り、オフなら
// 名乗らない。
void verify_resolve_offer()
{
    Editing on(lsp_settings(true));
    capable(on, "int main() {}\n", false);
    expect(
        on.language_server().sent().front().find(
            R"("completionItem":{"snippetSupport":true,"documentationFormat":["plaintext"],"resolveSupport":{"properties":["additionalTextEdits"]}})") !=
            std::string::npos,
        "initialize offers completionItem/resolve for additionalTextEdits only");
    Editing off(lsp_settings(false));
    capable(off, "int main() {}\n", false);
    expect(off.language_server().sent().front().find("resolveSupport\":{\"properties\":[\"addit") ==
               std::string::npos,
           "with the switch off initialize does not offer completionItem/resolve");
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
// 絞る）・Vim の INSERT の確定（段 R2 まで本体だけ）。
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

    Editing vim(lsp_settings(true));
    capable(vim, "int main() {}\n", true);
    for (const core::VimKey &key : vim_keys_of("ox."))
    {
        static_cast<void>(vim.controller().apply_frame(app::VimKeyPress{key}));
    }
    auto &server = vim.language_server();
    server.answer(server.requests(completion_method).back(), resolvable_items);
    static_cast<void>(vim.controller().apply_frame(app::WorkCompleted{}));
    for (const core::VimKey &key : vim_keys_of("<Tab>"))
    {
        static_cast<void>(vim.controller().apply_frame(app::VimKeyPress{key}));
    }
    expect(resolves(vim) == 0U &&
               vim_body(vim.controller().frame()) == "int main() {}\nx.fakeresolve\n",
           "the Vim INSERT commit does not ask yet (stage R2) and commits the word");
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
}
} // namespace nenenib::tests
