// Issue #1014（ADR 0204）: エクスプローラーのファイル操作の application の契約 `--explorer-files`。
// 面の鍵 a A r F2 d Delete と F1 の RunExplorerAction が 1 本の入口へ来ること、名前の入力行の
// 3 値・ごみ箱の y / n の問い、作ったファイルを開く・名前の変更にタブが付いて行く・ごみ箱へ
// 送った後のタブの片付け（保存済みは閉じ、未保存は残す・最後の 1 枚は無題を置く）、操作の後の
// 親フォルダの読み直しと行の選び、失敗の 1 行、静かな道（起動・開く・切り替え・保存・打鍵は
// FileEntryPort を呼ばない）を見る。port はどれも替え玉で、時刻・スレッド・OS には触れない。
#include "AutosaveTick.hpp"
#include "CancelCommand.hpp"
#include "ChooseContextMenu.hpp"
#include "CloseTab.hpp"
#include "Column.hpp"
#include "CommandEdit.hpp"
#include "CommandText.hpp"
#include "ComposeText.hpp"
#include "Composition.hpp"
#include "ContextMenu.hpp"
#include "ContextMenuKind.hpp"
#include "ContextMenuView.hpp"
#include "DiskState.hpp"
#include "DisplayLanguage.hpp"
#include "EditCommand.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorOperation.hpp"
#include "EditorSettings.hpp"
#include "ExplorerAction.hpp"
#include "ExplorerKey.hpp"
#include "ExplorerKeyKind.hpp"
#include "ExplorerPointing.hpp"
#include "ExplorerView.hpp"
#include "FileEntryFailure.hpp"
#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "FolderBatch.hpp"
#include "FolderEntry.hpp"
#include "FolderProgress.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InputLinePrompt.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "NewTab.hpp"
#include "Offset.hpp"
#include "OpenDocument.hpp"
#include "OpenExplorerMenu.hpp"
#include "OutsideChange.hpp"
#include "OutsideQuestion.hpp"
#include "PasteCommand.hpp"
#include "PointExplorer.hpp"
#include "RunExplorerAction.hpp"
#include "SaveDocument.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "ScriptedFileEntries.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedFolders.hpp"
#include "SelectEditMode.hpp"
#include "Session.hpp"
#include "SessionTab.hpp"
#include "SubmitCommand.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "ToggleExplorer.hpp"
#include "TrashOutcome.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WindowActivated.hpp"
#include "WorkCompleted.hpp"

#include <array>
#include <cstddef>
#include <expected>
#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;
using app::ExplorerKey;
using app::ExplorerKeyKind;
using app::FolderProgress;

constexpr std::string_view project = "C:\\proj";
constexpr std::string_view notes_path = "C:\\proj\\notes.txt";

[[nodiscard]] core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

[[nodiscard]] SettingsReading shown_at(std::string_view root)
{
    auto settings = core::default_editor_settings();
    settings.explorer = true;
    settings.root = path_of(root);
    return settings;
}

[[nodiscard]] std::string message_of(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string("-");
}

[[nodiscard]] std::optional<core::InputLinePrompt> prompt_of(const app::EditorFrame &frame)
{
    return frame.command_line.has_value() ? std::optional{frame.command_line.value().prompt}
                                          : std::nullopt;
}

[[nodiscard]] std::string line_of(const app::EditorFrame &frame)
{
    return frame.command_line.has_value() ? frame.command_line.value().text : std::string("-");
}

[[nodiscard]] std::optional<std::size_t> selected_of(const app::EditorFrame &frame)
{
    return frame.explorer.value_or(app::ExplorerView{}).selected;
}

[[nodiscard]] app::FolderEntry entry_of(std::string_view path, bool folder)
{
    return app::FolderEntry{path_of(path), folder, false};
}

app::EditorFrame deliver(Editing &editing, std::initializer_list<app::FolderEntry> entries)
{
    app::FolderBatch batch{
        editing.folders().requests().back().ticket, {}, FolderProgress::complete};
    batch.entries.assign(entries.begin(), entries.end());
    editing.folders().serve(std::move(batch));
    return editing.controller().apply_frame(app::WorkCompleted{});
}

// C:\proj に src（フォルダ）・README.md・notes.txt を読んだ面（行は名前の順に
// src・notes.txt・README.md）。
void loaded_project(Editing &editing)
{
    applied(editing.controller(), app::VisibleLines{10});
    static_cast<void>(
        deliver(editing, {entry_of("C:\\proj\\src", true), entry_of("C:\\proj\\README.md", false),
                          entry_of("C:\\proj\\notes.txt", false)}));
}

app::EditorFrame key(Editing &editing, ExplorerKeyKind kind)
{
    return editing.controller().apply_frame(ExplorerKey{kind});
}

app::EditorFrame typed(Editing &editing, std::string_view text)
{
    return editing.controller().apply_frame(app::CommandText{std::string(text)});
}

app::EditorFrame entered(Editing &editing)
{
    return editing.controller().apply_frame(app::SubmitCommand{});
}

// 面の行 row を選ぶ（Home で先頭へ行き、j を row 回）。
void select_row(Editing &editing, std::size_t row)
{
    static_cast<void>(key(editing, ExplorerKeyKind::home));
    for (std::size_t step = 0; step < row; ++step)
    {
        static_cast<void>(key(editing, ExplorerKeyKind::j));
    }
}

// 行 row のファイルを Enter で開く（読む中身を先に置く）。
void open_row(Editing &editing, std::size_t row, std::string_view path)
{
    editing.files().hold_at(std::string(path), Bytes{"text"});
    select_row(editing, row);
    static_cast<void>(key(editing, ExplorerKeyKind::enter));
}

// a
// はファイルの行の親（ルート）に作り、作ったファイルを開く。親を読み直し、届いたら新しい行を選ぶ。
void verify_new_file()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    select_row(editing, 1);
    const auto opened = key(editing, ExplorerKeyKind::a);
    expect(prompt_of(opened) == std::optional{core::InputLinePrompt::explorer_new_file} &&
               line_of(opened).empty(),
           "a opens the empty new file line");
    editing.files().hold_at("C:\\proj\\a.txt", Bytes{""});
    static_cast<void>(typed(editing, "a.txt"));
    const auto listed = editing.folders().entry_requests();
    const auto made = entered(editing);
    expect(editing.file_entries().created_files() == std::vector<std::string>{"C:\\proj\\a.txt"} &&
               !prompt_of(made).has_value() && made.document.title.text() == "a.txt" &&
               !made.explorer.value_or(app::ExplorerView{}).focused,
           "Enter creates the file beside the chosen file, opens it and gives the text the focus");
    expect(editing.folders().entry_requests() == listed + 1 &&
               editing.folders().requests().back().folder == path_of(project),
           "the parent folder is listed again once");
    const auto arrived = deliver(
        editing, {entry_of("C:\\proj\\src", true), entry_of("C:\\proj\\a.txt", false),
                  entry_of("C:\\proj\\README.md", false), entry_of("C:\\proj\\notes.txt", false)});
    expect(selected_of(arrived) == std::optional<std::size_t>{1},
           "the new row is selected when the listing arrives");
}

