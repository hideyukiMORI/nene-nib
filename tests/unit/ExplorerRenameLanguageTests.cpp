// Issue #2230: エクスプローラーの名前の変更と言語サーバーの文書（`--explorer-files` の一部）。
// 開いた文書の名前を変えると、古い URI の `didClose` と新しい URI の `didOpen` を 1 回ずつ送り、
// 古い URI の診断を片付ける。lsp=off では何も送らない。フォルダの名前の変更では下の開いた文書を
// 全部閉じ、アクティブな文書だけを開き直す（脇のタブはアクティブになったときに開く・まだ読んで
// いないタブには何も送らない）。言語が変われば古い言語の席で閉じ、新しい言語の席で開く。
// 言語サーバーは替え玉だけで、子・時刻・スレッドに触れない。
#include "CancelCommand.hpp"
#include "Column.hpp"
#include "CommandEdit.hpp"
#include "CommandPaletteView.hpp"
#include "CommandText.hpp"
#include "EditCommand.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExplorerKey.hpp"
#include "ExplorerKeyKind.hpp"
#include "FilePath.hpp"
#include "FolderBatch.hpp"
#include "FolderEntry.hpp"
#include "FolderProgress.hpp"
#include "LanguageQueryKind.hpp"
#include "LanguageServerSlot.hpp"
#include "LineNumber.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "QueryLanguage.hpp"
#include "Scopes.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedLanguageServer.hpp"
#include "ServerStarted.hpp"
#include "Session.hpp"
#include "SessionTab.hpp"
#include "SubmitCommand.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "TextPosition.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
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
using Slot = app::LanguageServerSlot;

constexpr std::string_view clangd = R"(C:\LLVM\bin\clangd.exe)";
constexpr std::string_view ccls = R"(C:\ccls\ccls.exe)";
constexpr std::string_view running_answer =
    R"({"capabilities":{"textDocumentSync":2,"documentSymbolProvider":true}})";
constexpr std::string_view one_symbol =
    R"([{"name":"x","kind":13,"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":1}}}])";
constexpr std::string_view one_error =
    R"([{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":1}},"severity":1,"message":"bad"}])";

[[nodiscard]] core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

[[nodiscard]] bool contains(std::string_view text, std::string_view part)
{
    return text.find(part) != std::string_view::npos;
}

