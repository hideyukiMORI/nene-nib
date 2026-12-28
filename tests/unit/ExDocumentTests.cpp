// Issue #284 / ADR 0066。Ex の保存・終了と既存の文書操作との境界。
#include "Column.hpp"
#include "CommandText.hpp"
#include "Editing.hpp"
#include "ExAddress.hpp"
#include "ExAddressBase.hpp"
#include "ExResult.hpp"
#include "FilePath.hpp"
#include "HistoryAction.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "NewTab.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "Scopes.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedSession.hpp"
#include "SelectEditMode.hpp"
#include "Session.hpp"
#include "SessionTab.hpp"
#include "StoreVimRegister.hpp"
#include "SubmitCommand.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "TextPosition.hpp"
#include "VimMode.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"
#include "VimRegisterText.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WindowQuit.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using Verb = core::ExDocumentVerb;

bool request_is(std::string_view text, Verb verb)
{
    const auto result =
        core::evaluate_ex(text, core::default_editor_settings(), core::Appearance::dark);
    if (!result)
    {
        return false;
    }
    const auto &document = result.value().document;
    return document.has_value() && document.value().verb == verb &&
           !document.value().path.has_value() && !result.value().tab.has_value() &&
           !result.value().palette.has_value() && !result.value().settings.has_value();
}

std::string message(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : "";
}

void prepare(Editing &editing)
{
    applied(editing.controller(), app::VisibleLines{10});
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
}

void open_named(Editing &editing, std::string bytes = "alpha")
{
    editing.files().hold(Bytes{std::move(bytes)});
    applied(editing.controller(), app::OpenDocument{sample_path()});
    prepare(editing);
}

void verify_names()
{
    for (const std::string_view name : {"w", "wr", "wri", "writ", "write"})
    {
        expect(request_is(name, Verb::write), "write accepts Vim's unambiguous prefixes");
    }
    for (const std::string_view name : {"q", "qu", "qui", "quit"})
    {
        expect(request_is(name, Verb::quit), "quit accepts Vim's prefixes");
        expect(request_is(std::string(name) + "!", Verb::quit_force),
               "a bang turns quit into forced quit");
    }
    expect(request_is("wq", Verb::write_quit), "wq always writes before quitting");
    for (const std::string_view name : {"x", "xi", "xit", "exi", "exit"})
    {
        expect(request_is(name, Verb::update_quit), "xit and exit only write modified documents");
    }
    expect(request_is("  write  ", Verb::write), "outer spaces use the common trimming");
    // Issue #501: Nib has no read-only refusal, so a bang keeps the same condition.
    for (const std::string_view name : {"w!", "write!", "w! "})
    {
        expect(request_is(name, Verb::write), "a forced write is the same write");
    }
    expect(request_is("wq!", Verb::write_quit), "a forced wq is the same write and quit");
    for (const std::string_view name : {"x!", "xit!", "exi!", "exit!"})
    {
        expect(request_is(name, Verb::update_quit), "a forced xit is the same update and quit");
    }
    expect(core::command_completions("q") ==
               std::vector<std::string>{"quit", "quit!", "qall", "qall!", "quitall", "quitall!"},
           "quit and forced quit share the command catalog");
    expect(core::command_completions("w") ==
               std::vector<std::string>{"write", "wq", "wall", "wqall"},
           "the same table produces save completion");
    expect(core::command_completions("wq!").empty() && core::command_completions("write!").empty(),
           "a bang that keeps the same condition is not listed as a separate command");
}

void verify_rejections()
{
    for (const std::string_view input : {"w!!",
                                         "w!other",
                                         "wq!!",
                                         "saveas!",
                                         "saveas! ",
                                         "q!!",
                                         "q !",
                                         "w ++enc=utf8 other.txt",
                                         "w >> other.txt",
                                         "w !cmd",
                                         "q other",
                                         "wq! other",
                                         "x! other",
                                         "2q",
                                         "1w",
                                         "1,2w",
                                         "%w",
                                         "w|q",
                                         "quitx",
                                         "wqallx",
                                         "ex",
                                         "W"})
    {
        expect(!core::evaluate_ex(input, core::default_editor_settings(), core::Appearance::dark),
               "unsupported syntax is never executed as a current-document operation");
    }
    expect(!core::evaluate_ex("w\nq", core::default_editor_settings(), core::Appearance::dark),
           "document commands preserve the one-line boundary");
    expect(!core::evaluate_ex(std::string(257, 'q'), core::default_editor_settings(),
                              core::Appearance::dark),
           "document commands preserve the length limit");
}