// 同じ名前の、まだ 1 度も書いていないタブが在るときの a（#2251 のレビュー m1）。自分で作った
// 0 バイトのファイルなので、続く `:w` は「外で書き換わった」と聞かず、知らせも出さない。
void verify_new_file_over_unwritten()
{
    for (const std::string_view typed_text : {"", "mine"})
    {
        Editing editing(shown_at(project));
        editing.files().hold_folder("C:\\proj");
        static_cast<void>(run_ex(editing.controller(), "tabe C:\\proj\\a.txt"));
        if (!typed_text.empty())
        {
            applied(editing.controller(), app::InsertText{std::string(typed_text)});
        }
        loaded_project(editing);
        select_row(editing, 1);
        static_cast<void>(key(editing, ExplorerKeyKind::a));
        static_cast<void>(typed(editing, "a.txt"));
        constexpr app::FileStamp made_stamp{0, 500};
        editing.files().hold_at("C:\\proj\\a.txt", Bytes{""});
        editing.files().hold_stamp("C:\\proj\\a.txt", made_stamp);
        editing.reads().stamp_at("C:\\proj\\a.txt", made_stamp);
        const auto made = entered(editing);
        expect(made.document.path == std::optional{path_of("C:\\proj\\a.txt")} &&
                   vim_body(made) == typed_text &&
                   made.tabs.at(made.active_tab).disk == app::DiskState::agreed &&
                   message_of(made) == "-",
               "a file made here over its unwritten tab agrees with the disk and says nothing");
        static_cast<void>(run_ex(editing.controller(), "w"));
        expect(editing.files().writes() == 1 &&
                   !editing.controller().delivery().outside_question.has_value(),
               "the next save of a file made here does not ask");
    }
}

// 作った直後の印が 0 バイトでなければ、間に外の道具が書いた物なので合わせない。次の `:w` は聞く。
void verify_new_file_written_in_between()
{
    Editing editing(shown_at(project));
    editing.files().hold_folder("C:\\proj");
    static_cast<void>(run_ex(editing.controller(), "tabe C:\\proj\\a.txt"));
    applied(editing.controller(), app::InsertText{"mine"});
    loaded_project(editing);
    select_row(editing, 1);
    static_cast<void>(key(editing, ExplorerKeyKind::a));
    static_cast<void>(typed(editing, "a.txt"));
    editing.files().hold_at("C:\\proj\\a.txt", Bytes{"theirs"});
    editing.files().hold_stamp("C:\\proj\\a.txt", app::FileStamp{6, 500});
    const auto made = entered(editing);
    expect(made.tabs.at(made.active_tab).disk == app::DiskState::unwritten &&
               vim_body(made) == "mine",
           "a file already written by another tool is not taken as the one made here");
    static_cast<void>(run_ex(editing.controller(), "w"));
    expect(editing.files().writes() == 0 &&
               editing.controller().delivery().outside_question.has_value(),
           "the next save asks about it");
}

// 面のクリックが、外で後から出来たファイルの未変更のタブへ着地したら読む（レビュー m1）。
void verify_click_over_unwritten()
{
    Editing editing(shown_at(project));
    editing.files().hold_folder("C:\\proj");
    static_cast<void>(run_ex(editing.controller(), "tabe C:\\proj\\notes.txt"));
    applied(editing.controller(), app::NewTab{});
    loaded_project(editing);
    editing.files().hold_at("C:\\proj\\notes.txt", Bytes{"theirs"});
    editing.files().hold_stamp("C:\\proj\\notes.txt", app::FileStamp{6, 500});
    applied(editing.controller(), app::PointExplorer{1, app::ExplorerPointing::pressed});
    const auto clicked =
        editing.controller().apply_frame(app::PointExplorer{1, app::ExplorerPointing::released});
    expect(clicked.document.title.text() == "notes.txt" && vim_body(clicked) == "theirs" &&
               clicked.tabs.at(clicked.active_tab).disk == app::DiskState::agreed,
           "a click on a file that appeared outside reads it into its unchanged tab");
}

// A はフォルダの行ならその中に作る。何も選んでいなければ設定のルート。作った後は 1 行。
void verify_new_folder()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    const auto opened = key(editing, ExplorerKeyKind::capital_a);
    expect(prompt_of(opened) == std::optional{core::InputLinePrompt::explorer_new_folder},
           "A opens the new folder line");
    static_cast<void>(typed(editing, "lib"));
    const auto made = entered(editing);
    expect(editing.file_entries().created_folders() == std::vector<std::string>{"C:\\proj\\lib"} &&
               message_of(made) == "フォルダ「lib」を作りました",
           "without a selection the folder is made in the root and one line tells it");
    select_row(editing, 0);
    static_cast<void>(key(editing, ExplorerKeyKind::capital_a));
    static_cast<void>(typed(editing, "inner"));
    static_cast<void>(entered(editing));
    expect(editing.file_entries().created_folders().back() == "C:\\proj\\src\\inner",
           "a chosen folder row makes the new folder inside it");
}

// r と F2 は今の名前を置いた「新しい名前: 」。開いているタブは付いて行く。同じ名前は何もしない。
void verify_rename()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    open_row(editing, 2, "C:\\proj\\README.md");
    const auto opened = key(editing, ExplorerKeyKind::r);
    expect(prompt_of(opened) == std::optional{core::InputLinePrompt::explorer_rename} &&
               line_of(opened) == "README.md",
           "r opens the rename line with the current name");
    static_cast<void>(entered(editing));
    expect(editing.file_entries().renamed().empty(), "the same name renames nothing");
    static_cast<void>(key(editing, ExplorerKeyKind::f2));
    for (std::size_t erased = 0; erased < std::string_view("README.md").size(); ++erased)
    {
        applied(editing.controller(), app::EditCommand{core::CommandEdit::backspace});
    }
    static_cast<void>(typed(editing, "READ.md"));
    const auto renamed = entered(editing);
    expect(editing.file_entries().renamed().size() == 1 &&
               editing.file_entries().renamed().back().second == "C:\\proj\\READ.md" &&
               renamed.document.title.text() == "READ.md" &&
               renamed.document.path == std::optional{path_of("C:\\proj\\READ.md")} &&
               message_of(renamed) == "名前を「READ.md」に変えました",
           "F2 renames like r and the open tab follows the new path");
    // 在る名前への変更は打った名前を言い、ほかの失敗は変える前の名前を言う（#2260）。
    std::string original;
    const auto refused_rename = [&](app::FileEntryFailure failure, std::string_view name)
    {
        editing.file_entries().refuse(failure);
        original = line_of(key(editing, ExplorerKeyKind::f2));
        for (std::size_t erased = 0; erased < original.size(); ++erased)
        {
            applied(editing.controller(), app::EditCommand{core::CommandEdit::backspace});
        }
        static_cast<void>(typed(editing, name));
        return entered(editing);
    };
    const auto taken = refused_rename(app::FileEntryFailure::already_exists, "notes.txt");
    expect(message_of(taken) == "「notes.txt」は既にあります" && original != "notes.txt" &&
               taken.document.title.text() == "READ.md",
           "a rename onto an existing name names the typed name and keeps the tab");
    const auto busy = refused_rename(app::FileEntryFailure::in_use, "other.md");
    expect(message_of(busy) == "「" + original + "」はほかのアプリが使っています" &&
               original != "other.md" && !original.empty() && original != "-",
           "a rename refused for the entry itself names the entry");
}