// 左の木を C:\proj に見せ、lsp を lsp（cpp は clangd・c は ccls）にした設定。
[[nodiscard]] SettingsReading lsp_settings(bool lsp)
{
    auto settings = core::default_editor_settings();
    settings.explorer = true;
    settings.root = path_of("C:\\proj");
    settings.lsp = lsp;
    settings.lsp_commands = {{"cpp", std::string{clangd}}, {"c", std::string{ccls}}};
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

[[nodiscard]] std::int64_t initialize_id(const ScriptedLanguageServer &server, Slot slot)
{
    std::int64_t id = 0;
    for (const std::string &body : server.sent_to(slot))
    {
        constexpr std::string_view key = R"("id":)";
        if (contains(body, R"("method":"initialize")"))
        {
            id = std::stoll(body.substr(body.find(key) + key.size()));
        }
    }
    return id;
}

// root の答えの合図を 1 回送り、子が before の後に起きたならその席を running まで進める。
void settled(Editing &editing, std::size_t before)
{
    auto &server = editing.language_server();
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    if (server.launches().size() == before)
    {
        return;
    }
    const Slot slot = server.started_slots().back();
    server.serve(slot, app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    server.answer(slot, initialize_id(server, slot), running_answer);
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
}

void opened(Editing &editing, std::string_view path)
{
    const std::size_t before = editing.language_server().launches().size();
    editing.files().hold_at(std::string(path), Bytes{std::string("x\n")});
    applied(editing.controller(), app::OpenDocument{path_of(path)});
    settled(editing, before);
}

// 面に C:\proj の src（フォルダ）と main.cpp を読む（行は src・main.cpp）。
void listed(Editing &editing)
{
    applied(editing.controller(), app::VisibleLines{10});
    app::FolderBatch batch{
        editing.folders().requests().back().ticket, {}, app::FolderProgress::complete};
    batch.entries = {app::FolderEntry{path_of("C:\\proj\\src"), true, false},
                     app::FolderEntry{path_of("C:\\proj\\main.cpp"), false, false}};
    editing.folders().serve(std::move(batch));
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
}

// 面の行 row の名前 old_name を name に変える（r・消す・打つ・Enter）。
app::EditorFrame renamed(Editing &editing, std::size_t row, std::string_view old_name,
                         std::string_view name)
{
    auto &controller = editing.controller();
    static_cast<void>(controller.apply_frame(app::ExplorerKey{app::ExplorerKeyKind::home}));
    for (std::size_t step = 0; step < row; ++step)
    {
        static_cast<void>(controller.apply_frame(app::ExplorerKey{app::ExplorerKeyKind::j}));
    }
    static_cast<void>(controller.apply_frame(app::ExplorerKey{app::ExplorerKeyKind::r}));
    for (std::size_t erased = 0; erased < old_name.size(); ++erased)
    {
        applied(controller, app::EditCommand{core::CommandEdit::backspace});
    }
    static_cast<void>(controller.apply_frame(app::CommandText{std::string(name)}));
    return controller.apply_frame(app::SubmitCommand{});
}

// 名前を変えて、root の答えの合図を送る（新しい言語の子が起きたなら running まで進める）。
app::EditorFrame renamed_settled(Editing &editing, std::size_t row, std::string_view old_name,
                                 std::string_view name)
{
    const std::size_t before = editing.language_server().launches().size();
    const auto frame = renamed(editing, row, old_name, name);
    settled(editing, before);
    return frame;
}

// 送った本文のうち method で uri の文書を名指す数。
[[nodiscard]] std::size_t sent(const std::vector<std::string> &bodies, std::string_view method,
                               std::string_view uri)
{
    const std::string named = R"("method":")" + std::string{method} + "\"";
    const std::string document = R"("uri":")" + std::string{uri} + "\"";
    return static_cast<std::size_t>(
        std::ranges::count_if(bodies, [&named, &document](const std::string &body)
                              { return contains(body, named) && contains(body, document); }));
}

// 受け入れ 1: ファイルの名前の変更は古い URI の didClose と新しい URI の didOpen を 1 回ずつ。
// 古い URI の診断は消え、新しい URI の診断は置かれ、古い URI へ届いた診断は捨てる。
void verify_file_rename_reopens()
{
    Editing editing(lsp_settings(true));
    listed(editing);
    opened(editing, "C:\\proj\\main.cpp");
    auto &server = editing.language_server();
    server.publish(Slot::first, "file:///C:/proj/main.cpp", std::nullopt, one_error);
    const auto marked = editing.controller().apply_frame(app::WorkCompleted{});
    expect(marked.diagnostic_counts.errors == 1, "the diagnostic of the opened file is shown");
    const auto moved = renamed(editing, 1, "main.cpp", "app.cpp");
    const auto bodies = server.sent_to(Slot::first);
    expect(
        sent(bodies, "textDocument/didClose", "file:///C:/proj/main.cpp") == 1 &&
            sent(bodies, "textDocument/didOpen", "file:///C:/proj/app.cpp") == 1 &&
            sent(bodies, "textDocument/didOpen", "file:///C:/proj/main.cpp") == 1 &&
            server.launches().size() == 1,
        "renaming an open file closes the old URI and opens the new one once on the same server");
    expect(moved.diagnostic_counts.errors == 0,
           "the diagnostic of the old URI does not stay after the rename");
    server.publish(Slot::first, "file:///C:/proj/main.cpp", std::nullopt, one_error);
    const auto stale = editing.controller().apply_frame(app::WorkCompleted{});
    expect(stale.diagnostic_counts.errors == 0, "a diagnostic of the old URI is dropped");
    server.publish(Slot::first, "file:///C:/proj/app.cpp", std::nullopt, one_error);
    const auto fresh = editing.controller().apply_frame(app::WorkCompleted{});
    expect(fresh.diagnostic_counts.errors == 1, "a diagnostic of the new URI is shown");
}

// 受け入れ 2: lsp=off では名前を変えても何も送らない。
void verify_rename_without_language_server()
{
    Editing editing(lsp_settings(false));
    listed(editing);
    opened(editing, "C:\\proj\\main.cpp");
    const auto moved = renamed(editing, 1, "main.cpp", "app.cpp");
    expect(moved.document.path == std::optional{path_of("C:\\proj\\app.cpp")} &&
               editing.language_server().launches().empty() &&
               editing.language_server().sent_to(Slot::first).empty(),
           "with lsp off a rename sends nothing to a language server");
}

