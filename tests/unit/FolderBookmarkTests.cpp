// #1978 の段 R1 / ADR 0198 の決定 1〜5。root のブックマーク（folders.v1）と Ctrl+P の `*`
// の境界だけを 測る。
#include "CancelCommand.hpp"
#include "CommandText.hpp"
#include "EditCommand.hpp"
#include "Editing.hpp"
#include "EditorSettings.hpp"
#include "FileBookmarkEdit.hpp"
#include "InsertText.hpp"
#include "NewTab.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "PaletteOrigin.hpp"
#include "SaveDocument.hpp"
#include "Scopes.hpp"
#include "SubmitCommand.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "ToggleBookmark.hpp"
#include "ToggleRootBookmark.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "VisibleLines.hpp"

#include <initializer_list>
#include <string>
#include <string_view>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;

core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

app::FolderBookmarks folders_of(std::initializer_list<std::string_view> names)
{
    app::FolderBookmarks result;
    for (const auto name : names)
    {
        result.folders.push_back(path_of(name));
    }
    return result;
}

std::string joined(const app::FolderBookmarks &bookmarks)
{
    std::string text;
    for (const auto &path : bookmarks.folders)
    {
        text += std::string(path.text()) + '|';
    }
    return text;
}

std::string stored(Editing &editing)
{
    return joined(editing.folder_bookmarks().written().value_or(app::FolderBookmarks{}));
}

std::string rows(const app::EditorFrame &frame)
{
    std::string text;
    if (!frame.command_palette.has_value())
    {
        return "<no palette>";
    }
    for (const auto &row : frame.command_palette.value().rows)
    {
        text += row.command + '|';
    }
    return text;
}

std::string message_of(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string("-");
}

SettingsReading rooted_at(std::string_view root)
{
    auto settings = core::default_editor_settings();
    settings.root = path_of(root);
    return settings;
}

std::optional<core::FilePath> saved_root(Editing &editing)
{
    return editing.settings().written().value_or(core::default_editor_settings()).root;
}

void open_file(Editing &editing, std::string_view path = "C:\\work\\a.txt")
{
    editing.files().hold_at(std::string(path), Bytes{"one two three"});
    applied(editing.controller(), app::VisibleLines{10});
    applied(editing.controller(), app::OpenDocument{path_of(path)});
}

app::EditorFrame palette(Editing &editing, std::string_view query)
{
    applied(editing.controller(), app::CancelCommand{});
    applied(editing.controller(), app::OpenCommandPalette{});
    return editing.controller().apply_frame(app::CommandText{std::string(query)});
}

// 決定 1: 付け外しはファイルの登録と同じ 1 本（paths_toggled）。上限も同じ。
void verify_folder_editing()
{
    const auto added = app::bookmarks_toggled(folders_of({"C:\\proj"}), path_of("D:\\x"));
    expect(added.has_value() && joined(added.value()) == "C:\\proj|D:\\x|",
           "a new folder is appended in registration order");
    const auto removed =
        app::bookmarks_toggled(folders_of({"C:\\proj", "D:\\x", "C:\\Proj"}), path_of("C:\\Proj"));
    expect(joined(removed.value()) == "D:\\x|", "removing erases every spelling of that folder");
    app::FolderBookmarks full;
    for (std::size_t index = 0; index < app::bookmark_limit; ++index)
    {
        full.folders.push_back(path_of("C:\\f" + std::to_string(index)));
    }
    const auto refused = app::bookmarks_toggled(full, path_of("C:\\new"));
    expect(!refused && refused.error() == app::FileBookmarksFailure::too_large,
           "a full folder list refuses a new folder like the file list");
}

// 2026-12-02 の追補: フォルダは core の same_folder で比べる（末尾の区切り・`\` `/`・ASCII の
// 大小を畳む）。保存する綴りは最初に登録した時のまま。
void verify_folder_spellings()
{
    for (const std::string_view spelling : {"C:\\work\\", "C:/work", "c:\\WORK", "C:/Work/"})
    {
        expect(
            app::bookmarks_contain(folders_of({"C:\\work"}), path_of(spelling)) &&
                joined(app::bookmarks_toggled(folders_of({"C:\\work", "D:\\x"}), path_of(spelling))
                           .value()) == "D:\\x|",
            "another spelling of the same folder is the same bookmark and removes it");
    }
    expect(!app::bookmarks_contain(folders_of({"C:\\work"}), path_of("C:\\workshop")),
           "a longer folder name is a different folder");
    Editing editing(rooted_at("C:\\work\\"));
    open_file(editing);
    editing.folder_bookmarks().serve(folders_of({"C:\\work", "D:\\other"}));
    applied(editing.controller(), app::ToggleRootBookmark{});
    expect(stored(editing) == "D:\\other|",
           "a root with a trailing separator removes the folder registered without it");
    editing.folder_bookmarks().serve(
        folders_of({"C:/work/", "C:\\work", "c:\\WORK\\", "D:\\other"}));
    expect(rows(palette(editing, "*")) == "C:/work/|D:\\other|",
           "star lists one row per folder in the first spelling");
}