// 名前の変更の後も実体の名前は付いて行く（ADR 0056 の 2026-12-18 の追補・#2352）。新しい名前を
// 別の綴りで開くと動いたタブへ移り、古い名前の実体を指す読みとは同じと見ない。
void verify_rename_keeps_identity()
{
    Editing editing(shown_at(project));
    editing.reads().identity_at("C:\\proj\\README.md", "C:\\proj\\README.md");
    loaded_project(editing);
    open_row(editing, 2, "C:\\proj\\README.md");
    static_cast<void>(key(editing, ExplorerKeyKind::f2));
    for (std::size_t erased = 0; erased < std::string_view("README.md").size(); ++erased)
    {
        applied(editing.controller(), app::EditCommand{core::CommandEdit::backspace});
    }
    static_cast<void>(typed(editing, "READ.md"));
    const auto renamed = entered(editing);
    const auto opened_alias = [&](std::string_view identity)
    {
        Bytes bytes{"text"};
        editing.files().hold_at("C:\\alias\\READ.md", std::move(bytes));
        editing.reads().identity_at("C:\\alias\\READ.md", std::string(identity));
        return editing.controller().apply_frame(app::OpenDocument{path_of("C:\\alias\\READ.md")});
    };
    const auto moved = opened_alias("C:\\proj\\READ.md");
    expect(moved.tabs.size() == renamed.tabs.size() &&
               moved.document.path == std::optional{path_of("C:\\proj\\READ.md")},
           "after a rename, the new name under another spelling moves to the renamed tab");
    const auto apart = opened_alias("C:\\proj\\README.md");
    expect(apart.tabs.size() == renamed.tabs.size() + 1,
           "the old name's identity no longer matches the renamed tab");
}

// 名前の変更の後の自動退避（レビュー m-4）: 動いたタブは退避の帳面から外れ、次の合図で新しい
// パスの写しを書く（復元が写しのパスでタブを作るので、古いパスの写しを残さない）。
void verify_rename_autosave()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    open_row(editing, 1, "C:\\proj\\notes.txt");
    applied(editing.controller(), app::InsertText{"draft "});
    applied(editing.controller(), app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 1 &&
               editing.autosave().stored().back().path == std::optional{path_of(notes_path)},
           "the unsaved tab is backed up under its path");
    select_row(editing, 1);
    static_cast<void>(key(editing, ExplorerKeyKind::r));
    for (std::size_t erased = 0; erased < std::string_view("notes.txt").size(); ++erased)
    {
        applied(editing.controller(), app::EditCommand{core::CommandEdit::backspace});
    }
    static_cast<void>(typed(editing, "memo.txt"));
    static_cast<void>(entered(editing));
    applied(editing.controller(), app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 2 &&
               editing.autosave().stored().back().path ==
                   std::optional{path_of("C:\\proj\\memo.txt")},
           "the next tick backs the renamed tab up again under the new path");
    applied(editing.controller(), app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 2, "a later tick keeps the new backup");
}

// 未保存の notes.txt を退避してから、名前を memo.txt に変える（tick はまだ来ない）。返すのは
// タブの帯の位置。
[[nodiscard]] std::size_t renamed_after_backup(Editing &editing)
{
    loaded_project(editing);
    open_row(editing, 1, "C:\\proj\\notes.txt");
    applied(editing.controller(), app::InsertText{"draft "});
    applied(editing.controller(), app::AutosaveTick{});
    select_row(editing, 1);
    static_cast<void>(key(editing, ExplorerKeyKind::r));
    for (std::size_t erased = 0; erased < std::string_view("notes.txt").size(); ++erased)
    {
        applied(editing.controller(), app::EditCommand{core::CommandEdit::backspace});
    }
    static_cast<void>(typed(editing, "memo.txt"));
    return entered(editing).active_tab;
}

// 名前を変えた直後（次の tick の前）に保存・閉じるが来ても、古いパスの写しは次の tick で捨てる
// （レビュー m-B: 帳面から番号を消すと、保存済み・閉じたタブの古い写しが残り続けた）。
void verify_rename_then_save_or_close()
{
    Editing saved(shown_at(project));
    static_cast<void>(renamed_after_backup(saved));
    applied(saved.controller(),
            app::SaveDocument{path_of("C:\\proj\\memo.txt"), core::TextEncoding::utf8});
    applied(saved.controller(), app::AutosaveTick{});
    expect(saved.autosave().stored().size() == 1 && saved.autosave().discarded().size() == 1,
           "saving right after the rename discards the old backup on the next tick");
    Editing closed(shown_at(project));
    const auto position = renamed_after_backup(closed);
    // 最後の 1 本の CloseTab は窓を閉じる印だけなので（D22）、隣にタブを置いてから閉じる。
    applied(closed.controller(), app::NewTab{});
    applied(closed.controller(), app::CloseTab{position});
    applied(closed.controller(), app::AutosaveTick{});
    expect(closed.autosave().stored().size() == 1 && closed.autosave().discarded().size() == 1,
           "closing right after the rename discards the old backup on the next tick");
}

// 選んだ行が要る操作は 1 行で断る。作る場所が無ければ 1 行。名前の検査と port の失敗も 1 行。
void verify_refusals()
{
    Editing hidden;
    applied(hidden.controller(), app::RunExplorerAction{app::ExplorerAction::new_file});
    expect(message_of(hidden.controller().frame()) == "作る場所がありません",
           "with no panel, root or document folder there is no place to create");
    applied(hidden.controller(), app::RunExplorerAction{app::ExplorerAction::trash});
    expect(message_of(hidden.controller().frame()) == "左の木で行を選んでください" &&
               hidden.file_entries().touches() == 0,
           "trash without a chosen row asks for a row and touches nothing");
    Editing editing(shown_at(project));
    loaded_project(editing);
    applied(editing.controller(), app::RunExplorerAction{app::ExplorerAction::rename});
    expect(message_of(editing.controller().frame()) == "左の木で行を選んでください",
           "rename without a chosen row asks for a row");
    static_cast<void>(key(editing, ExplorerKeyKind::a));
    static_cast<void>(typed(editing, "a:b"));
    const auto bad = entered(editing);
    expect(editing.file_entries().touches() == 0 &&
               message_of(bad) == "名前に \\ / : * ? \" < > | と制御文字は使えません",
           "a forbidden character is refused before the port is called");
    static_cast<void>(key(editing, ExplorerKeyKind::a));
    static_cast<void>(typed(editing, "con"));
    expect(message_of(entered(editing)) == "「con」は Windows が予約した名前です",
           "a reserved name is refused with the name");
    editing.file_entries().refuse(app::FileEntryFailure::already_exists);
    static_cast<void>(key(editing, ExplorerKeyKind::a));
    static_cast<void>(typed(editing, "x.txt"));
    const auto exists = entered(editing);
    expect(message_of(exists) == "「x.txt」は既にあります" &&
               exists.document.title.text() != "x.txt",
           "a refused creation tells one line and opens nothing");
    static_cast<void>(key(editing, ExplorerKeyKind::a));
    const auto empty = entered(editing);
    expect(!prompt_of(empty).has_value() && editing.file_entries().created_files().size() == 1,
           "an empty name only closes the line");
}