[[nodiscard]] SessionReading session_of(std::initializer_list<std::string_view> paths)
{
    app::Session session{{}, 0};
    std::size_t rank = 0;
    for (const std::string_view path : paths)
    {
        session.tabs.push_back(
            app::SessionTab{path_of(path), core::TextPosition{core::LineNumber{1}, core::Column{1}},
                            core::LineNumber{1}, rank++});
    }
    return SessionReading{std::optional<app::Session>{std::move(session)}};
}

[[nodiscard]] std::optional<std::size_t> tab_at(const app::EditorFrame &frame,
                                                std::string_view path)
{
    for (std::size_t position = 0; position < frame.tabs.size(); ++position)
    {
        const auto &tab = frame.tabs.at(position).path;
        if (tab.has_value() && tab.value().text() == path)
        {
            return position;
        }
    }
    return std::nullopt;
}

// 受け入れ 3: フォルダの名前の変更は、下の開いた文書（アクティブと脇のタブ）を古い URI で閉じ、
// アクティブな文書だけを新しい URI で開く（新しいフォルダの root の答えを待ってから）。脇のタブは
// アクティブになったときに開き、まだ読んでいないタブ（c.cpp）には何も送らない。
void verify_folder_rename_reopens()
{
    Editing editing(lsp_settings(true), session_of({"C:\\proj\\notes.txt", "C:\\proj\\src\\c.cpp"}),
                    [](ScriptedFiles &files)
                    { files.hold_at("C:\\proj\\notes.txt", Bytes{std::string("n\n")}); });
    listed(editing);
    opened(editing, "C:\\proj\\src\\a.cpp");
    opened(editing, "C:\\proj\\src\\b.cpp");
    auto &server = editing.language_server();
    const auto moved = renamed_settled(editing, 0, "src", "lib");
    const auto bodies = server.sent_to(Slot::first);
    expect(sent(bodies, "textDocument/didClose", "file:///C:/proj/src/a.cpp") == 1 &&
               sent(bodies, "textDocument/didClose", "file:///C:/proj/src/b.cpp") == 1 &&
               sent(bodies, "textDocument/didOpen", "file:///C:/proj/lib/b.cpp") == 1 &&
               sent(bodies, "textDocument/didOpen", "file:///C:/proj/lib/a.cpp") == 0,
           "a folder rename closes every opened document under it and opens the active one");
    expect(std::ranges::none_of(server.sent_to(Slot::first),
                                [](const std::string &body) { return contains(body, "c.cpp"); }) &&
               tab_at(moved, "C:\\proj\\lib\\c.cpp").has_value(),
           "the tab not read yet follows the folder and nothing is sent for it");
    const auto parked = tab_at(moved, "C:\\proj\\lib\\a.cpp");
    expect(parked.has_value(), "the parked tab follows the folder");
    applied(editing.controller(), app::SwitchTab{parked.value_or(0)});
    const auto after = server.sent_to(Slot::first);
    expect(sent(after, "textDocument/didOpen", "file:///C:/proj/lib/a.cpp") == 1 &&
               sent(after, "textDocument/didClose", "file:///C:/proj/src/a.cpp") == 1,
           "the parked tab is opened under its new URI once it becomes active");
}