// 2026-12-02 の追補: 絶対パスでない root は読み書きの前に専用の 1 行で断る。
void verify_relative_root()
{
    Editing editing(rooted_at("src"));
    open_file(editing);
    const auto frame = editing.controller().apply_frame(app::ToggleRootBookmark{});
    expect(editing.folder_bookmarks().touches() == 0 &&
               message_of(frame) ==
                   core::ui_text_filled(core::UiMessage::notice_root_bookmark_not_absolute,
                                        core::DisplayLanguage::japanese, {"src"}),
           "a relative root tells why it cannot be bookmarked and touches no list");
}

// 決定 3: 操作 toggle_root_bookmark は今の root を付け外しする。root が空なら I/O なしで 1 行。
void verify_root_toggle()
{
    Editing empty;
    auto frame = empty.controller().apply_frame(app::ToggleRootBookmark{});
    expect(frame.command_message.has_value() && empty.folder_bookmarks().touches() == 0 &&
               empty.bookmarks().reads() == 0,
           "without a root the operation tells one line and touches no list");

    Editing editing(rooted_at("C:\\work"));
    open_file(editing);
    frame = editing.controller().apply_frame(app::ToggleRootBookmark{});
    expect(stored(editing) == "C:\\work|" && editing.folder_bookmarks().reads() == 1 &&
               editing.folder_bookmarks().writes() == 1 && editing.bookmarks().reads() == 0 &&
               editing.bookmarks().writes() == 0 && frame.command_message.has_value(),
           "the operation reads then writes folders.v1 once and leaves bookmarks.v1 alone");
    editing.folder_bookmarks().serve(folders_of({"D:\\other", "C:\\work"}));
    applied(editing.controller(), app::ToggleRootBookmark{});
    expect(stored(editing) == "D:\\other|",
           "the next toggle reads the latest list, removes the root and keeps other windows' "
           "folders");
    expect(editing.settings().writes() == 0, "toggling never writes the settings");
}

// 決定 2: `*` にフォルダが先、次にファイル。files の検索にも出る。#・@ には出ない。開くときに 1 回
// だけ読み、有るかは見ない。
void verify_folder_candidates()
{
    Editing editing;
    open_file(editing);
    editing.files().treat_as_same("C:\\Proj", "C:\\proj");
    editing.folder_bookmarks().serve(folders_of({"C:\\proj", "D:\\other", "C:\\Proj"}));
    editing.bookmarks().serve(app::FileBookmarks{{path_of("C:\\work\\b.txt")}});
    auto frame = palette(editing, "*");
    expect(rows(frame) == "C:\\proj|D:\\other|C:\\work\\b.txt|",
           "star lists the folders first, once per folder, then the files");
    expect(frame.command_palette.has_value() &&
               frame.command_palette.value().rows.front().origin ==
                   core::PaletteOrigin::folder_bookmark &&
               frame.command_palette.value().rows.at(2).origin == core::PaletteOrigin::bookmark,
           "folder rows carry the folder bookmark origin");
    expect(core::palette_origin_label(core::PaletteOrigin::folder_bookmark,
                                      core::DisplayLanguage::japanese) == "フォルダ",
           "the folder rows are labelled フォルダ");
    frame = palette(editing, "");
    expect(rows(frame) == "C:\\work\\a.txt|C:\\work\\b.txt|C:\\proj|D:\\other|" &&
               frame.command_palette.value_or(app::CommandPaletteView{}).selected == 0,
           "the files search shows the folders after the files, so the first row stays the tab");
    expect(rows(palette(editing, "p")).ends_with("C:\\proj|"),
           "a typed files search still ranks the folders last");
    expect(rows(palette(editing, "*oth")) == "D:\\other|", "the folder name is matched");
    expect(rows(palette(editing, "#")) == "C:\\work\\a.txt|", "tabs never list folders");
    expect(rows(palette(editing, "@")).empty(), "history never lists folders");
    const auto reads = editing.folder_bookmarks().reads();
    applied(editing.controller(), app::CommandText{"*p"});
    applied(editing.controller(), app::EditCommand{core::CommandEdit::complete_next});
    expect(editing.folder_bookmarks().reads() == reads &&
               editing.folder_bookmarks().writes() == 0 && editing.files().folder_checks() == 0,
           "filtering and selection never reread folders.v1 nor ask whether folders exist");
}