void verify_write_and_undo()
{
    Editing editing;
    auto &controller = editing.controller();
    open_named(editing);
    vim_replay(controller, "yyA!<Esc>");
    const auto before = controller.frame();
    const auto held = controller.vim_state().unnamed_register.value().text;
    const auto saved = run_ex(controller, "write");
    expect(editing.files().written() == "alpha!" &&
               editing.files().written_path() == sample_path().text(),
           "write uses the active path and current bytes");
    expect(saved.document.save_state == core::SaveState::saved && message(saved) == "Written" &&
               !saved.closing,
           "a successful write stays open and reports success");
    expect(saved.caret == before.caret &&
               controller.vim_state().unnamed_register.value().text == held,
           "saving keeps the caret and register");
    expect(applied(controller, app::HistoryAction{core::HistoryDirection::undo}) == "alpha",
           "saving keeps the previous undo entry");
    expect(controller.frame().document.save_state == core::SaveState::modified,
           "undoing before the save point is modified");
    expect(applied(controller, app::HistoryAction{core::HistoryDirection::redo}) == "alpha!" &&
               controller.frame().document.save_state == core::SaveState::saved,
           "redoing to the save point clears the modified mark");
}

void verify_quit_guards()
{
    Editing editing;
    auto &controller = editing.controller();
    open_named(editing);
    vim_replay(controller, "A!<Esc>");
    const auto blocked = run_ex(controller, "q");
    expect(message(blocked) == "E37: No write since last change (add ! to override)" &&
               !blocked.closing && blocked.tabs.size() == 1 && vim_body(blocked) == "alpha!",
           "quit refuses unsaved changes without a dialog request");
    expect(!blocked.document.last_failure.has_value() && !blocked.close_request.has_value(),
           "the Ex error is the only failure channel");
    const auto forced = run_ex(controller, "q!");
    expect(forced.closing && forced.tabs.size() == 1 && editing.files().written_path().empty(),
           "forced quit closes the last tab without writing");
    expect(!controller.apply_frame(app::VisibleLines{10}).closing,
           "closing lasts for one intent only");
}

void verify_clean_and_untitled()
{
    for (const std::string_view command : {"q", "q!", "x", "xit", "exit"})
    {
        Editing editing;
        prepare(editing);
        expect(run_ex(editing.controller(), std::string(command)).closing &&
                   editing.files().written_path().empty(),
               "an untouched untitled tab can quit without writing");
    }
    for (const std::string_view command : {"w", "wq"})
    {
        Editing editing;
        prepare(editing);
        const auto frame = run_ex(editing.controller(), std::string(command));
        expect(message(frame) == "E32: No file name" && !frame.closing &&
                   editing.files().written_path().empty(),
               "write requires a name even for an empty untitled document");
    }
    Editing dirty;
    prepare(dirty);
    vim_replay(dirty.controller(), "ibody<Esc>");
    const auto failed = run_ex(dirty.controller(), "x");
    expect(message(failed) == "E32: No file name" && !failed.closing && vim_body(failed) == "body",
           "xit keeps a modified untitled document if it cannot be written");
    Editing clean;
    open_named(clean);
    clean.files().refuse_writes(FileFailure::unwritable);
    expect(run_ex(clean.controller(), "x").closing,
           "xit skips writing an unchanged named document");
}