// port の失敗の 1 行（#2281）: 名前の置き場 {0} を持つ文だけに打った名前を差し込む。表の各行は
// 失敗・文・名前を差し込むか。差し込む文は 3 言語とも {0} を持ち、差し込まない文は持たない。
void verify_refusal_lines()
{
    using Row = std::tuple<app::FileEntryFailure, core::UiMessage, bool>;
    constexpr std::array rows{
        Row{app::FileEntryFailure::already_exists, core::UiMessage::entry_already_exists, true},
        Row{app::FileEntryFailure::access_denied, core::UiMessage::entry_access_denied, true},
        Row{app::FileEntryFailure::not_found, core::UiMessage::entry_not_found, true},
        Row{app::FileEntryFailure::invalid_name, core::UiMessage::entry_invalid_name, false},
        Row{app::FileEntryFailure::in_use, core::UiMessage::entry_in_use, true},
        Row{app::FileEntryFailure::not_recyclable, core::UiMessage::entry_not_recyclable, true},
        Row{app::FileEntryFailure::recycled_permanently,
            core::UiMessage::entry_recycled_permanently, true},
        Row{app::FileEntryFailure::failed, core::UiMessage::entry_failed, true},
    };
    constexpr std::array languages{core::DisplayLanguage::japanese, core::DisplayLanguage::english,
                                   core::DisplayLanguage::simplified_chinese};
    Editing editing(shown_at(project));
    loaded_project(editing);
    for (const auto &[failure, message, named] : rows)
    {
        for (const auto language : languages)
        {
            const std::string_view text = core::ui_text(message, language);
            expect((core::first_slot_split(text).first.size() != text.size()) == named,
                   "a failure line holds the name slot exactly when the name is put in");
        }
        editing.file_entries().refuse(failure);
        static_cast<void>(key(editing, ExplorerKeyKind::a));
        static_cast<void>(typed(editing, "x"));
        const std::string expected =
            named ? core::ui_text_filled(message, core::DisplayLanguage::japanese, {"x"})
                  : std::string(core::ui_text(message, core::DisplayLanguage::japanese));
        expect(message_of(entered(editing)) == expected,
               "a refused creation puts the typed name only into a line with the name slot");
    }
}

// d と Delete は y / n の問い。y でだけ送り、n と Esc はやめる。ほかのキー（文字・Enter・行の
// 編集・貼り付け・Vim の鍵）は問いを取り消して送らず、そのキーは捨てる（決定 9・レビュー n-1）。
void verify_trash_question()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    select_row(editing, 1);
    const auto asked = key(editing, ExplorerKeyKind::d);
    expect(prompt_of(asked) == std::optional{core::InputLinePrompt::explorer_trash_confirm} &&
               line_of(asked) == "「notes.txt」をごみ箱へ送りますか (y/n)",
           "d asks before trashing the chosen file");
    const auto other = typed(editing, "x");
    expect(!prompt_of(other).has_value() && message_of(other) == "-" &&
               editing.file_entries().trashed().empty() && other.lines.front().text.empty(),
           "another character cancels the question, sends nothing and is dropped");
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    const auto enter = entered(editing);
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    const auto edited =
        editing.controller().apply_frame(app::EditCommand{core::CommandEdit::backspace});
    editing.clipboard().hold(Content{"pasted"});
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    const auto pasted = editing.controller().apply_frame(app::PasteCommand{});
    expect(!prompt_of(enter).has_value() && !prompt_of(edited).has_value() &&
               !prompt_of(pasted).has_value() && pasted.lines.front().text.empty() &&
               editing.file_entries().trashed().empty(),
           "Enter, a line edit and a paste cancel the question without trashing");
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    const auto no = typed(editing, "n");
    expect(!prompt_of(no).has_value() && message_of(no) == "-" &&
               editing.file_entries().trashed().empty(),
           "n closes the question silently");
    static_cast<void>(key(editing, ExplorerKeyKind::delete_key));
    const auto cancelled = editing.controller().apply_frame(app::CancelCommand{});
    expect(!prompt_of(cancelled).has_value() && editing.file_entries().trashed().empty(),
           "Delete asks the same question and Esc cancels it");
    const auto listed =
        editing.controller().apply_frame(app::RunExplorerAction{app::ExplorerAction::trash});
    expect(line_of(listed) == "「notes.txt」をごみ箱へ送りますか (y/n)" &&
               editing.file_entries().trashed().empty(),
           "the trash chosen from the operation list asks the same question");
    applied(editing.controller(), app::CancelCommand{});
    select_row(editing, 0);
    const auto folder = key(editing, ExplorerKeyKind::d);
    expect(line_of(folder) == "フォルダ「src」と中身をごみ箱へ送りますか (y/n)",
           "a folder row asks about the folder and its contents");
    static_cast<void>(typed(editing, "y"));
    expect(editing.file_entries().trashed().size() == 1 &&
               editing.file_entries().trashed().back().path == path_of("C:\\proj\\src") &&
               editing.file_entries().collects() == 0,
           "y sends the request to the background and collects nothing yet");
}

void trash_row(Editing &editing, std::size_t row)
{
    select_row(editing, row);
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    static_cast<void>(typed(editing, "y"));
}

app::EditorFrame trashed(Editing &editing, std::string_view path,
                         std::expected<void, app::FileEntryFailure> result = {})
{
    const auto &request = editing.file_entries().trashed().back();
    editing.file_entries().serve(app::TrashOutcome{request.ticket, path_of(path), result});
    return editing.controller().apply_frame(app::WorkCompleted{});
}

// 送れたら保存済みのタブを閉じ、未保存のタブは残す。親を読み直す。最後の 1 枚なら無題を置く。
void verify_trash_tabs()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    open_row(editing, 2, "C:\\proj\\README.md");
    open_row(editing, 1, "C:\\proj\\notes.txt");
    applied(editing.controller(), app::InsertText{"dirty"});
    const auto before = editing.controller().frame().tabs.size();
    trash_row(editing, 2);
    const auto listed = editing.folders().entry_requests();
    const auto closed = trashed(editing, "C:\\proj\\README.md");
    expect(closed.tabs.size() == before - 1 &&
               message_of(closed) ==
                   "「README.md」をごみ箱へ送り、開いていたタブを 1 つ閉じました" &&
               editing.folders().entry_requests() == listed + 1,
           "a saved tab of the trashed file closes and the parent is listed again");
    expect(editing.history().writes() == 0,
           "a tab closed by the trash is not remembered in the closed-file history");
    static_cast<void>(deliver(
        editing, {entry_of("C:\\proj\\src", true), entry_of("C:\\proj\\notes.txt", false)}));
    trash_row(editing, 1);
    const auto kept = trashed(editing, "C:\\proj\\notes.txt");
    expect(kept.tabs.size() == before - 1, "an unsaved tab stays open");
    expect(message_of(kept) == "「notes.txt」をごみ箱へ送りました。未保存のタブ 1 つは残しました",
           "the line tells that the unsaved tab was kept");

    Editing last(shown_at(project));
    loaded_project(last);
    open_row(last, 2, "C:\\proj\\README.md");
    const auto tabs = last.controller().frame().tabs.size();
    trash_row(last, 2);
    const auto untitled = trashed(last, "C:\\proj\\README.md");
    expect(untitled.tabs.size() == tabs && !untitled.document.path.has_value(),
           "closing the last tab leaves one untitled tab and keeps the window");
}

