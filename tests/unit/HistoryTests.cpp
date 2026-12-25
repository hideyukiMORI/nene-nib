#include "ScriptedDocumentReads.hpp"
#include "ScriptedFileStamps.hpp"
#include "ScriptedLanguageServer.hpp"
#include "ScriptedShellRegistration.hpp"
#include "ScriptedSnippets.hpp"
#include "ScriptedTextLayouts.hpp"
// scope `--history` の単体テスト（ADR 0042 決定 2・ADR 0060 の決定 8）。閉じたファイルの履歴を
// 書き換える純関数 history_recorded / history_forgotten と、履歴の替え玉の往復。
#include "Appearance.hpp"
#include "CancelCommand.hpp"
#include "ClosePane.hpp"
#include "CloseTab.hpp"
#include "Column.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorPorts.hpp"
#include "EditorSettings.hpp"
#include "EndSession.hpp"
#include "ExplorerPointing.hpp"
#include "FileHistory.hpp"
#include "FileHistoryEdit.hpp"
#include "FileHistoryFailure.hpp"
#include "FilePath.hpp"
#include "FirstFramePresented.hpp"
#include "FolderBatch.hpp"
#include "FolderEntry.hpp"
#include "FolderProgress.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "NewTab.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "PointExplorer.hpp"
#include "ReadNibrc.hpp"
#include "SaveDocument.hpp"
#include "Scopes.hpp"
#include "ScriptedAppearance.hpp"
#include "ScriptedAutosave.hpp"
#include "ScriptedBell.hpp"
#include "ScriptedBookmarks.hpp"
#include "ScriptedClipboard.hpp"
#include "ScriptedClock.hpp"
#include "ScriptedCodePages.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedFolderBookmarks.hpp"
#include "ScriptedFolders.hpp"
#include "ScriptedFonts.hpp"
#include "ScriptedHistory.hpp"
#include "ScriptedImages.hpp"
#include "ScriptedLanguageRoots.hpp"
#include "ScriptedLanguageServerSearch.hpp"
#include "ScriptedLinkOpen.hpp"
#include "ScriptedMarkdown.hpp"
#include "ScriptedPreview.hpp"
#include "ScriptedPrinter.hpp"
#include "ScriptedProjectSearch.hpp"
#include "ScriptedReveal.hpp"
#include "ScriptedSession.hpp"
#include "ScriptedSettings.hpp"
#include "ScriptedStartLists.hpp"
#include "ScriptedThemes.hpp"
#include "ScriptedUiLanguage.hpp"
#include "Session.hpp"
#include "SessionEnd.hpp"
#include "SessionTab.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "StartLists.hpp"
#include "SwitchPane.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "VisibleLines.hpp"
#include "WindowActivated.hpp"
#include "WorkCompleted.hpp"

#include <cstddef>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
using nenenib::application::FileHistory;
using nenenib::application::FileHistoryFailure;
using nenenib::application::history_forgotten;
using nenenib::application::history_limit;
using nenenib::application::history_recorded;
using nenenib::core::FilePath;

[[nodiscard]] FilePath path_of(std::string_view text)
{
    return FilePath::parse(text).value();
}

[[nodiscard]] FileHistory history_of(const std::vector<std::string_view> &texts)
{
    FileHistory history;
    for (const std::string_view text : texts)
    {
        history.files.push_back(path_of(text));
    }
    return history;
}

// 履歴のパスを `|` でつないだ文字列（順と中身を 1 回の比較で見る）。
[[nodiscard]] std::string joined(const FileHistory &history)
{
    std::string text;
    for (const FilePath &path : history.files)
    {
        if (!text.empty())
        {
            text += '|';
        }
        text += path.text();
    }
    return text;
}

// 新しい順に C:\0.txt … C:\{count-1}.txt。
[[nodiscard]] FileHistory numbered(std::size_t count)
{
    FileHistory history;
    for (std::size_t index = 0; index < count; ++index)
    {
        history.files.push_back(path_of(std::format("C:\\{}.txt", index)));
    }
    return history;
}