// レビュー m-1: 脇のタブが別の席に開いていても、フォルダの名前の変更は全部の席で古い URI を
// 閉じる。clangd の席にアクティブな a.cpp、ccls の席に脇の x.c を開き、x.c には診断と記号の
// 答えを控えておく。名前の変更で ccls の席にも古い URI の didClose が 1 回届き、x.c へ戻ると
// root の答えの後に新しい URI で開き、古い診断と控えた記号の答えは残らない（`%` は頼み直す）。
void verify_folder_rename_across_servers()
{
    Editing editing(lsp_settings(true));
    listed(editing);
    opened(editing, "C:\\proj\\src\\a.cpp");
    opened(editing, "C:\\proj\\src\\x.c");
    auto &server = editing.language_server();
    const Slot c_slot = server.started_slots().back();
    server.publish(c_slot, "file:///C:/proj/src/x.c", std::nullopt, one_error);
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    applied(editing.controller(), app::QueryLanguage{core::LanguageQueryKind::symbols});
    server.answer(c_slot, server.requests("textDocument/documentSymbol").back(), one_symbol);
    const auto held = editing.controller().apply_frame(app::WorkCompleted{});
    expect(server.started_slots().size() == 2 && c_slot != server.started_slots().front() &&
               held.diagnostic_counts.errors == 1 && held.command_palette.has_value(),
           "x.c is opened on the ccls server with a diagnostic and a symbol answer");
    applied(editing.controller(), app::CancelCommand{});
    const auto source = tab_at(editing.controller().frame(), "C:\\proj\\src\\a.cpp");
    applied(editing.controller(), app::SwitchTab{source.value_or(0)});
    const auto moved = renamed_settled(editing, 0, "src", "lib");
    expect(sent(server.sent_to(c_slot), "textDocument/didClose", "file:///C:/proj/src/x.c") == 1 &&
               sent(server.sent_to(server.started_slots().front()), "textDocument/didClose",
                    "file:///C:/proj/src/a.cpp") == 1,
           "a folder rename closes the old URI on every server, the parked one's too");
    const auto parked = tab_at(moved, "C:\\proj\\lib\\x.c");
    const std::size_t launched = server.launches().size();
    applied(editing.controller(), app::SwitchTab{parked.value_or(0)});
    settled(editing, launched);
    const auto back = editing.controller().frame();
    expect(sent(server.sent_to(c_slot), "textDocument/didOpen", "file:///C:/proj/lib/x.c") == 1 &&
               back.diagnostic_counts.errors == 0,
           "the parked tab opens under its new URI without the old diagnostic");
    const std::size_t asked = server.requests("textDocument/documentSymbol").size();
    static_cast<void>(editing.controller().apply(app::OpenCommandPalette{}));
    const auto percent = editing.controller().apply_frame(app::CommandText{"%"}).command_palette;
    expect(percent.has_value() && percent.value().total == 0 &&
               server.requests("textDocument/documentSymbol").size() == asked + 1,
           "the symbol answer held for the old URI is forgotten and asked again");
    applied(editing.controller(), app::CancelCommand{});
}

// 受け入れ 4: 言語が変わる名前の変更（.cpp → .c）は古い言語の席で閉じ、新しい言語の席で開く。
// 言語サーバーの無い言語（.cpp → .md）は閉じるだけ。
void verify_language_change()
{
    Editing editing(lsp_settings(true));
    listed(editing);
    opened(editing, "C:\\proj\\main.cpp");
    auto &server = editing.language_server();
    static_cast<void>(renamed_settled(editing, 1, "main.cpp", "main.c"));
    expect(sent(server.sent_to(Slot::first), "textDocument/didClose", "file:///C:/proj/main.cpp") ==
                   1 &&
               sent(server.sent_to(Slot::first), "textDocument/didOpen",
                    "file:///C:/proj/main.c") == 0 &&
               server.launches().size() == 2 &&
               sent(server.sent_to(Slot::second), "textDocument/didOpen",
                    "file:///C:/proj/main.c") == 1 &&
               contains(server.sent_to(Slot::second).back(), R"("languageId":"c")"),
           "a rename to another language closes on the old server and opens on the new one");
    Editing plain(lsp_settings(true));
    listed(plain);
    opened(plain, "C:\\proj\\main.cpp");
    static_cast<void>(renamed_settled(plain, 1, "main.cpp", "main.md"));
    const auto bodies = plain.language_server().sent_to(Slot::first);
    expect(sent(bodies, "textDocument/didClose", "file:///C:/proj/main.cpp") == 1 &&
               std::ranges::none_of(bodies, [](const std::string &body)
                                    { return contains(body, "main.md"); }) &&
               plain.language_server().launches().size() == 1,
           "a rename to a language without a server only closes the old URI");
}
} // namespace

void verify_explorer_rename_language_servers()
{
    verify_file_rename_reopens();
    verify_rename_without_language_server();
    verify_folder_rename_reopens();
    verify_folder_rename_across_servers();
    verify_language_change();
}
} // namespace nenenib::tests