// 失敗は 1 行（名前つき）、やめたのは何も出さない。頼みが無ければ WorkCompleted は collect しない。
void verify_trash_failures()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    applied(editing.controller(), app::WorkCompleted{});
    expect(editing.file_entries().collects() == 0,
           "a work signal without a pending trash collects nothing");
    trash_row(editing, 1);
    const auto failed =
        trashed(editing, "C:\\proj\\notes.txt", std::unexpected(app::FileEntryFailure::in_use));
    expect(message_of(failed) == "「notes.txt」はほかのアプリが使っています" &&
               editing.file_entries().collects() == 1,
           "a failed trash tells one line with the name");
    trash_row(editing, 1);
    const auto quiet =
        trashed(editing, "C:\\proj\\notes.txt", std::unexpected(app::FileEntryFailure::cancelled));
    expect(message_of(quiet) == "-", "a cancelled trash tells nothing");
}

// 完全に消えた（recycled_permanently・レビュー m-2）: タブは閉じずに missing にし、親を読み直す。
// missing の印は保存で見える（同じファイルへの保存でも新しいファイルとして親を読み直す）。
void verify_trash_vanished()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    open_row(editing, 2, "C:\\proj\\README.md");
    const auto tabs = editing.controller().frame().tabs.size();
    trash_row(editing, 2);
    const auto listed = editing.folders().entry_requests();
    const auto vanished = trashed(editing, "C:\\proj\\README.md",
                                  std::unexpected(app::FileEntryFailure::recycled_permanently));
    expect(vanished.tabs.size() == tabs &&
               vanished.document.path == std::optional{path_of("C:\\proj\\README.md")} &&
               message_of(vanished) == "「README.md」はごみ箱に入らず、完全に消えました" &&
               editing.folders().entry_requests() == listed + 1,
           "a file gone for good keeps its tab, tells one line and lists the parent again");
    static_cast<void>(deliver(
        editing, {entry_of("C:\\proj\\src", true), entry_of("C:\\proj\\notes.txt", false)}));
    const auto before_save = editing.folders().entry_requests();
    applied(editing.controller(),
            app::SaveDocument{path_of("C:\\proj\\README.md"), core::TextEncoding::utf8});
    expect(editing.folders().entry_requests() == before_save + 1,
           "the kept tab is marked missing, so saving it lists the parent as a new file");
}

// 静かな道（ADR 0204 の決定 10）: 起動・開く・切り替え・保存・打鍵は FileEntryPort を呼ばない。
void verify_quiet_paths()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    open_row(editing, 2, "C:\\proj\\README.md");
    applied(editing.controller(), app::NewTab{});
    applied(editing.controller(), app::InsertText{"typed"});
    applied(editing.controller(),
            app::SaveDocument{path_of("C:\\proj\\saved.txt"), core::TextEncoding::utf8});
    applied(editing.controller(), app::WorkCompleted{});
    expect(editing.file_entries().touches() == 0,
           "start, open, switch, save, typing and the work signal never call FileEntryPort");
}

// 前回のタブ（帯の順・先頭がアクティブ）。読むのはアクティブだけで、ほかはまだ読んでいない文書。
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

[[nodiscard]] std::function<void(ScriptedFiles &)>
holding(std::initializer_list<std::string_view> paths)
{
    std::vector<std::string> held(paths.begin(), paths.end());
    return [held](ScriptedFiles &files)
    {
        for (const std::string &path : held)
        {
            files.hold_at(path, Bytes{"text"});
        }
    };
}

[[nodiscard]] std::string tab_path(const app::EditorFrame &frame, std::size_t tab)
{
    const auto &path = frame.tabs.at(tab).path;
    return path.has_value() ? std::string(path.value().text()) : std::string("-");
}

// 受け入れ 1（レビュー m-7）: 名前の変更で、読み込み済みの脇の束（フォルダの下）とまだ読んでいない
// 文書のパスと題名が付いて行き、未保存の印と undo は残る。
void verify_rename_follows_every_tab()
{
    Editing editing(shown_at(project),
                    session_of({"C:\\proj\\src\\a.txt", "C:\\proj\\README.md", notes_path}),
                    holding({"C:\\proj\\src\\a.txt", "C:\\proj\\README.md", notes_path}));
    loaded_project(editing);
    applied(editing.controller(), app::InsertText{"x"});
    applied(editing.controller(), app::SwitchTab{1});
    select_row(editing, 0);
    static_cast<void>(key(editing, ExplorerKeyKind::r));
    for (std::size_t erased = 0; erased < std::string_view("src").size(); ++erased)
    {
        applied(editing.controller(), app::EditCommand{core::CommandEdit::backspace});
    }
    static_cast<void>(typed(editing, "lib"));
    static_cast<void>(entered(editing));
    select_row(editing, 1);
    static_cast<void>(key(editing, ExplorerKeyKind::r));
    for (std::size_t erased = 0; erased < std::string_view("notes.txt").size(); ++erased)
    {
        applied(editing.controller(), app::EditCommand{core::CommandEdit::backspace});
    }
    static_cast<void>(typed(editing, "memo.txt"));
    const auto renamed = entered(editing);
    expect(tab_path(renamed, 0) == "C:\\proj\\lib\\a.txt" &&
               renamed.tabs.at(0).save_state == core::SaveState::modified &&
               tab_path(renamed, 2) == "C:\\proj\\memo.txt" &&
               renamed.tabs.at(2).title.text() == "memo.txt",
           "a parked tab under the renamed folder and a tab not read yet follow the new paths");
    applied(editing.controller(), app::SwitchTab{0});
    const auto undone =
        editing.controller().apply_frame(app::HistoryAction{core::HistoryDirection::undo});
    expect(undone.document.path == std::optional{path_of("C:\\proj\\lib\\a.txt")} &&
               undone.document.save_state == core::SaveState::saved &&
               undone.lines.front().text == "text",
           "the moved tab keeps its unsaved edit and undoes it");
    expect(editing.files().reads() > 0 &&
               tab_path(editing.controller().frame(), 2) == "C:\\proj\\memo.txt",
           "the tab not read yet still waits under its new path");
}

// 受け入れ 2: ごみ箱でフォルダの下の保存済みのタブとまだ読んでいない文書が閉じる。
void verify_trash_closes_folder_tabs()
{
    Editing editing(
        shown_at(project),
        session_of({"C:\\proj\\src\\a.txt", "C:\\proj\\src\\b.txt", "C:\\proj\\README.md"}),
        holding({"C:\\proj\\src\\a.txt", "C:\\proj\\src\\b.txt", "C:\\proj\\README.md"}));
    loaded_project(editing);
    trash_row(editing, 0);
    const auto closed = trashed(editing, "C:\\proj\\src");
    expect(closed.tabs.size() == 1 && tab_path(closed, 0) == "C:\\proj\\README.md" &&
               message_of(closed) == "「src」をごみ箱へ送り、開いていたタブを 2 つ閉じました",
           "the saved tab and the tab not read yet under the trashed folder close");
}