void verify_recorded_order()
{
    const ScriptedFiles files;
    const auto first = history_recorded(FileHistory{}, path_of("C:\\a.txt"), files);
    expect(joined(first) == "C:\\a.txt", "recording into an empty history leaves one file");
    const auto front =
        history_recorded(history_of({"C:\\a.txt", "C:\\b.txt"}), path_of("C:\\c.txt"), files);
    expect(joined(front) == "C:\\c.txt|C:\\a.txt|C:\\b.txt",
           "a new file goes to the front and the rest keep their order");
    const auto moved = history_recorded(history_of({"C:\\a.txt", "C:\\b.txt", "C:\\c.txt"}),
                                        path_of("C:\\b.txt"), files);
    expect(joined(moved) == "C:\\b.txt|C:\\a.txt|C:\\c.txt",
           "a file already in the history moves to the front once");
    const auto again =
        history_recorded(history_of({"C:\\a.txt", "C:\\b.txt"}), path_of("C:\\a.txt"), files);
    expect(joined(again) == "C:\\a.txt|C:\\b.txt", "recording the newest file changes nothing");
}

void verify_recorded_same_file()
{
    ScriptedFiles files;
    files.treat_as_same("C:\\Work\\A.txt", "C:\\work\\a.txt");
    const auto recorded = history_recorded(history_of({"C:\\b.txt", "C:\\work\\a.txt"}),
                                           path_of("C:\\Work\\A.txt"), files);
    expect(joined(recorded) == "C:\\Work\\A.txt|C:\\b.txt",
           "the same file in another case is kept once, under the recorded spelling");
    const auto doubled =
        history_recorded(history_of({"C:\\work\\a.txt", "C:\\b.txt", "C:\\Work\\A.txt"}),
                         path_of("C:\\c.txt"), files);
    expect(doubled.files.size() == 4,
           "recording another file does not merge entries it was not asked about");
}

void verify_recorded_limit()
{
    const ScriptedFiles files;
    const auto full = history_recorded(numbered(history_limit), path_of("C:\\new.txt"), files);
    expect(full.files.size() == history_limit, "a full history stays at the limit");
    expect(full.files.front().text() == "C:\\new.txt" && full.files.at(1).text() == "C:\\0.txt" &&
               full.files.back().text() == std::format("C:\\{}.txt", history_limit - 2),
           "the oldest file is cut and the order of the rest is kept");
    const auto over = history_recorded(numbered(history_limit + 5), path_of("C:\\x.txt"), files);
    expect(over.files.size() == history_limit, "a history longer than the limit is cut to it");
    const auto inside = history_recorded(numbered(history_limit), path_of("C:\\42.txt"), files);
    expect(inside.files.size() == history_limit && inside.files.front().text() == "C:\\42.txt" &&
               inside.files.back().text() == std::format("C:\\{}.txt", history_limit - 1),
           "moving a file inside a full history cuts nothing");
    expect(history_limit == 100, "the history keeps 100 files (ADR 0060 decision 8)");
}

void verify_forgotten()
{
    ScriptedFiles files;
    const auto removed = history_forgotten(history_of({"C:\\a.txt", "C:\\b.txt", "C:\\c.txt"}),
                                           path_of("C:\\b.txt"), files);
    expect(joined(removed) == "C:\\a.txt|C:\\c.txt", "a forgotten file leaves the history");
    const auto absent =
        history_forgotten(history_of({"C:\\a.txt", "C:\\c.txt"}), path_of("C:\\z.txt"), files);
    expect(joined(absent) == "C:\\a.txt|C:\\c.txt", "forgetting an absent file changes nothing");
    files.treat_as_same("C:\\A.txt", "C:\\a.txt");
    const auto cased = history_forgotten(history_of({"C:\\a.txt", "C:\\b.txt", "C:\\A.txt"}),
                                         path_of("C:\\A.txt"), files);
    expect(joined(cased) == "C:\\b.txt", "every spelling of the same file is forgotten");
    const auto emptied = history_forgotten(FileHistory{}, path_of("C:\\a.txt"), files);
    expect(emptied.files.empty(), "forgetting in an empty history is empty");
}