// 決定 3: `*` の一覧の上の Ctrl+D はフォルダの行を外す（bookmark_target がフォルダを返す）。
void verify_selected_folder_toggle()
{
    Editing editing;
    open_file(editing);
    editing.folder_bookmarks().serve(folders_of({"C:\\proj", "D:\\other"}));
    static_cast<void>(palette(editing, "*proj"));
    const auto frame = editing.controller().apply_frame(app::ToggleBookmark{});
    expect(stored(editing) == "D:\\other|" && editing.bookmarks().writes() == 0 &&
               !frame.command_palette.has_value() && frame.command_message.has_value(),
           "Ctrl+D on a folder row removes that folder and never writes bookmarks.v1");
    expect(rows(palette(editing, "*")) == "D:\\other|", "reopening shows the removed list");
}

// 決定 4・5: 選ぶと有るかを 1 回だけ見て root を切り替える。無ければ切り替えず、登録も残す。
void verify_choose_folder()
{
    Editing editing(rooted_at("C:\\work"));
    open_file(editing);
    editing.files().hold_folder("D:\\other");
    editing.folder_bookmarks().serve(folders_of({"D:\\other", "E:\\gone"}));
    static_cast<void>(palette(editing, "*other"));
    auto frame = editing.controller().apply_frame(app::SubmitCommand{});
    expect(saved_root(editing) == std::optional{path_of("D:\\other")} &&
               editing.files().folder_checks() == 1 && !frame.command_palette.has_value() &&
               frame.tabs.size() == 1 && frame.active_tab == 0,
           "choosing a folder checks it once and switches the root without touching the tabs");
    expect(message_of(frame) == "root=D:\\other", "the new root is told like :set root=");
    const auto writes = editing.settings().writes();
    static_cast<void>(palette(editing, "*gone"));
    frame = editing.controller().apply_frame(app::SubmitCommand{});
    expect(editing.settings().writes() == writes &&
               saved_root(editing) == std::optional{path_of("D:\\other")} &&
               editing.folder_bookmarks().writes() == 0 && frame.command_message.has_value() &&
               message_of(frame).find("E:\\gone") != std::string::npos,
           "a missing folder tells one line, keeps the root and keeps its registration");
    expect(rows(palette(editing, "*gone")) == "E:\\gone|", "the missing folder stays listed");
}

// 決定 1: 読めない folders.v1 は上書きしない。ほかの候補は出る。書けなければ入力を残す。
void verify_folder_failures()
{
    Editing editing(rooted_at("C:\\work"));
    open_file(editing);
    editing.folder_bookmarks().serve(std::unexpected(app::FileBookmarksFailure::malformed));
    auto frame = editing.controller().apply_frame(app::ToggleRootBookmark{});
    expect(editing.folder_bookmarks().writes() == 0 && frame.command_message.has_value(),
           "a read failure warns and never overwrites folders.v1");
    applied(editing.controller(), app::CancelCommand{});
    frame = editing.controller().apply_frame(app::OpenCommandPalette{});
    expect(rows(frame) == "C:\\work\\a.txt|" && frame.command_message.has_value(),
           "a broken folder list still allows other candidates with a warning");
    editing.folder_bookmarks().serve(folders_of({"D:\\other"}));
    editing.folder_bookmarks().fail(app::FileBookmarksFailure::unwritable);
    static_cast<void>(palette(editing, "*oth"));
    frame = editing.controller().apply_frame(app::ToggleBookmark{});
    expect(frame.command_palette.has_value() &&
               frame.command_line.value_or(core::InputLineView{}).text == "*oth" &&
               rows(frame) == "D:\\other|" && frame.command_message.has_value() &&
               !editing.folder_bookmarks().written().has_value(),
           "a failed write preserves the input, the candidate and the storage");
}

// 起動・開く・切り替え・保存・打鍵の道は folders.v1 を読み書きしない。
void verify_quiet_folders()
{
    Editing editing(rooted_at("C:\\work"));
    open_file(editing);
    auto &controller = editing.controller();
    applied(controller, app::InsertText{"x"});
    applied(controller, app::SaveDocument{path_of("C:\\work\\a.txt"), core::TextEncoding::utf8});
    applied(controller, app::NewTab{});
    applied(controller, app::SwitchTab{0});
    expect(editing.folder_bookmarks().touches() == 0 && editing.files().folder_checks() == 0,
           "startup, open, text, save and tab switching never touch folders.v1");
}
} // namespace

void verify_folder_bookmark_palette()
{
    verify_folder_candidates();
    verify_selected_folder_toggle();
}

void verify_folder_bookmarks_contracts()
{
    verify_folder_editing();
    verify_folder_spellings();
    verify_root_toggle();
    verify_relative_root();
    verify_choose_folder();
    verify_folder_failures();
    verify_quiet_folders();
}
} // namespace nenenib::tests