// 受け入れ 3: 残した未保存のタブは missing になり、その後の保存は「消された」を聞く（ADR 0202）。
void verify_kept_tab_asks_on_save()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    editing.reads().stamp_at(std::string(notes_path), app::FileStamp{4, 100});
    editing.files().hold_stamp(std::string(notes_path), app::FileStamp{4, 100});
    open_row(editing, 1, notes_path);
    applied(editing.controller(), app::InsertText{"dirty "});
    trash_row(editing, 1);
    const auto kept = trashed(editing, notes_path);
    editing.files().hold_stamp(std::string(notes_path),
                               std::unexpected(app::FileFailure::not_found));
    applied(editing.controller(), app::SaveDocument{path_of(notes_path), core::TextEncoding::utf8});
    const auto question = editing.controller().delivery().outside_question;
    expect(kept.document.path == std::optional{path_of(notes_path)} &&
               editing.files().writes() == 0 && question.has_value() &&
               question.value().change == app::OutsideChange::missing,
           "the kept unsaved tab asks where to save instead of recreating the file silently");
}

// 受け入れ 4: 読みかけのタブを名前の変更・ごみ箱の対象に含むと断る（port を呼ばない）。
void verify_reading_tab_refused()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    editing.reads().defer_above(2);
    open_row(editing, 2, "C:\\proj\\README.md");
    select_row(editing, 2);
    const auto renaming = key(editing, ExplorerKeyKind::r);
    const auto trashing = key(editing, ExplorerKeyKind::d);
    constexpr std::string_view refused =
        "「README.md」は読み込み中です。読み終わってからもう一度選んでください";
    expect(!prompt_of(renaming).has_value() && message_of(renaming) == refused &&
               !prompt_of(trashing).has_value() && message_of(trashing) == refused &&
               editing.file_entries().touches() == 0,
           "a tab still being read refuses the rename and the trash");
}

// 受け入れ 5: 入力行を開いた後に裏の読み直しで行がずれても、対象は開いたときの経路。
void verify_target_survives_shift()
{
    const auto shifted = [](Editing &editing)
    {
        applied(editing.controller(), app::WindowActivated{});
        static_cast<void>(deliver(
            editing, {entry_of("C:\\proj\\src", true), entry_of("C:\\proj\\a.txt", false),
                      entry_of("C:\\proj\\README.md", false), entry_of(notes_path, false)}));
    };
    Editing editing(shown_at(project));
    loaded_project(editing);
    select_row(editing, 1);
    static_cast<void>(key(editing, ExplorerKeyKind::r));
    shifted(editing);
    applied(editing.controller(), app::EditCommand{core::CommandEdit::backspace});
    static_cast<void>(entered(editing));
    expect(editing.file_entries().renamed().size() == 1 &&
               editing.file_entries().renamed().back().first == notes_path,
           "the rename line keeps the path it was opened on");
    Editing question(shown_at(project));
    loaded_project(question);
    select_row(question, 1);
    static_cast<void>(key(question, ExplorerKeyKind::d));
    shifted(question);
    static_cast<void>(typed(question, "y"));
    expect(question.file_entries().trashed().size() == 1 &&
               question.file_entries().trashed().back().path == path_of(notes_path),
           "the trash question keeps the path it was opened on");
}

// 受け入れ 6: 問いは合図（WorkCompleted・WindowActivated）では閉じず、ほかの操作（タブの切り替え・
// 木のクリック）の前に送らずに閉じる。
void verify_question_and_other_operations()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    open_row(editing, 2, "C:\\proj\\README.md");
    applied(editing.controller(), app::NewTab{});
    select_row(editing, 1);
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    applied(editing.controller(), app::WorkCompleted{});
    const auto signalled = editing.controller().apply_frame(app::WindowActivated{});
    expect(prompt_of(signalled) == std::optional{core::InputLinePrompt::explorer_trash_confirm},
           "the signals keep the question open");
    const auto switched = editing.controller().apply_frame(app::SwitchTab{0});
    expect(!prompt_of(switched).has_value() && switched.active_tab == 0 &&
               editing.file_entries().trashed().empty(),
           "switching tabs closes the question without trashing and still switches");
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    applied(editing.controller(), app::PointExplorer{0, app::ExplorerPointing::pressed});
    const auto clicked =
        editing.controller().apply_frame(app::PointExplorer{0, app::ExplorerPointing::released});
    expect(!prompt_of(clicked).has_value() &&
               selected_of(clicked) == std::optional<std::size_t>{0} &&
               editing.file_entries().trashed().empty(),
           "a click in the tree closes the question without trashing and still selects");
}

// 受け入れ 7: Vim のモードでも問いの答えは入力行の文字（CommandText）で届く。Vim の鍵は問いを
// 取り消して捨てる（n-1）。
void verify_vim_question()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    applied(editing.controller(), app::InsertText{"keep"});
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    select_row(editing, 1);
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    const auto dropped =
        editing.controller().apply_frame(app::VimKeyPress{core::VimKey{core::VimCharacter{U'x'}}});
    expect(!prompt_of(dropped).has_value() && dropped.lines.front().text == "keep" &&
               editing.file_entries().trashed().empty(),
           "a Vim key cancels the question and is dropped");
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    static_cast<void>(typed(editing, "y"));
    expect(editing.file_entries().trashed().size() == 1 &&
               editing.file_entries().trashed().back().path == path_of(notes_path),
           "y typed in the Vim mode trashes the chosen row");
}

// 木の右クリックのメニュー（B3）: 5 行を群の順に並べ、行の要る項目は行を選んでいるときだけ使える。
// 鍵の表示は木の中の鍵。
void verify_menu_items()
{
    const auto items = core::explorer_menu_items(true);
    const std::array<core::EditorOperation, 5> order{
        core::EditorOperation::explorer_open, core::EditorOperation::explorer_new_file,
        core::EditorOperation::explorer_new_folder, core::EditorOperation::explorer_rename,
        core::EditorOperation::explorer_trash};
    bool ordered = items.size() == order.size();
    for (std::size_t index = 0; ordered && index < order.size(); ++index)
    {
        ordered = items.at(index).operation == order.at(index) && items.at(index).enabled;
    }
    expect(ordered && !items.at(0).separated && items.at(1).separated && !items.at(2).separated &&
               items.at(3).separated && !items.at(4).separated,
           "the explorer menu lists open, new file and folder, rename and trash in three groups");
    const auto none = core::explorer_menu_items(false);
    expect(!none.at(0).enabled && none.at(1).enabled && none.at(2).enabled && !none.at(3).enabled &&
               !none.at(4).enabled,
           "without a chosen row only the two new items can be chosen");
    expect(core::explorer_menu_key(core::EditorOperation::explorer_rename) == "F2" &&
               core::explorer_menu_key(core::EditorOperation::explorer_trash) == "Delete",
           "the menu shows the keys of the tree");
}