void verify_scripted_round_trip()
{
    ScriptedHistory history;
    const auto empty = history.read();
    expect(empty.has_value() && empty.value().files.empty(),
           "the stand-in reads an empty history by default");
    expect(history.write(history_of({"C:\\a.txt", "C:\\b.txt"})).has_value(),
           "the stand-in accepts a write");
    const auto back = history.read();
    expect(back.has_value() && joined(back.value()) == "C:\\a.txt|C:\\b.txt",
           "the next read returns what was written");
    expect(joined(history.written().value_or(FileHistory{})) == "C:\\a.txt|C:\\b.txt",
           "the stand-in remembers the written history");
    history.fail(FileHistoryFailure::unwritable);
    const auto refused = history.write(history_of({"C:\\c.txt"}));
    expect(!refused && refused.error() == FileHistoryFailure::unwritable,
           "a scripted write failure is returned");
    const auto kept = history.read();
    expect(kept.has_value() && joined(kept.value()) == "C:\\a.txt|C:\\b.txt",
           "a failed write leaves the previous history");
    expect(history.reads() == 3 && history.writes() == 2, "reads and writes are counted");
    ScriptedHistory broken{HistoryReading{std::unexpected(FileHistoryFailure::malformed)}};
    const auto failed = broken.read();
    expect(!failed && failed.error() == FileHistoryFailure::malformed,
           "a scripted read failure is returned");
}

// ---------------------------------------------------------------- 閉じたときに記録する（決定 8）

using nenenib::application::CloseTab;
using nenenib::application::EditorController;
using nenenib::application::EditorFrame;
using nenenib::application::EditorPorts;
using nenenib::application::EndSession;
using nenenib::application::InsertText;
using nenenib::application::NewTab;
using nenenib::application::OpenDocument;
using nenenib::application::SaveDocument;
using nenenib::application::Session;
using nenenib::application::SessionEnd;
using nenenib::application::SessionTab;
using nenenib::application::SwitchTab;
using nenenib::application::VisibleLines;

[[nodiscard]] OpenDocument work_open(char name)
{
    return OpenDocument{path_of("C:\\work\\" + std::string(1, name) + ".txt")};
}

// a.txt b.txt c.txt はどれも 1 行目がファイルの名前。
void hold_work(ScriptedFiles &files)
{
    for (const char name : {'a', 'b', 'c'})
    {
        files.hold_at("C:\\work\\" + std::string(1, name) + ".txt", Bytes{std::string(1, name)});
    }
}

// a.txt b.txt c.txt の読みに印を添える（ADR 0202 の決定
// 1）。起動・開く・切り替え・新しいタブ・打鍵・ 名前を付けた保存・枠の道は印を読む口 stamp
// を呼ばない（決定 9）。
void stamp_work(ScriptedDocumentReads &reads)
{
    for (const char name : {'a', 'b', 'c'})
    {
        reads.stamp_at("C:\\work\\" + std::string(1, name) + ".txt",
                       nenenib::application::FileStamp{1, 1});
    }
}

void open_work(Editing &editing, std::string_view names)
{
    for (const char name : names)
    {
        applied(editing.controller(), work_open(name));
    }
}

// 最後に書いた履歴を `|` でつないで読む（読みの回数を増やさない）。
[[nodiscard]] std::string recorded(const ScriptedHistory &history)
{
    return joined(history.written().value_or(FileHistory{}));
}

[[nodiscard]] std::string notice_of(const EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string("none");
}