void verify_write_quit()
{
    for (const std::string_view command : {"wq", "x", "wq!", "x!", "exit!"})
    {
        Editing editing;
        open_named(editing);
        vim_replay(editing.controller(), "A!<Esc>");
        const auto frame = run_ex(editing.controller(), std::string(command));
        expect(frame.closing && editing.files().written() == "alpha!" &&
                   frame.document.save_state == core::SaveState::saved,
               "write-and-quit only closes after successful saving");
    }
    Editing unchanged;
    open_named(unchanged);
    expect(run_ex(unchanged.controller(), "wq").closing && unchanged.files().written() == "alpha",
           "wq writes even when the document is unchanged");
    Editing forced;
    open_named(forced);
    vim_replay(forced.controller(), "A!<Esc>");
    const auto written = run_ex(forced.controller(), "w!");
    expect(!written.closing && forced.files().written() == "alpha!" &&
               written.document.save_state == core::SaveState::saved &&
               message(written) == "Written",
           "a forced write saves and stays open like write");
}

void verify_write_failures()
{
    for (const auto failure :
         {FileFailure::not_found, FileFailure::access_denied, FileFailure::unreadable,
          FileFailure::unwritable, FileFailure::too_large, FileFailure::undecodable,
          FileFailure::unencodable})
    {
        for (const std::string_view command : {"w", "wq", "x", "wq!", "x!"})
        {
            Editing editing;
            open_named(editing);
            vim_replay(editing.controller(), "A!<Esc>");
            editing.files().refuse_writes(failure);
            const auto frame = run_ex(editing.controller(), std::string(command));
            expect(!frame.closing && frame.tabs.size() == 1 && vim_body(frame) == "alpha!" &&
                       frame.document.save_state == core::SaveState::modified,
                   "every write failure preserves the unsaved document");
            expect(message(frame).starts_with("Could not write") &&
                       !frame.document.last_failure.has_value() &&
                       editing.files().written_path().empty(),
                   "Ex write failures stay inline and never claim success");
            expect(applied(editing.controller(),
                           app::HistoryAction{core::HistoryDirection::undo}) == "alpha",
                   "a failed save preserves undo");
        }
    }
}

void verify_encodings()
{
    Editing bom;
    open_named(bom, "\xEF\xBB\xBF日本語\r\n");
    static_cast<void>(run_ex(bom.controller(), "w"));
    expect(bom.files().written() == "\xEF\xBB\xBF日本語\r\n", "Ex preserves BOM and CRLF");
    Editing japanese;
    japanese.code_pages().decode_to(std::string("日"));
    japanese.code_pages().encode_to(std::string("\x93\xFA"));
    open_named(japanese, "\x93\xFA");
    static_cast<void>(run_ex(japanese.controller(), "w"));
    expect(japanese.files().written() == "\x93\xFA" && japanese.code_pages().encoded_from() == "日",
           "Ex uses the existing CP932 conversion");
    vim_replay(japanese.controller(), "A!<Esc>");
    japanese.code_pages().encode_to(std::unexpected(CodePageFailure::unencodable));
    const auto frame = run_ex(japanese.controller(), "wq");
    expect(!frame.closing && message(frame).find("encoding") != std::string::npos &&
               frame.document.encoding == core::TextEncoding::shift_jis &&
               japanese.files().written() == "\x93\xFA",
           "conversion failure neither rewrites bytes nor silently changes the encoding");
}

void verify_only_current_tab()
{
    Editing editing;
    auto &controller = editing.controller();
    open_named(editing);
    vim_replay(controller, "A!<Esc>");
    applied(controller, app::NewTab{});
    vim_replay(controller, "isecond<Esc>");
    const auto refused = run_ex(controller, "q");
    expect(refused.tabs.size() == 2 && refused.active_tab == 1 && !refused.closing,
           "quit cannot discard the current modified tab");
    const auto closed = run_ex(controller, "q!");
    expect(closed.tabs.size() == 1 && vim_body(closed) == "alpha!" && !closed.closing &&
               closed.document.save_state == core::SaveState::modified,
           "forced quit preserves the other unsaved tab");
    expect(applied(controller, app::HistoryAction{core::HistoryDirection::undo}) == "alpha",
           "the other tab retains its undo history");
}