// 右クリックした行を選んで開き、選んだ項目は鍵と同じ入口へ行く。行の外の右クリックは選びを外し、
// 作る場所はルートになる。キーから開く（row なし）は今の選びのまま。
void verify_menu_opens()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    auto &controller = editing.controller();
    applied(controller, app::OpenExplorerMenu{10, 20, std::size_t{2}});
    const auto view = controller.frame().context_menu;
    expect(view.has_value() && view.value().kind == core::ContextMenuKind::explorer &&
               view.value().rows.size() == 5 && view.value().rows.at(3).key == "F2" &&
               selected_of(controller.frame()) == std::optional<std::size_t>{2} &&
               controller.frame().explorer.value_or(app::ExplorerView{}).focused,
           "a right click selects the row, focuses the panel and opens the explorer menu");
    const auto asked = controller.apply_frame(app::ChooseContextMenu{std::size_t{4}});
    expect(!controller.frame().context_menu.has_value() &&
               line_of(asked) == "「README.md」をごみ箱へ送りますか (y/n)",
           "choosing the trash row asks like d");
    applied(controller, app::CancelCommand{});
    applied(controller, app::OpenExplorerMenu{10, 20, std::size_t{99}});
    const auto blank = controller.frame().context_menu;
    expect(blank.has_value() && !blank.value().rows.at(0).enabled &&
               blank.value().rows.at(1).enabled && !selected_of(controller.frame()).has_value(),
           "a right click below the rows clears the selection and offers only the new items");
    static_cast<void>(controller.apply_frame(app::ChooseContextMenu{std::size_t{2}}));
    static_cast<void>(typed(editing, "lib"));
    static_cast<void>(entered(editing));
    expect(editing.file_entries().created_folders() == std::vector<std::string>{"C:\\proj\\lib"},
           "a new folder from the blank menu goes into the root");
    select_row(editing, 1);
    applied(controller, app::OpenExplorerMenu{10, 20, std::nullopt});
    expect(controller.frame().context_menu.has_value() &&
               selected_of(controller.frame()) == std::optional<std::size_t>{1},
           "the menu key opens the menu on the current selection");
}

// port が断った理由ごとの 1 行（決定 11）。名前を言う文と、名前の無い文（使えない名前）がある。
void verify_failure_lines()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    const auto refused = [&](app::FileEntryFailure failure, ExplorerKeyKind kind)
    {
        editing.file_entries().refuse(failure);
        static_cast<void>(key(editing, kind));
        static_cast<void>(typed(editing, "x"));
        return message_of(entered(editing));
    };
    expect(refused(app::FileEntryFailure::access_denied, ExplorerKeyKind::a) ==
               "「x」を変える権限がありません",
           "access denied names the entry");
    expect(refused(app::FileEntryFailure::not_found, ExplorerKeyKind::a) == "「x」が見つかりません",
           "not found names the entry");
    // 文に {0} が無いので、今は名前が文の後ろに付く（親の席へ報告済み・ここでは文の頭だけ縛る）。
    expect(refused(app::FileEntryFailure::invalid_name, ExplorerKeyKind::a)
               .starts_with("その名前は使えません"),
           "an invalid name refused by the port tells the invalid name line");
    expect(refused(app::FileEntryFailure::not_recyclable, ExplorerKeyKind::a) ==
               "「x」はごみ箱へ送れない場所にあるので、送りませんでした",
           "not recyclable names the entry");
    expect(refused(app::FileEntryFailure::failed, ExplorerKeyKind::a) ==
               "「x」を変えられませんでした",
           "any other failure names the entry");
    const auto listed = editing.folders().entry_requests();
    const auto folder = refused(app::FileEntryFailure::access_denied, ExplorerKeyKind::capital_a);
    expect(folder == "「x」を変える権限がありません" &&
               editing.folders().entry_requests() == listed,
           "a refused new folder tells one line and lists nothing again");
}

// 名前の検査（決定 3）: `..`・終わりの . と空白・長すぎる名前・不正な UTF-8 は port
// を呼ばずに断る。
void verify_name_checks()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    const auto checked = [&](std::string_view name)
    {
        static_cast<void>(key(editing, ExplorerKeyKind::a));
        static_cast<void>(typed(editing, name));
        return message_of(entered(editing));
    };
    expect(checked("..") == "その名前は使えません" && checked(".") == "その名前は使えません",
           "the dot names are refused");
    expect(checked("a.") == "名前の終わりに . と空白は使えません" &&
               checked("a ") == "名前の終わりに . と空白は使えません",
           "a trailing dot or space is refused");
    expect(checked(std::string(256, 'x')) == "名前が長すぎます（255 文字まで）",
           "a name over 255 UTF-16 units is refused");
    static_cast<void>(checked(std::string(255, 'x')));
    expect(editing.file_entries().touches() == 1 &&
               editing.file_entries().created_files().back() ==
                   std::string("C:\\proj\\") + std::string(255, 'x'),
           "only the name that passed the checks reaches the port");
}

// ごみ箱の文の 4 つのうち、閉じた数と残した数が両方ある・どちらも無い 2 つ。
void verify_trash_counts()
{
    Editing alone(shown_at(project));
    loaded_project(alone);
    trash_row(alone, 1);
    expect(message_of(trashed(alone, notes_path)) == "「notes.txt」をごみ箱へ送りました",
           "a trash with no tab under it tells the plain line");
    Editing editing(shown_at(project),
                    session_of({"C:\\proj\\src\\a.txt", "C:\\proj\\src\\b.txt", notes_path}),
                    holding({"C:\\proj\\src\\a.txt", "C:\\proj\\src\\b.txt", notes_path}));
    loaded_project(editing);
    applied(editing.controller(), app::InsertText{"dirty "});
    trash_row(editing, 0);
    const auto both = trashed(editing, "C:\\proj\\src");
    expect(message_of(both) == "「src」をごみ箱へ送り、開いていたタブを 1 つ閉じました。"
                               "未保存のタブ 1 つは残しました" &&
               both.tabs.size() == 2 && tab_path(both, 0) == "C:\\proj\\src\\a.txt",
           "a trash that closes one tab and keeps the unsaved one tells both counts");
}

// F1 の一覧の「開く」は木の Enter と同じ。行が無ければ 1 行で断る。
void verify_open_action()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    const auto none =
        editing.controller().apply_frame(app::RunExplorerAction{app::ExplorerAction::open});
    expect(message_of(none) == "左の木で行を選んでください" && !none.document.path.has_value(),
           "open without a chosen row asks for a row");
    editing.files().hold_at("C:\\proj\\README.md", Bytes{"text"});
    select_row(editing, 2);
    const auto opened =
        editing.controller().apply_frame(app::RunExplorerAction{app::ExplorerAction::open});
    expect(opened.document.title.text() == "README.md" && opened.lines.front().text == "text",
           "open with a chosen file row opens it like Enter");
}

// 面も root も無ければ、今の文書のフォルダに作る（作る場所の 3 番目）。
void verify_document_folder_place()
{
    Editing editing;
    editing.files().hold_at("C:\\work\\a.txt", Bytes{"a"});
    applied(editing.controller(), app::OpenDocument{path_of("C:\\work\\a.txt")});
    const auto opened =
        editing.controller().apply_frame(app::RunExplorerAction{app::ExplorerAction::new_file});
    expect(prompt_of(opened) == std::optional{core::InputLinePrompt::explorer_new_file},
           "the document folder is a place to create");
    editing.files().hold_at("C:\\work\\b.txt", Bytes{""});
    static_cast<void>(typed(editing, "b.txt"));
    const auto made = entered(editing);
    expect(editing.file_entries().created_files() == std::vector<std::string>{"C:\\work\\b.txt"} &&
               made.document.title.text() == "b.txt",
           "the new file is made beside the document and opened");
}