// パスのあるタブを閉じると、読んで先頭へ足して 1 回書く。無題と最後の 1 本は書かない。
void verify_close_records()
{
    Editing editing;
    hold_work(editing.files());
    applied(editing.controller(), VisibleLines{3});
    open_work(editing, "abc");
    editing.history().serve(history_of({"C:\\old.txt"}));
    applied(editing.controller(), CloseTab{0});
    expect(editing.history().reads() == 1 && editing.history().writes() == 1 &&
               recorded(editing.history()) == "C:\\work\\a.txt|C:\\old.txt",
           "closing a parked file tab records it in front of the history once");
    applied(editing.controller(), CloseTab{1});
    expect(editing.history().writes() == 2 &&
               recorded(editing.history()) == "C:\\work\\c.txt|C:\\work\\a.txt|C:\\old.txt" &&
               editing.controller().frame().tabs.size() == 1,
           "closing the active file tab records it the same way");
    applied(editing.controller(), CloseTab{0});
    expect(editing.history().writes() == 2 && editing.controller().frame().closing,
           "the last tab only asks to close the window and records nothing yet");
    Editing untitled;
    applied(untitled.controller(), InsertText{"x"});
    applied(untitled.controller(), NewTab{});
    applied(untitled.controller(), CloseTab{0});
    applied(untitled.controller(), CloseTab{0});
    expect(untitled.history().reads() == 0 && untitled.history().writes() == 0,
           "closing untitled tabs neither reads nor writes the history");
    Editing outside;
    applied(outside.controller(), CloseTab{5});
    expect(outside.history().reads() == 0 && outside.history().writes() == 0,
           "a tab outside the band does nothing");
}

[[nodiscard]] SessionReading three_listed()
{
    const auto tab = [](char name, std::size_t rank)
    {
        return SessionTab{
            path_of("C:\\work\\" + std::string(1, name) + ".txt"),
            nenenib::core::TextPosition{nenenib::core::LineNumber{1}, nenenib::core::Column{1}},
            nenenib::core::LineNumber{1}, rank};
    };
    return SessionReading{
        std::optional<Session>{Session{{tab('a', 1), tab('b', 0), tab('c', 2)}, 1}}};
}

// 窓を閉じると、パスのあるタブを使った順の古いほうから記録して、最後に見ていたタブが先頭になる。
// まだ読んでいないタブも入る。最後の 1 本を閉じたときはその 1 本（決定 8）。
void verify_end_session_records()
{
    Editing editing;
    hold_work(editing.files());
    applied(editing.controller(), VisibleLines{3});
    open_work(editing, "abc");
    applied(editing.controller(), SwitchTab{0});
    applied(editing.controller(), NewTab{});
    applied(editing.controller(), SwitchTab{0});
    applied(editing.controller(), EndSession{SessionEnd::window_closed});
    expect(editing.history().reads() == 1 && editing.history().writes() == 1 &&
               editing.session().writes() == 1 &&
               recorded(editing.history()) == "C:\\work\\a.txt|C:\\work\\c.txt|C:\\work\\b.txt",
           "closing the window records every file tab with the last viewed one first");
    Editing restored(three_listed(), hold_work);
    applied(restored.controller(), EndSession{SessionEnd::window_closed});
    expect(recorded(restored.history()) == "C:\\work\\b.txt|C:\\work\\a.txt|C:\\work\\c.txt" &&
               restored.files().reads() == 1,
           "tabs not read yet are recorded too, without reading them");
    Editing last;
    hold_work(last.files());
    open_work(last, "ab");
    applied(last.controller(), EndSession{SessionEnd::last_tab_closed});
    expect(last.history().writes() == 1 && recorded(last.history()) == "C:\\work\\b.txt",
           "closing the last tab records that one file");
    Editing blank;
    applied(blank.controller(), EndSession{SessionEnd::last_tab_closed});
    applied(blank.controller(), EndSession{SessionEnd::window_closed});
    expect(blank.history().reads() == 0 && blank.history().writes() == 0 &&
               blank.session().writes() == 2,
           "an untitled window writes its list but neither reads nor writes the history");
}