void verify_palette_write()
{
    Editing editing;
    open_named(editing);
    auto &controller = editing.controller();
    applied(controller, app::OpenCommandPalette{});
    applied(controller, app::CommandText{":write"});
    const auto frame = controller.apply_frame(app::SubmitCommand{});
    expect(editing.files().written() == "alpha" && !frame.command_palette.has_value() &&
               !frame.closing,
           "the shared command palette executes the same write operation");
}
// `:qa[ll]` `:quita[ll]` `:up[date]` の名前（#2190）と `:wa[ll]` `:wqa[ll]` `:xa[ll]`（#2202・`!`
// は 同じ条件で、外の変更の確かめも飛ばさない・施主決定 D160 の 3）。
void verify_all_tab_names()
{
    for (const std::string_view name : {"wa", "wal", "wall", "wa!", "wall!"})
    {
        expect(request_is(name, Verb::write_tabs), "wall accepts Vim's prefixes and a bang");
    }
    for (const std::string_view name : {"wqa", "wqal", "wqall", "xa", "xal", "xall", "wqa!", "xa!"})
    {
        expect(request_is(name, Verb::write_quit_tabs), "wqall and xall are the same command");
    }
    const auto forced =
        core::evaluate_ex("wa!", core::default_editor_settings(), core::Appearance::dark);
    expect(forced.has_value(), "wall takes a bang");
    if (forced.has_value())
    {
        const auto &document = forced.value().document;
        expect(document.has_value() && !document.value().overwrite,
               "a bang on wall never skips the outside change check");
    }
    for (const std::string_view input : {"wa other", "wqa! other", "xa other", "2wa", "wa!!"})
    {
        expect(!core::evaluate_ex(input, core::default_editor_settings(), core::Appearance::dark),
               "wall takes no file name and no range");
    }
    for (const std::string_view name : {"qa", "qal", "qall", "quita", "quital", "quitall"})
    {
        expect(request_is(name, Verb::quit_all), "qall and quitall accept Vim's prefixes");
        expect(request_is(std::string(name) + "!", Verb::quit_all_force),
               "a bang turns qall into a forced quit of every tab");
    }
    for (const std::string_view name : {"up", "upd", "upda", "updat", "update", "up!"})
    {
        expect(request_is(name, Verb::update), "update accepts Vim's prefixes and a bang");
    }
    for (const std::string_view input : {"qa other", "qa! other", "qa!!", "2qa", "quit all"})
    {
        expect(!core::evaluate_ex(input, core::default_editor_settings(), core::Appearance::dark),
               "qall takes no file name and no range");
    }
}

// `:qa` は未保存のタブが 1 つでもあれば断り（`:q` の E37 と同じ形・Vim の E162）、名指したタブへ
// 切り替える（Vim と同じ・#2202）。`:qa!` は捨てて窓を閉じる頼みを立てる。どちらもタブは閉じず、
// × と同じ道で窓を閉じる（次の起動でタブが戻る・施主決定 D160 の 1）。
void verify_quit_all()
{
    Editing editing;
    auto &controller = editing.controller();
    open_named(editing);
    vim_replay(controller, "A!<Esc>");
    applied(controller, app::NewTab{});
    const auto refused = run_ex(controller, "qa");
    expect(message(refused) == "E162: No write since last change for buffer \"" +
                                   std::string(sample_path().text()) + "\"" &&
               !refused.closing && refused.tabs.size() == 2 && refused.active_tab == 0 &&
               !controller.delivery().window_quit.has_value() && editing.bell().rings() == 1,
           "qall names the other unsaved tab, goes to it like Vim and closes nothing");
    applied(controller, app::SwitchTab{1});
    vim_replay(controller, "itext<Esc>");
    const auto current = run_ex(controller, "quitall");
    expect(message(current) == "E162: No write since last change for buffer \"[No Name]\"" &&
               current.active_tab == 1,
           "qall names the current unsaved tab first and stays on it");
    const auto forced = run_ex(controller, "qa!");
    expect(controller.delivery().window_quit == std::optional{app::WindowQuit::discarding} &&
               !forced.closing && forced.tabs.size() == 2 && editing.files().written_path().empty(),
           "a forced qall asks to close the window discarding, without writing or closing tabs");
    Editing clean;
    open_named(clean);
    applied(clean.controller(), app::NewTab{});
    applied(clean.controller(), app::SwitchTab{0});
    const auto quit = run_ex(clean.controller(), "qa");
    expect(clean.controller().delivery().window_quit == std::optional{app::WindowQuit::checked} &&
               quit.tabs.size() == 2 && message(quit).empty(),
           "qall asks to close the window like the close button and keeps the tabs to restore");
    applied(clean.controller(), app::SwitchTab{1});
    expect(!clean.controller().delivery().window_quit.has_value(), "the request lasts one intent");
}