// 大文字の Y と N も答え（決定 9）。
void verify_capital_answers()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    select_row(editing, 1);
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    const auto no = typed(editing, "N");
    expect(!prompt_of(no).has_value() && editing.file_entries().trashed().empty(),
           "N closes the question without trashing");
    static_cast<void>(key(editing, ExplorerKeyKind::d));
    const auto yes = typed(editing, "Y");
    expect(!prompt_of(yes).has_value() && editing.file_entries().trashed().size() == 1 &&
               editing.file_entries().trashed().back().path == path_of(notes_path),
           "Y trashes the chosen row");
}

// 作った後の読み直し（決定 7）: 続けて 2 つ作っても読み直しは 1 回。届いた一覧に新しい行が無ければ
// 覚えた行は捨て、次に届いた一覧では選ばない。
void verify_wanted_row_missing()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    select_row(editing, 1);
    const auto listed = editing.folders().entry_requests();
    static_cast<void>(key(editing, ExplorerKeyKind::capital_a));
    static_cast<void>(typed(editing, "lib"));
    static_cast<void>(entered(editing));
    static_cast<void>(key(editing, ExplorerKeyKind::capital_a));
    static_cast<void>(typed(editing, "bin"));
    static_cast<void>(entered(editing));
    expect(editing.folders().entry_requests() == listed + 1,
           "two folders made before the listing arrives list the parent once");
    const auto without =
        deliver(editing, {entry_of("C:\\proj\\src", true), entry_of(notes_path, false),
                          entry_of("C:\\proj\\README.md", false)});
    static_cast<void>(key(editing, ExplorerKeyKind::capital_r));
    const auto later =
        deliver(editing, {entry_of("C:\\proj\\bin", true), entry_of("C:\\proj\\src", true),
                          entry_of(notes_path, false), entry_of("C:\\proj\\README.md", false)});
    expect(selected_of(without) == std::optional<std::size_t>{1} &&
               selected_of(later) != std::optional<std::size_t>{0},
           "a listing without the new row forgets it, so a later listing does not select it");
}

// 覚えた行の親でないフォルダの一覧が先に届いても印は残り、親の一覧が届いたら新しい行を選ぶ。
void verify_wanted_other_folder()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    select_row(editing, 0);
    static_cast<void>(key(editing, ExplorerKeyKind::l));
    static_cast<void>(deliver(editing, {entry_of("C:\\proj\\src\\a.txt", false)}));
    select_row(editing, 2);
    static_cast<void>(key(editing, ExplorerKeyKind::capital_a));
    static_cast<void>(typed(editing, "lib"));
    static_cast<void>(entered(editing));
    select_row(editing, 1);
    static_cast<void>(key(editing, ExplorerKeyKind::capital_a));
    static_cast<void>(typed(editing, "inner"));
    static_cast<void>(entered(editing));
    const auto root =
        deliver(editing, {entry_of("C:\\proj\\lib", true), entry_of("C:\\proj\\src", true),
                          entry_of(notes_path, false), entry_of("C:\\proj\\README.md", false)});
    const auto inner = deliver(
        editing, {entry_of("C:\\proj\\src\\inner", true), entry_of("C:\\proj\\src\\a.txt", false)});
    expect(editing.file_entries().created_folders() ==
                   std::vector<std::string>{"C:\\proj\\lib", "C:\\proj\\src\\inner"} &&
               selected_of(root) != std::optional<std::size_t>{0} &&
               selected_of(inner) == std::optional<std::size_t>{2},
           "the root listing does not take the row wanted in src, and the src listing selects it");
}

// 作った後、一覧が届く前に親のフォルダを閉じたら、届いても隠れた新しい行は選ばない。
void verify_wanted_row_hidden()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    select_row(editing, 0);
    static_cast<void>(key(editing, ExplorerKeyKind::l));
    static_cast<void>(deliver(editing, {entry_of("C:\\proj\\src\\a.txt", false)}));
    select_row(editing, 0);
    static_cast<void>(key(editing, ExplorerKeyKind::capital_a));
    static_cast<void>(typed(editing, "lib"));
    static_cast<void>(entered(editing));
    select_row(editing, 0);
    const auto closed = key(editing, ExplorerKeyKind::h);
    const auto arrived = deliver(
        editing, {entry_of("C:\\proj\\src\\lib", true), entry_of("C:\\proj\\src\\a.txt", false)});
    expect(editing.file_entries().created_folders() ==
                   std::vector<std::string>{"C:\\proj\\src\\lib"} &&
               selected_of(closed) == std::optional<std::size_t>{0} &&
               selected_of(arrived) == std::optional<std::size_t>{0} &&
               arrived.explorer.value_or(app::ExplorerView{}).rows.size() == 3,
           "a new row inside a folder closed before its listing arrives is not selected");
}

// 木のメニューは入力行・変換の間と面が出ていないときは開かない（決定 4）。
void verify_menu_refused()
{
    Editing editing(shown_at(project));
    loaded_project(editing);
    auto &controller = editing.controller();
    static_cast<void>(key(editing, ExplorerKeyKind::a));
    applied(controller, app::OpenExplorerMenu{10, 20, std::size_t{1}});
    expect(!controller.frame().context_menu.has_value() &&
               prompt_of(controller.frame()) ==
                   std::optional{core::InputLinePrompt::explorer_new_file},
           "the menu does not open over the input line");
    applied(controller, app::CancelCommand{});
    applied(controller, app::ComposeText{core::Composition{"あ", {}, core::Offset{0}}});
    applied(controller, app::OpenExplorerMenu{10, 20, std::size_t{1}});
    expect(!controller.frame().context_menu.has_value(),
           "the menu does not open while a composition is in progress");
    Editing hidden;
    applied(hidden.controller(), app::OpenExplorerMenu{10, 20, std::nullopt});
    expect(!hidden.controller().frame().context_menu.has_value(),
           "the menu does not open without the panel");
}
} // namespace

void verify_explorer_files_contracts()
{
    verify_new_file();
    verify_new_file_over_unwritten();
    verify_new_file_written_in_between();
    verify_click_over_unwritten();
    verify_new_folder();
    verify_rename();
    verify_rename_keeps_identity();
    verify_rename_autosave();
    verify_rename_then_save_or_close();
    verify_refusals();
    verify_refusal_lines();
    verify_trash_question();
    verify_trash_tabs();
    verify_trash_failures();
    verify_trash_vanished();
    verify_quiet_paths();
    verify_rename_follows_every_tab();
    verify_trash_closes_folder_tabs();
    verify_kept_tab_asks_on_save();
    verify_reading_tab_refused();
    verify_target_survives_shift();
    verify_question_and_other_operations();
    verify_vim_question();
    verify_menu_items();
    verify_menu_opens();
    verify_failure_lines();
    verify_name_checks();
    verify_trash_counts();
    verify_open_action();
    verify_document_folder_place();
    verify_capital_answers();
    verify_wanted_row_missing();
    verify_wanted_other_folder();
    verify_wanted_row_hidden();
    verify_menu_refused();
    verify_explorer_rename_language_servers();
}

void verify_explorer_files_scope()
{
    verify_explorer_files_contracts();
}
} // namespace nenenib::tests