// 書けなくても読めなくても、状態も知らせも変わらない。読めなければ空の履歴から書く（決定 8）。
void verify_record_failures()
{
    Editing editing;
    hold_work(editing.files());
    applied(editing.controller(), VisibleLines{3});
    open_work(editing, "abc");
    editing.history().fail(FileHistoryFailure::unwritable);
    const EditorFrame closed = editing.controller().apply_frame(CloseTab{2});
    expect(editing.history().writes() == 1 && !editing.history().written().has_value() &&
               closed.tabs.size() == 2 && closed.active_tab == 1 && notice_of(closed) == "none" &&
               !closed.document.last_failure.has_value(),
           "a failed history write changes neither the tabs nor the notices");
    const EditorFrame ended =
        editing.controller().apply_frame(EndSession{SessionEnd::window_closed});
    expect(ended.tabs.size() == 2 && notice_of(ended) == "none" && editing.session().writes() == 1,
           "a failed history write at the end still writes the list once");
    editing.history().fail(std::nullopt);
    editing.history().serve(HistoryReading{std::unexpected(FileHistoryFailure::malformed)});
    applied(editing.controller(), CloseTab{0});
    expect(recorded(editing.history()) == "C:\\work\\a.txt",
           "an unreadable history is rewritten from the closed file");
}

// 起動引数のファイルで起動する道は、履歴・同じフォルダ・自動退避・ベル・Markdown・ファイル操作
// （#1014）・外の変更の印の口に触れない（起動の表示の間の前面化を含む）。起動画面が無ければ最初の
// frame の合図でも読みを頼まない（ADR 0172 の 決定 3）。
void verify_quiet_start_with_files()
{
    Editing editing(SessionReading{std::nullopt}, {work_open('a'), work_open('b')},
                    [](ScriptedFiles &files, ScriptedDocumentReads &reads)
                    {
                        hold_work(files);
                        stamp_work(reads);
                    });
    auto &controller = editing.controller();
    // 起動の表示の間（最初の frame の合図の前・ShowWindow）の前面化は、読んだばかりの文書の印を
    // 確かめない（ADR 0202 の追補 4）。
    applied(controller, nenenib::application::WindowActivated{});
    applied(controller, nenenib::application::FirstFramePresented{});
    expect(controller.frame().tabs.size() == 2 && editing.history().reads() == 0 &&
               editing.history().writes() == 0 && editing.folders().requests().empty() &&
               editing.folders().collects() == 0 && editing.autosave().touches() == 0 &&
               editing.fonts().lists() == 0 && editing.bell().rings() == 0 &&
               editing.markdown().requests().empty() && editing.markdown().collects() == 0 &&
               editing.language_server().touches() == 0 && editing.wall_clock().calls() == 0 &&
               editing.printer().jobs().empty() && editing.shell_registration().touches() == 0 &&
               editing.images().touches() == 0 && editing.start_lists().touches() == 0 &&
               editing.previews().touches() == 0 && editing.links().touches() == 0 &&
               editing.language_roots().touches() == 0 &&
               editing.language_server_search().touches() == 0 &&
               editing.folder_bookmarks().touches() == 0 && editing.files().folder_checks() == 0 &&
               editing.window_placement().reads() == 1 &&
               editing.window_placement().writes() == 0 && editing.file_entries().touches() == 0 &&
               editing.snippets().touches() == 1 && editing.stamps().checks() == 0 &&
               editing.stamps().collects() == 0,
           "start with files: one window.v1 read, one snippet read after the first frame, no "
           "outside stamps");
}

// 面が出ていても、開く・切り替え・新しいタブ・打鍵・保存はフォルダの entries を頼まない
// （ADR 0162 の決定 5）。explorer=on と root の設定で起動すると、constructor の sync_explorer が
// ルートを 1 回頼む。その答えの前に Ctrl+P の面を開いて閉じると控えが捨てられ、ルートは
// 「開いていて読んでいない」まま port が空く。この状態で打てば、誤って頼む道は 2 回目を出す。
void verify_quiet_explorer()
{
    auto settings = nenenib::core::default_editor_settings();
    settings.explorer = true;
    settings.root = path_of("C:\\work");
    Editing editing(settings);
    hold_work(editing.files());
    auto &controller = editing.controller();
    applied(controller, VisibleLines{3});
    open_work(editing, "a");
    applied(controller, nenenib::application::OpenCommandPalette{});
    applied(controller, nenenib::application::CancelCommand{});
    const auto waiting = editing.folders().entry_requests();
    open_work(editing, "b");
    applied(controller, SwitchTab{0});
    applied(controller, NewTab{});
    applied(controller, InsertText{"typed"});
    applied(controller,
            SaveDocument{path_of("C:\\work\\new.txt"), nenenib::core::TextEncoding::utf8});
    expect(waiting == 1 && editing.folders().entry_requests() == 1,
           "with a folder waiting and the port idle, opening, switching, new tabs, typing and "
           "saving never list the folder's entries");
    applied(controller, nenenib::application::WorkCompleted{});
    expect(editing.folders().entry_requests() == 2,
           "the waiting folder is listed again on the next work signal");
}