// `:qa` はまだ読んでいないタブ（前回の一覧から戻したタブ）を読まずに閉じる（#2201 のレビュー）。
void verify_quit_all_unloaded()
{
    const auto tab = [](std::string_view name, std::size_t rank)
    {
        return app::SessionTab{
            core::FilePath::parse("C:\\work\\" + std::string(name) + ".txt").value(),
            core::TextPosition{core::LineNumber{1}, core::Column{1}}, core::LineNumber{1}, rank};
    };
    Editing editing(
        SessionReading{
            std::optional<app::Session>{app::Session{{tab("a", 1), tab("b", 0), tab("c", 2)}, 1}}},
        [](ScriptedFiles &files)
        {
            for (const std::string_view name : {"a", "b", "c"})
            {
                files.hold_at("C:\\work\\" + std::string(name) + ".txt", Bytes{std::string(name)});
            }
        });
    prepare(editing);
    expect(editing.files().reads() == 1, "only the active restored tab is read at start");
    const auto quit = run_ex(editing.controller(), "qa");
    expect(editing.controller().delivery().window_quit == std::optional{app::WindowQuit::checked} &&
               quit.tabs.size() == 3 && editing.files().reads() == 1,
           "qall closes the window without reading the unloaded tabs");
}

// `:up[date]` は変わっているときだけ `:w`。
void verify_update()
{
    Editing changed;
    open_named(changed);
    vim_replay(changed.controller(), "A!<Esc>");
    const auto written = run_ex(changed.controller(), "up");
    expect(changed.files().written() == "alpha!" && message(written) == "Written" &&
               written.document.save_state == core::SaveState::saved && !written.closing,
           "update writes a modified document");
    Editing unchanged;
    open_named(unchanged);
    const auto kept = run_ex(unchanged.controller(), "update");
    expect(unchanged.files().written_path().empty() && message(kept).empty() && !kept.closing,
           "update leaves an unchanged document alone");
    Editing untitled;
    prepare(untitled);
    vim_replay(untitled.controller(), "ibody<Esc>");
    expect(message(run_ex(untitled.controller(), "up")) == "E32: No file name",
           "update needs a name like write");
}

// `ZZ` は `:x`、`ZQ` は `:q!` と同じ道（#2190）。回数は読まない。
void verify_zet_keys()
{
    for (const std::string_view keys : {"ZZ", "3ZZ", "\"aZZ"})
    {
        Editing editing;
        open_named(editing);
        vim_replay(editing.controller(), "A!<Esc>");
        vim_replay(editing.controller(), keys);
        const auto frame = editing.controller().frame();
        expect(frame.closing && editing.files().written() == "alpha!" &&
                   frame.document.save_state == core::SaveState::saved,
               "ZZ writes a modified document and closes like :x");
    }
    Editing unchanged;
    open_named(unchanged);
    unchanged.files().refuse_writes(FileFailure::unwritable);
    vim_replay(unchanged.controller(), "ZZ");
    expect(unchanged.controller().frame().closing, "ZZ skips writing an unchanged document");
    Editing untitled;
    prepare(untitled);
    vim_replay(untitled.controller(), "ibody<Esc>ZZ");
    const auto refused = untitled.controller().frame();
    expect(message(refused) == "E32: No file name" && !refused.closing &&
               vim_body(refused) == "body",
           "ZZ keeps a modified untitled document like :x");
    Editing tabs;
    open_named(tabs);
    applied(tabs.controller(), app::NewTab{});
    vim_replay(tabs.controller(), "isecond<Esc>ZQ");
    const auto closed = tabs.controller().frame();
    expect(closed.tabs.size() == 1 && vim_body(closed) == "alpha" && !closed.closing &&
               tabs.files().written_path().empty(),
           "ZQ discards the current tab like :q!");
}