// エクスプローラーの面のクリック 1 回で開いたプレビューのタブの置き換え（ADR 0179 の決定 5）は、
// 履歴を読まない・書かない・ファイルに書かない・自動退避に触れない。読みの port を頼むのは開く
// ファイルの 1 回ずつだけ。
void verify_quiet_transient_clicks()
{
    auto settings = nenenib::core::default_editor_settings();
    settings.explorer = true;
    settings.root = path_of("C:\\proj");
    Editing editing(settings);
    auto &controller = editing.controller();
    applied(controller, VisibleLines{10});
    nenenib::application::FolderBatch batch{editing.folders().requests().back().ticket,
                                            {},
                                            nenenib::application::FolderProgress::complete};
    for (const char name : std::string_view{"abc"})
    {
        const std::string file = std::string("C:\\proj\\") + name + ".txt";
        editing.files().hold_at(file, Bytes{std::string(1, name)});
        batch.entries.push_back(nenenib::application::FolderEntry{path_of(file), false, false});
    }
    editing.folders().serve(std::move(batch));
    applied(controller, nenenib::application::WorkCompleted{});
    const auto touched = editing.autosave().touches();
    for (const std::size_t row : {0U, 1U, 2U, 1U})
    {
        applied(controller, nenenib::application::PointExplorer{
                                row, nenenib::application::ExplorerPointing::pressed});
        applied(controller, nenenib::application::PointExplorer{
                                row, nenenib::application::ExplorerPointing::released});
    }
    expect(controller.frame().tabs.size() == 1 && editing.history().reads() == 0 &&
               editing.history().writes() == 0 && editing.files().written_path().empty() &&
               editing.autosave().touches() == touched && editing.reads().requests().size() == 4,
           "replacing the transient tab by clicks never touches the history, writes no file, "
           "leaves autosave alone and reads each opened file once");
}

// レビュー V-1486 の L1（#1495）: 起動画面の読みを届けて走っていない形にしてから、開く・切り替え・
// 新しいタブ・打鍵・保存・枠の道を流す。新しいタブで起動画面は出直すが、前の読みから履歴も
// ブックマークも書いていないので StartListPort を呼ばない（ADR 0172 の追補 25）。
void verify_quiet_after_start_lists()
{
    Editing editing;
    hold_work(editing.files());
    auto &controller = editing.controller();
    applied(controller, nenenib::application::FirstFramePresented{});
    editing.start_lists().serve(nenenib::application::StartLists{});
    applied(controller, nenenib::application::WorkCompleted{});
    expect(editing.start_lists().requests() == 1 && editing.start_lists().collects() == 1,
           "the start lists are asked once and arrive before the quiet paths");
    applied(controller, VisibleLines{3});
    open_work(editing, "ab");
    applied(controller, SwitchTab{1});
    applied(controller, NewTab{});
    applied(controller, SwitchTab{0});
    applied(controller, SwitchTab{2});
    applied(controller, InsertText{"typed"});
    applied(controller,
            SaveDocument{path_of("C:\\work\\new.txt"), nenenib::core::TextEncoding::utf8});
    applied(controller, InsertText{"more"});
    applied(controller, nenenib::application::SplitPane{nenenib::core::SplitLayout::vertical});
    applied(controller, nenenib::application::SwitchPane{});
    applied(controller, nenenib::application::ClosePane{});
    expect(editing.history().writes() == 0 && editing.start_lists().requests() == 1 &&
               editing.start_lists().collects() == 1 &&
               editing.language_server_search().touches() == 0,
           "with the read finished, opening, switching, new tabs, typing, saving and panes never "
           "touch the start lists nor search for language servers");
    // 表示言語の観測は起動の 1 回だけ（ADR 0123 の追補 2026-11-13 の決定 2・#1019）。
    expect(editing.ui_language().calls() == 1,
           "opening, switching, new tabs, typing, saving and panes never observe the OS language");
}