// `ZZ` は map の右辺・INSERT の `Ctrl-o` の後からも同じ道（#2201 のレビュー）。VISUAL の `ZZ` は
// 失敗の歩で選択を残す（打った鍵は失敗の後も流れる・oracle の :normal! は鳴った後を捨てるので
// fixture では測れない）。
void verify_zet_through_other_keys()
{
    Editing mapped;
    open_named(mapped);
    static_cast<void>(run_ex(mapped.controller(), "nnoremap Q ZZ"));
    vim_replay(mapped.controller(), "A!<Esc>Q");
    expect(mapped.controller().frame().closing && mapped.files().written() == "alpha!",
           "a map to ZZ writes and closes like ZZ");
    Editing inserting;
    open_named(inserting);
    vim_replay(inserting.controller(), "A!<C-o>ZZ");
    expect(inserting.controller().frame().closing && inserting.files().written() == "alpha!",
           "ZZ after Ctrl-o in INSERT writes and closes");
    Editing untitled;
    prepare(untitled);
    auto &controller = untitled.controller();
    vim_replay(controller, "ibody<C-o>ZZ");
    const auto refused = controller.frame();
    expect(message(refused) == "E32: No file name" && !refused.closing &&
               controller.vim_state().mode == core::VimMode::insert,
           "a refused ZZ after Ctrl-o goes back to INSERT");
    vim_replay(controller, "x");
    expect(vim_body(controller.frame()) == "bodyx", "INSERT goes on after the refused ZZ");
    Editing visual;
    open_named(visual, "abc");
    vim_replay(visual.controller(), "vlZZd");
    expect(vim_body(visual.controller().frame()) == "c" && !visual.controller().frame().closing,
           "ZZ in VISUAL fails and keeps the selection for the next key");
}

// 2 タブで再生した `ZQx` は今のタブを閉じ、残りの `x` は隣のタブで流れる。`:q!` を `:` の行から
// 流したときと同じく、最後のタブでない閉じ方は窓の要求を立てないので打ち切らない。
void verify_zet_in_macro_with_tabs()
{
    for (const std::string_view keys : {"ZQx", ":q!<CR>x"})
    {
        Editing editing;
        open_named(editing);
        auto &controller = editing.controller();
        applied(controller, app::NewTab{});
        vim_replay(controller, "isecond<Esc>");
        applied(controller, app::StoreVimRegister{
                                'a', core::VimRegister{core::vim_register_text(vim_keys_of(keys)),
                                                       core::VimRegisterKind::characters}});
        vim_replay(controller, "@a");
        const auto frame = controller.frame();
        expect(frame.tabs.size() == 1 && !frame.closing && vim_body(frame) == "lpha",
               "ZQ and :q! in a macro close the tab and the rest runs in the next tab");
    }
}

// 2 タブで先頭の行だけが違う窓。名前つきのタブ（先頭 28・キャレット 30 行目）の隣に無題の
// タブ（先頭 25・キャレット 30 行目）を開き、無題のタブを選んだまま返す（#2201 のレビュー R1）。
void open_two_windows(Editing &editing)
{
    std::string body;
    for (int line = 0; line < 60; ++line)
    {
        body += "line\n";
    }
    open_named(editing, body);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "set so=0"));
    vim_replay(controller, "30Gzt2<C-y>");
    applied(controller, app::NewTab{});
    vim_replay(controller, "iline<Esc>59oline<Esc>30Gzt5<C-y>");
}

// `ZQ` で閉じたタブの窓（先頭）が隣のタブへ写らない。`:q!` で閉じたときと同じ先頭（R1）。
void verify_zet_keeps_the_next_window()
{
    Editing by_key;
    open_two_windows(by_key);
    expect(by_key.controller().frame().first_visible == core::LineNumber{25},
           "the closing tab shows its own window before ZQ");
    vim_replay(by_key.controller(), "ZQ");
    const auto pressed = by_key.controller().frame();
    Editing by_ex;
    open_two_windows(by_ex);
    const auto typed = run_ex(by_ex.controller(), "q!");
    expect(typed.tabs.size() == 1 && typed.first_visible == core::LineNumber{28},
           ":q! shows the next tab's own window");
    expect(pressed.tabs.size() == 1 && pressed.first_visible == typed.first_visible,
           "ZQ leaves the next tab's window as :q! does");
}

// 再生の中の `ZZ` は `:x` を `:` の行から流したのと同じ形で打ち切る（断り・窓の要求）。
void verify_zet_in_macro()
{
    Editing closing;
    open_named(closing, "ZZx");
    vim_replay(closing.controller(), "0\"ay$@a");
    const auto closed = closing.controller().frame();
    expect(closed.closing && vim_body(closed) == "ZZx",
           "ZZ in a macro marks the window closing and drops the rest");
    Editing refused;
    prepare(refused);
    vim_replay(refused.controller(), "iZZx<Esc>0\"ay$@a");
    const auto kept = refused.controller().frame();
    expect(!kept.closing && vim_body(kept) == "ZZx" && message(kept) == "E32: No file name",
           "a refused ZZ in a macro drops the rest");
}

// 範囲だけの行の答えの番地の列（ADR 0022 の追補・Issue #847 / #2048）。値が無いのは
// 「当たらなかった」。
std::optional<std::vector<core::ExAddress>> line_addresses(std::string_view text)
{
    const auto result =
        core::evaluate_ex(text, core::default_editor_settings(), core::Appearance::dark);
    if (!result)
    {
        return std::nullopt;
    }
    const auto &line = result.value().line;
    if (!line.has_value())
    {
        return std::nullopt;
    }
    return line.value().range.addresses;
}

// 番地 1 つの数（`:N`）か `$`（空）だけの行の答え。ほかの形は「当たらなかった」。
std::optional<std::optional<std::size_t>> line_request(std::string_view text)
{
    const auto addresses = line_addresses(text);
    if (!addresses.has_value() || addresses.value().size() != 1 ||
        addresses.value().front().offset != 0)
    {
        return std::nullopt;
    }
    const core::ExAddress &address = addresses.value().front();
    switch (address.base)
    {
    case core::ExAddressBase::number:
        return std::optional<std::size_t>{address.number};
    case core::ExAddressBase::whole_last:
    case core::ExAddressBase::last:
        return std::optional<std::size_t>{};
    case core::ExAddressBase::current:
    case core::ExAddressBase::omitted:
    case core::ExAddressBase::mark:
        break;
    }
    return std::nullopt;
}

// 範囲だけの行の最後の番地が base と offset か。
bool line_ends_with(std::string_view text, std::size_t count, core::ExAddressBase base,
                    std::int64_t offset)
{
    const auto addresses = line_addresses(text);
    return addresses.has_value() && addresses.value().size() == count &&
           addresses.value().back().base == base && addresses.value().back().offset == offset;
}