// 前回のタブを戻した起動の道（ADR 0059 の決定 6・ADR 0172 の決定 3）。
void verify_quiet_restore()
{
    Editing restored(three_listed(), hold_work);
    // 前回のタブを戻した起動は、最初の frame の合図でも起動画面の読みを頼まない（ADR 0172 の決定
    // 3）。
    applied(restored.controller(), nenenib::application::FirstFramePresented{});
    expect(restored.controller().frame().tabs.size() == 3 && restored.history().reads() == 0 &&
               restored.history().writes() == 0 && restored.folders().requests().empty() &&
               restored.folders().collects() == 0 && restored.autosave().touches() == 0 &&
               restored.fonts().lists() == 0 && restored.bell().rings() == 0 &&
               restored.markdown().requests().empty() && restored.markdown().collects() == 0 &&
               restored.language_server().touches() == 0 && restored.wall_clock().calls() == 0 &&
               restored.printer().jobs().empty() && restored.shell_registration().touches() == 0 &&
               restored.images().touches() == 0 && restored.start_lists().touches() == 0 &&
               restored.previews().touches() == 0 && restored.reveal().touches() == 0 &&
               restored.links().touches() == 0 && restored.language_roots().touches() == 0 &&
               restored.language_server_search().touches() == 0 &&
               restored.folder_bookmarks().touches() == 0 &&
               restored.window_placement().reads() == 1 &&
               restored.window_placement().writes() == 0,
           "restoring the last tabs never touches the history, the folder, autosave, the bell, "
           "the clock, the printer, the shell registration nor the preview images");
}

// 起動で `.nibrc` を読むのは窓の合図 ReadNibrc の 1 回だけで、起動では設定を書かない。開く・
// 切り替え・新しいタブ・保存・打鍵の道は読まない（ADR 0206 の決定 3・#2373）。
void verify_quiet_nibrc()
{
    Editing editing;
    hold_work(editing.files());
    auto &controller = editing.controller();
    editing.nibrc().serve("set scrolloff=2\n");
    editing.nibrc().place(true, false);
    applied(controller, nenenib::application::FirstFramePresented{});
    const std::size_t before = editing.nibrc().reads();
    applied(controller, nenenib::application::ReadNibrc{});
    applied(controller, VisibleLines{3});
    open_work(editing, "ab");
    applied(controller, work_open('a'));
    applied(controller, SwitchTab{1});
    applied(controller, NewTab{});
    applied(controller, InsertText{"typed"});
    applied(controller,
            SaveDocument{path_of("C:\\work\\nibrc.txt"), nenenib::core::TextEncoding::utf8});
    applied(controller, nenenib::application::ReadNibrc{});
    expect(before == 0 && editing.nibrc().reads() == 1 && editing.nibrc().finds() == 0 &&
               editing.nibrc().rewrites() == 0 && editing.settings().writes() == 0,
           ".nibrc is read once by the start signal, the start writes no settings, and opening, "
           "switching, new tabs, typing and saving never read it again");
    expect(editing.typing_sound().touches() == 0,
           "with the typing sound off (the default) the same paths never touch its port");
}