void verify_line_numbers()
{
    expect(line_request("3") == std::optional{std::optional<std::size_t>{3}},
           ":3 is a line request for line 3");
    expect(line_request("0") == std::optional{std::optional<std::size_t>{0}},
           ":0 keeps the written 0 (the engine lands on line 1)");
    expect(line_request("$") ==
               std::optional<std::optional<std::size_t>>{std::optional<std::size_t>{}},
           ":$ is a line request without a number (the last line)");
    expect(line_request("007") == std::optional{std::optional<std::size_t>{7}},
           "leading zeros are read as decimal");
    expect(line_request(" 12 ") == std::optional{std::optional<std::size_t>{12}},
           "surrounding blanks are trimmed like every other command");
    expect(line_request("99999999999999999999999") ==
               std::optional{std::optional<std::size_t>{std::numeric_limits<std::size_t>::max()}},
           "a number beyond size_t saturates (the engine clamps to the last line)");
    // 範囲だけの行は番地の列のまま engine へ渡す（#2048）。行に解くのは engine。
    expect(line_ends_with("3,5", 2, core::ExAddressBase::number, 0) &&
               line_ends_with("+3", 1, core::ExAddressBase::omitted, 3) &&
               line_ends_with("-3", 1, core::ExAddressBase::omitted, -3) &&
               line_ends_with("'a", 1, core::ExAddressBase::mark, 0) &&
               line_ends_with("3 4", 1, core::ExAddressBase::number, 4) &&
               line_ends_with("1,3,7", 3, core::ExAddressBase::number, 0) &&
               line_ends_with("%", 2, core::ExAddressBase::whole_last, 0) &&
               line_ends_with("%,5", 3, core::ExAddressBase::number, 0),
           "a range-only line carries its addresses as written");
    // `3m` は #2193 から `:m` の行き先の無い形（engine が E16）なので、知らない命令は `3zq`
    // で見る。
    for (const std::string_view input : {"3zq", "$$", "3$", "% 2", "%+1", "%%", "%2"})
    {
        const auto before =
            core::evaluate_ex(input, core::default_editor_settings(), core::Appearance::dark);
        expect(!before.has_value(),
               "an unknown command after a range and text right after % are refused");
    }
    // `:.` は回数の `1:` が置く範囲だけの行で、キャレットの行（ADR 0022 の追補 #1526）。
    expect(line_ends_with(".", 1, core::ExAddressBase::current, 0) &&
               !line_request(".").has_value(),
           ":. is the caret's line, not a line number");
    expect(!line_request("tabnext 3").has_value() && !line_request("set fontsize=12").has_value(),
           "other commands never carry a line request");
}

// `:N` は鍵の `{N}G` と同じ着地で、知らせも警告音も無い。
void verify_line_jump()
{
    constexpr std::string_view body = "one\n  two\nthree\n    four\nfive";
    using Case = std::pair<std::string_view, std::string_view>;
    constexpr std::array<Case, 5> cases{
        {Case{"3", "3G"}, Case{"4", "4G"}, Case{"0", "1G"}, Case{"$", "G"}, Case{"8000", "G"}}};
    for (const auto &[command, keys] : cases)
    {
        Editing by_ex;
        open_named(by_ex, std::string(body));
        vim_replay(by_ex.controller(), "jll");
        const auto jumped = run_ex(by_ex.controller(), std::string(command));
        Editing by_key;
        open_named(by_key, std::string(body));
        vim_replay(by_key.controller(), "jll");
        vim_replay(by_key.controller(), keys);
        const auto pressed = by_key.controller().frame();
        expect(jumped.caret == pressed.caret, "a line command lands where {N}G lands");
        expect(message(jumped).empty() && by_ex.bell().rings() == 0,
               "a line command is silent and never rings");
    }
    // Vim 9.1 の `:N` は jump ではなく `''` を置かない（`:help jump-motions`・oracle の
    // ex-line-context-mark）。`''` は直前の跳び（ここでは `G`）の前の位置のまま。
    Editing editing;
    open_named(editing, std::string(body));
    vim_replay(editing.controller(), "jllG");
    static_cast<void>(run_ex(editing.controller(), "2"));
    vim_replay(editing.controller(), "''");
    Editing jumped_only;
    open_named(jumped_only, std::string(body));
    vim_replay(jumped_only.controller(), "jllG''");
    expect(editing.controller().frame().caret == jumped_only.controller().frame().caret,
           "a line command is not a jump and leaves the context mark of the last jump");
}
} // namespace

void verify_ex_document_contracts()
{
    verify_names();
    verify_rejections();
    verify_write_and_undo();
    verify_quit_guards();
    verify_clean_and_untitled();
    verify_write_quit();
    verify_write_failures();
    verify_encodings();
    verify_only_current_tab();
    verify_palette_write();
    verify_all_tab_names();
    verify_quit_all();
    verify_quit_all_unloaded();
    verify_update();
    verify_zet_keys();
    verify_zet_keeps_the_next_window();
    verify_zet_through_other_keys();
    verify_zet_in_macro();
    verify_zet_in_macro_with_tabs();
    verify_line_numbers();
    verify_line_jump();
}

void verify_ex_document_scope()
{
    verify_ex_document_contracts();
    verify_document_save_contracts();
}
} // namespace nenenib::tests