// 起動・開く・切り替え・新しいタブ・保存・打鍵の道では、履歴を読まない・書かない（D24・決定 8）。
void verify_quiet_paths()
{
    verify_quiet_start_with_files();
    verify_quiet_restore();
    Editing editing;
    hold_work(editing.files());
    // 開いた文書は印を持つ（ADR 0202 の決定 1）。stamp を呼ぶのは印のある文書の保存の 1
    // 回だけ（決定 9）。
    stamp_work(editing.reads());
    auto &controller = editing.controller();
    // 起動の問いの前の一覧 1 回だけが、起動の道で自動退避に触れる（ADR 0137 の決定 7）。
    expect(controller.autosave_remnants().empty() && editing.autosave().remnant_reads() == 1 &&
               editing.autosave().touches() == 1,
           "the start lists the autosave remnants once and touches nothing else");
    // 何も書いていない無題の起動は、最初の frame の合図で起動画面の読みを 1 回だけ頼む。以後の道は
    // 頼み直さない（新しいタブで起動画面が出直しても、読みが走っていて前の読みから履歴もブック
    // マークも書いていない・ADR 0172 の決定 3 と追補 25）。
    expect(editing.snippets().touches() == 0, "the start before the first frame reads no snippets");
    applied(controller, nenenib::application::FirstFramePresented{});
    applied(controller, VisibleLines{3});
    open_work(editing, "ab");
    applied(controller, work_open('a'));
    // 開く道だけが読みの port を頼む（ADR 0159 の決定 10）。切り替え・新しいタブ・打鍵・保存・枠は
    // 頼まない。
    const std::size_t read_requests = editing.reads().requests().size();
    applied(controller, SwitchTab{1});
    applied(controller, NewTab{});
    applied(controller, InsertText{"typed"});
    applied(controller,
            SaveDocument{path_of("C:\\work\\new.txt"), nenenib::core::TextEncoding::utf8});
    applied(controller, InsertText{"more"});
    // 枠を分ける・同じ文書の枠を移る・閉じるの道も同じ（ADR 0148）。
    applied(controller, nenenib::application::SplitPane{nenenib::core::SplitLayout::vertical});
    applied(controller, nenenib::application::SwitchPane{});
    applied(controller, nenenib::application::ClosePane{});
    expect(editing.history().reads() == 0 && editing.history().writes() == 0 &&
               editing.folders().requests().empty() && editing.folders().collects() == 0 &&
               editing.autosave().touches() == 1 && editing.autosave().collects() == 0 &&
               editing.fonts().lists() == 0 && editing.bell().rings() == 0 &&
               editing.markdown().requests().empty() && editing.markdown().collects() == 0 &&
               editing.clipboard().html_reads() == 0 && editing.clipboard().reads() == 0 &&
               read_requests == 2 && editing.reads().requests().size() == read_requests &&
               editing.language_server().touches() == 0 && editing.wall_clock().calls() == 0 &&
               editing.printer().jobs().empty() && editing.shell_registration().touches() == 0 &&
               editing.images().touches() == 0 && editing.start_lists().requests() == 1 &&
               editing.start_lists().collects() == 0 && editing.project_search().touches() == 0 &&
               editing.previews().touches() == 0 && editing.reveal().touches() == 0 &&
               editing.links().touches() == 0 && editing.language_roots().touches() == 0 &&
               editing.language_server_search().touches() == 0 &&
               editing.folder_bookmarks().touches() == 0 && editing.files().folder_checks() == 0 &&
               editing.files().stamp_checks() == 0 && editing.window_placement().reads() == 1 &&
               editing.window_placement().writes() == 0 && editing.snippets().requests() == 1 &&
               editing.snippets().touches() == 1 && editing.stamps().checks() == 0 &&
               editing.stamps().collects() == 0,
           "opening, switching, new tabs, saving and typing never touch the history, the folder, "
           "autosave, the bell, the clipboard, the language server (lsp off), the clock, the "
           "printer, the preview images, the explorer reveal, the outside stamps nor the snippet "
           "folder (read once after the first frame), and only opening asks the read port");
    verify_quiet_explorer();
    verify_quiet_transient_clicks();
    verify_quiet_after_start_lists();
}
} // namespace

void verify_history_contracts()
{
    verify_recorded_order();
    verify_recorded_same_file();
    verify_recorded_limit();
    verify_forgotten();
    verify_scripted_round_trip();
    verify_close_records();
    verify_end_session_records();
    verify_record_failures();
    verify_quiet_paths();
    verify_quiet_nibrc();
}

void verify_history_scope()
{
    verify_history_contracts();
}
} // namespace nenenib::tests
