// 名前は決まったが、まだ 1 度も書いていない文書（DiskState::unwritten・#2251・ADR 0056 の
// 2026-12-28 の追補）。開く形と報せは Vim 9.1 の実測（`"new.txt" [New]`・`&modified` =
// 0・ディスクに 出来ない）。開くときに断る名前と、外で先に出来ていたときの箱は Vim との意図した差。
#include "Appearance.hpp"
#include "AutosaveRemnant.hpp"
#include "AutosaveSnapshot.hpp"
#include "AutosaveTick.hpp"
#include "CancelCommand.hpp"
#include "CloseTab.hpp"
#include "CommandChoice.hpp"
#include "CommandPaletteView.hpp"
#include "CommandText.hpp"
#include "DiskState.hpp"
#include "Document.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "EditorState.hpp"
#include "EndSession.hpp"
#include "FeatureCosts.hpp"
#include "FileFailure.hpp"
#include "FileHistory.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "FileWriteMode.hpp"
#include "GiantLine.hpp"
#include "IndentGuides.hpp"
#include "InsertText.hpp"
#include "NewTab.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenCustomization.hpp"
#include "OpenDocument.hpp"
#include "OutsideChange.hpp"
#include "OutsideQuestion.hpp"
#include "PaletteOrigin.hpp"
#include "PinTab.hpp"
#include "ReloadDocument.hpp"
#include "RestoreAutosave.hpp"
#include "SaveDocument.hpp"
#include "SaveGuard.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "ScriptedAutosave.hpp"
#include "ScriptedDocumentReads.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedSession.hpp"
#include "Session.hpp"
#include "SessionEnd.hpp"
#include "SessionTab.hpp"
#include "SettleRecentTab.hpp"
#include "SplitLayout.hpp"
#include "SubmitCommand.hpp"
#include "SwitchTab.hpp"
#include "TabStep.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "ToggleBookmark.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WalkRecentTab.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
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

constexpr std::string_view new_path = "C:\\work\\new.txt";
constexpr std::string_view new_notice = "\"new.txt\" [New]";
constexpr app::FileStamp outside_stamp{9, 200};

[[nodiscard]] core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

// 在るファイル a.txt を開き、C:\work が在る形から始める。new.txt は無い。
void prepare(Editing &editing)
{
    editing.files().hold_at("C:\\work\\a.txt", Bytes{"a"});
    editing.files().hold_folder("C:\\work");
    editing.files().hold_stamp(std::string(new_path), std::unexpected(app::FileFailure::not_found));
    applied(editing.controller(), app::OpenDocument{path_of("C:\\work\\a.txt")});
}

// 外の道具が new.txt を作った。
void create_outside(Editing &editing, std::string body)
{
    editing.files().hold_at(std::string(new_path), Bytes{std::move(body)});
    editing.files().hold_stamp(std::string(new_path), outside_stamp);
}

[[nodiscard]] std::string notice(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string("none");
}

[[nodiscard]] app::DiskState active_disk(Editing &editing)
{
    const auto frame = editing.controller().frame();
    return frame.tabs.at(frame.active_tab).disk;
}

[[nodiscard]] bool shows_new(const app::EditorFrame &frame)
{
    return frame.document.path == std::optional{path_of(new_path)} &&
           frame.document.title.text() == "new.txt" &&
           frame.document.save_state == core::SaveState::saved && vim_body(frame).empty() &&
           frame.tabs.at(frame.active_tab).disk == app::DiskState::unwritten &&
           !frame.document.last_failure.has_value();
}

[[nodiscard]] std::optional<app::OutsideChange> question_of(Editing &editing)
{
    return editing.controller().delivery().outside_question.transform(
        [](const app::OutsideQuestion &question) { return question.change; });
}

// 開く命令の族。タブが 1 つ増え、何も書かない。分ける命令は枠も分ける。
void verify_open_forms()
{
    for (const std::string_view command : {"tabe", "tabedit", "tabnew"})
    {
        Editing editing;
        prepare(editing);
        const auto opened =
            run_ex(editing.controller(), std::string(command) + " C:\\work\\new.txt");
        expect(shows_new(opened) && opened.tabs.size() == 2 && notice(opened) == new_notice &&
                   opened.layout == core::SplitLayout::none && editing.files().writes() == 0,
               "the tab commands open an empty document of the missing name");
    }
    for (const std::string_view command : {"sp", "vs", "new", "vnew"})
    {
        Editing editing;
        prepare(editing);
        const auto opened =
            run_ex(editing.controller(), std::string(command) + " C:\\work\\new.txt");
        expect(shows_new(opened) && opened.tabs.size() == 2 && notice(opened) == new_notice &&
                   opened.layout != core::SplitLayout::none && editing.files().writes() == 0,
               "the split commands open an empty document of the missing name in the new pane");
    }
}

// 何も書いていない無題には、在るファイルと同じくそこに開く。同じ名前はそのタブへ移る。
void verify_open_places()
{
    Editing blank;
    blank.files().hold_folder("C:\\work");
    const auto placed = run_ex(blank.controller(), "tabe C:\\work\\new.txt");
    expect(shows_new(placed) && placed.tabs.size() == 1,
           "a blank untitled tab becomes the named document");
    Editing editing;
    prepare(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "tabe C:\\work\\new.txt"));
    applied(controller, app::InsertText{"x"});
    applied(controller, app::SwitchTab{0});
    const auto again = run_ex(controller, "tabe C:\\work\\new.txt");
    expect(again.tabs.size() == 2 && again.active_tab == 1 && vim_body(again) == "x",
           "the same missing name goes back to its tab and keeps the text");
}

// 断る形: 親が無い・使えない名前・フォルダ・装置の名前。タブも枠も増えず、1 行の知らせ。
void verify_refused_names()
{
    for (const std::string_view name :
         {"C:\\gone\\new.txt", "C:\\work\\a<b.txt", "C:\\work\\a?b.txt", "C:\\work\\con",
          "C:\\work\\con.txt", "C:\\work\\x.txt:s", "C:\\work\\sub", "C:\\work\\sub\\", "new.txt"})
    {
        for (const std::string_view command : {"tabe ", "vs ", "new "})
        {
            Editing editing;
            prepare(editing);
            editing.files().hold_folder("C:\\work\\sub");
            editing.files().hold_at("C:\\work\\sub", std::unexpected(app::FileFailure::unreadable));
            const auto refused =
                run_ex(editing.controller(), std::string(command) + std::string(name));
            expect(refused.tabs.size() == 1 && refused.layout == core::SplitLayout::none &&
                       refused.document.title.text() == "a.txt" && notice(refused) != "none" &&
                       notice(refused).find("[New]") == std::string::npos &&
                       !refused.document.last_failure.has_value(),
                   "a name that cannot be written adds no tab and no pane and shows one line");
        }
    }
}

// ほかの入口は今のまま: Ctrl+O・ドロップの OpenDocument は失敗の箱（起動引数は下）。読めない在る
// ファイルは空の文書にしない。
void verify_other_ways_unchanged()
{
    Editing editing;
    prepare(editing);
    applied(editing.controller(), app::OpenDocument{path_of(new_path)});
    const auto frame = editing.controller().frame();
    expect(frame.tabs.size() == 1 &&
               frame.document.last_failure == std::optional{app::FileFailure::not_found},
           "the other open ways still fail for a missing file");
    Editing denied;
    prepare(denied);
    denied.files().hold_at(std::string(new_path), std::unexpected(app::FileFailure::access_denied));
    const auto refused = run_ex(denied.controller(), "tabe C:\\work\\new.txt");
    expect(refused.tabs.size() == 1 && notice(refused) != new_notice,
           "a file that exists but cannot be read is not opened as a new document");
}

// `:w` で初めて出来る。何も打たなくても 0 バイトで作り、書いた後は普通の文書。
void verify_first_write()
{
    for (const std::string_view typed : {"", "text"})
    {
        Editing editing;
        prepare(editing);
        auto &controller = editing.controller();
        static_cast<void>(run_ex(controller, "tabe C:\\work\\new.txt"));
        if (!typed.empty())
        {
            applied(controller, app::InsertText{std::string(typed)});
        }
        editing.files().stamp_writes(app::FileStamp{typed.size(), 300});
        const auto written = run_ex(controller, "w");
        expect(editing.files().written_at(new_path) == std::optional{std::string(typed)} &&
                   editing.files().write_mode() == app::FileWriteMode::create_new &&
                   editing.files().stamp_checks() == 1 && notice(written) == "Written" &&
                   active_disk(editing) == app::DiskState::agreed &&
                   written.document.save_state == core::SaveState::saved,
               "the first write checks once, creates the file and agrees with the disk");
        static_cast<void>(run_ex(controller, "w"));
        expect(editing.files().writes() == 2 &&
                   editing.files().write_mode() == app::FileWriteMode::replace,
               "the second write replaces the file like any other document");
    }
}

// 書かずに閉じると、ファイルも履歴も一覧も残らない。`:x` は未変更なら書かない。
void verify_closed_without_writing()
{
    for (const std::string_view command : {"q", "x", "bd"})
    {
        Editing editing;
        prepare(editing);
        static_cast<void>(run_ex(editing.controller(), "tabe C:\\work\\new.txt"));
        const auto closed = run_ex(editing.controller(), std::string(command));
        const std::string told =
            "closing a document never written leaves nothing behind: :" + std::string(command) +
            ", tabs " + std::to_string(closed.tabs.size()) + ", history " +
            std::to_string(editing.history().writes());
        expect(closed.tabs.size() == 1 && editing.files().writes() == 0 &&
                   editing.history().writes() == 0,
               told.c_str());
    }
    Editing editing;
    prepare(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "tabe C:\\work\\new.txt"));
    applied(controller, app::SwitchTab{0});
    applied(controller, app::CloseTab{1});
    expect(editing.history().writes() == 0, "closing it as a parked tab records nothing either");
    Editing last;
    last.files().hold_folder("C:\\work");
    static_cast<void>(run_ex(last.controller(), "tabe C:\\work\\new.txt"));
    static_cast<void>(run_ex(last.controller(), "bd"));
    expect(last.history().writes() == 0, ":bdelete of the last tab records nothing either");
}

// 窓を閉じたときに、一覧と履歴の両方に new.txt が載ったか（片方だけなら値なし）。
[[nodiscard]] std::optional<bool> remembered_after_end(bool saved, std::size_t shown)
{
    Editing editing;
    prepare(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "tabe C:\\work\\new.txt"));
    applied(controller, app::InsertText{"x"});
    if (saved)
    {
        static_cast<void>(run_ex(controller, "w"));
    }
    applied(controller, app::SwitchTab{shown});
    applied(controller, app::EndSession{app::SessionEnd::window_closed});
    const auto session = editing.session().written().value_or(app::Session{{}, 0});
    const auto history = editing.history().written().value_or(app::FileHistory{});
    const bool listed = std::ranges::any_of(session.tabs, [](const app::SessionTab &tab)
                                            { return tab.path.text() == new_path; });
    const bool recorded = std::ranges::any_of(history.files, [](const core::FilePath &path)
                                              { return path.text() == new_path; });
    // a.txt はどちらにも必ず載る（空の一覧で通らない）。
    return listed == recorded && !session.tabs.empty() && !history.files.empty()
               ? std::optional{listed}
               : std::nullopt;
}

// 窓を閉じるときの一覧（FR-009）と履歴に載せない。書いた後は載る。見ているタブも脇のタブも同じ。
void verify_session_and_history()
{
    for (const std::size_t shown : {0U, 1U})
    {
        expect(remembered_after_end(false, shown) == std::optional{false} &&
                   remembered_after_end(true, shown) == std::optional{true},
               "only a written document is remembered for the next start and in the history");
    }
    Editing only;
    only.files().hold_folder("C:\\work");
    static_cast<void>(run_ex(only.controller(), "tabe C:\\work\\new.txt"));
    applied(only.controller(), app::EndSession{app::SessionEnd::last_tab_closed});
    expect(only.history().writes() == 0, "closing the last tab with the window records nothing");
}

// 外で先に出来ていたら書かずに聞く（中身が空でも）。`:w!` と箱の「上書き」は置き換える。
void verify_created_outside()
{
    for (const std::string_view body : {"theirs", ""})
    {
        Editing editing;
        prepare(editing);
        auto &controller = editing.controller();
        static_cast<void>(run_ex(controller, "tabe C:\\work\\new.txt"));
        create_outside(editing, std::string(body));
        static_cast<void>(run_ex(controller, "w"));
        expect(editing.files().writes() == 0 &&
                   question_of(editing) == std::optional{app::OutsideChange::created},
               ":w stops when the file appeared outside");
        applied(controller, app::SaveDocument{path_of(new_path), core::TextEncoding::utf8});
        expect(editing.files().writes() == 0 &&
                   question_of(editing) == std::optional{app::OutsideChange::created},
               "Ctrl+S stops with the same question");
        static_cast<void>(run_ex(controller, "w!"));
        expect(editing.files().writes() == 1 &&
                   editing.files().write_mode() == app::FileWriteMode::replace &&
                   active_disk(editing) == app::DiskState::agreed,
               ":w! overwrites it");
    }
    Editing parked;
    prepare(parked);
    static_cast<void>(run_ex(parked.controller(), "tabe C:\\work\\new.txt"));
    applied(parked.controller(), app::InsertText{"x"});
    applied(parked.controller(), app::NewTab{});
    create_outside(parked, "theirs");
    const auto kept = run_ex(parked.controller(), "wa");
    expect(parked.files().writes() == 0 && notice(kept).find("new.txt") != std::string::npos,
           ":wa leaves a parked document whose file appeared outside");
}

// 確かめと書きの間に出来た: create_new が断り、未保存のまま残る。
void verify_created_in_between()
{
    Editing editing;
    prepare(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "tabe C:\\work\\new.txt"));
    applied(controller, app::InsertText{"x"});
    editing.files().refuse_writes(app::FileFailure::already_exists);
    const auto refused = run_ex(controller, "w");
    expect(editing.files().write_mode() == app::FileWriteMode::create_new &&
               notice(refused) == "E13: File exists" &&
               refused.document.save_state == core::SaveState::modified &&
               active_disk(editing) == app::DiskState::unwritten,
           "a file created between the check and the write is not replaced");
}

// 別の名前への保存は今のまま。`:w 名前` は写しで、文書は名前だけのまま残る。
void verify_other_name()
{
    Editing editing;
    prepare(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "tabe C:\\work\\new.txt"));
    static_cast<void>(run_ex(controller, "w C:\\work\\copy.txt"));
    expect(editing.files().written_path() == "C:\\work\\copy.txt" &&
               active_disk(editing) == app::DiskState::unwritten,
           ":w {file} writes a copy and leaves the document unwritten");
    const auto renamed = run_ex(controller, "saveas C:\\work\\other.txt");
    expect(renamed.document.title.text() == "other.txt" &&
               active_disk(editing) == app::DiskState::agreed,
           ":saveas gives it a file");
}

// `:e!`（ui が聞いた後の ReloadDocument）は空に戻す。外で出来ていれば読む。
void verify_reload()
{
    Editing editing;
    prepare(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "tabe C:\\work\\new.txt"));
    applied(controller, app::InsertText{"x"});
    const auto emptied = controller.apply_frame(app::ReloadDocument{});
    expect(shows_new(emptied) && notice(emptied) == new_notice,
           ":e! on a document never written goes back to the empty one");
    create_outside(editing, "theirs");
    const auto read = controller.apply_frame(app::ReloadDocument{});
    expect(vim_body(read) == "theirs" && active_disk(editing) == app::DiskState::agreed,
           ":e! reads the file once it exists");
}

// 「カスタマイズを開く」の雛形も同じ値。外で先に出来ていたら聞く。履歴には残らない。
void verify_customization_template()
{
    Editing editing;
    editing.nibrc().place(false, false);
    applied(editing.controller(), app::OpenCustomization{});
    const auto path = path_of("C:\\Users\\nib\\.nibrc");
    expect(active_disk(editing) == app::DiskState::unwritten &&
               editing.controller().frame().document.save_state == core::SaveState::modified,
           "the customization template is a named document never written");
    editing.files().hold_stamp(std::string(path.text()), outside_stamp);
    applied(editing.controller(), app::SaveDocument{path, core::TextEncoding::utf8});
    expect(editing.files().writes() == 0 &&
               question_of(editing) == std::optional{app::OutsideChange::created},
           "saving the template stops when a .nibrc appeared outside");
    editing.files().hold_stamp(std::string(path.text()),
                               std::unexpected(app::FileFailure::not_found));
    applied(editing.controller(), app::SaveDocument{path, core::TextEncoding::utf8});
    expect(editing.files().writes() == 1 && active_disk(editing) == app::DiskState::agreed,
           "saving the template creates it");
}

// フォルダをごみ箱へ送っても、書いていない文書は「消えたファイル」にならない（在ったファイルは
// missing になる）。
void verify_trashed_folder()
{
    for (const app::DiskState disk : {app::DiskState::agreed, app::DiskState::unwritten})
    {
        app::Document document{path_of(new_path), core::TextEncoding::utf8, std::size_t{0}};
        document.disk = disk;
        const auto state =
            app::EditorState::create(core::Appearance::dark, core::EditMode::ordinary)
                .with_opened(core::TextBuffer::empty(), std::move(document));
        const auto expected =
            disk == app::DiskState::agreed ? app::DiskState::missing : app::DiskState::unwritten;
        const auto folder = path_of("C:\\work");
        expect(
            state.with_paths_missing(folder).document().disk == expected &&
                state.with_new_tab().with_paths_missing(folder).with_switched(0).document().disk ==
                    expected,
            "a document never written does not become a missing file");
    }
}

// 指した後の new.txt のタブ（1 番目）を残し、a.txt に戻ってから外でファイルが出来た形。
void leave_then_create(Editing &editing, bool typed)
{
    prepare(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "tabe C:\\work\\new.txt"));
    if (typed)
    {
        applied(controller, app::InsertText{"mine"});
    }
    applied(controller, app::SwitchTab{0});
    create_outside(editing, "theirs");
    editing.reads().stamp_at(std::string(new_path), outside_stamp);
}

// 外で出来た後に開く道が着地したら、未変更なら読む（#2251 のレビュー m1）。続く保存は聞かない。
void verify_landing_reads()
{
    Editing editing;
    leave_then_create(editing, false);
    auto &controller = editing.controller();
    const auto landed = controller.apply_frame(app::OpenDocument{path_of(new_path)});
    expect(landed.tabs.size() == 2 && landed.active_tab == 1 && vim_body(landed) == "theirs" &&
               active_disk(editing) == app::DiskState::agreed &&
               landed.document.save_state == core::SaveState::saved,
           "opening a file that appeared outside reads it into its unchanged tab");
    applied(controller, app::InsertText{"x"});
    static_cast<void>(run_ex(controller, "w"));
    expect(editing.files().writes() == 1 && !question_of(editing).has_value(),
           "the text read on landing agrees with the disk");
    Editing command;
    leave_then_create(command, false);
    const auto by_command = run_ex(command.controller(), "tabe C:\\work\\new.txt");
    expect(vim_body(by_command) == "theirs", ":tabedit lands with the same reading");
    Editing denied;
    leave_then_create(denied, false);
    denied.files().hold_at(std::string(new_path), std::unexpected(app::FileFailure::access_denied));
    const auto refused = denied.controller().apply_frame(app::OpenDocument{path_of(new_path)});
    expect(refused.active_tab == 1 && notice(refused).find("new.txt") != std::string::npos &&
               active_disk(denied) == app::DiskState::unwritten,
           "a file that cannot be read on landing is told in one line");
}

// 着地で読んだ文書にも、普通に開いたときの仕上げ（段の幅の推し当て・巨大な行の問い）が付く
// （2 回目のレビュー m1）。
void verify_landing_finishes_like_opening()
{
    Editing guided(SettingsReading{core::feature_set(core::default_editor_settings(),
                                                     core::EditorFeature::indent_guides, true)});
    applied(guided.controller(), app::VisibleLines{10});
    leave_then_create(guided, false);
    guided.files().hold_at(std::string(new_path), Bytes{"a\n  b\n    c\n  d\n"});
    const auto stepped = guided.controller().apply_frame(app::OpenDocument{path_of(new_path)});
    const auto line = std::ranges::find_if(stepped.lines, [](const app::LineView &shown)
                                           { return shown.indent_guides.has_value(); });
    expect(line != stepped.lines.end() &&
               line->indent_guides.value_or(app::IndentGuides{0, 0, 0}).step == 2,
           "the text read on landing guesses its indent unit");
    Editing giant;
    leave_then_create(giant, false);
    giant.files().hold_at(std::string(new_path),
                          Bytes{std::string(core::giant_line_threshold + 1, 'x')});
    expect(giant.controller().apply(app::OpenDocument{path_of(new_path)}).display_question,
           "a giant line read on landing raises the grid question");
}

// 外のファイルが 0 バイトなら、戻す物が無いので知らせず `agreed` へ移すだけ（同 n4）。
void verify_landing_on_empty_file()
{
    Editing editing;
    leave_then_create(editing, false);
    constexpr app::FileStamp empty_stamp{0, 600};
    create_outside(editing, "");
    editing.files().hold_stamp(std::string(new_path), empty_stamp);
    editing.reads().stamp_at(std::string(new_path), empty_stamp);
    const auto landed = editing.controller().apply_frame(app::OpenDocument{path_of(new_path)});
    expect(landed.active_tab == 1 && notice(landed) == "none" &&
               active_disk(editing) == app::DiskState::agreed,
           "landing on an empty file agrees with the disk and says nothing");
}

// 打った後なら本文に触れず 1 行知らせる。無いままなら何も言わない。
void verify_landing_keeps_typed()
{
    Editing editing;
    leave_then_create(editing, true);
    auto &controller = editing.controller();
    const auto landed = controller.apply_frame(app::OpenDocument{path_of(new_path)});
    expect(landed.active_tab == 1 && vim_body(landed) == "mine" &&
               active_disk(editing) == app::DiskState::unwritten &&
               notice(landed) == "「new.txt」は外で先に作られています。保存する時に、どちらを残すか"
                                 "選べます",
           "a typed document keeps its text and says the file appeared outside");
    static_cast<void>(run_ex(controller, "w"));
    expect(editing.files().writes() == 0 && question_of(editing).has_value(),
           "saving it still asks");
    for (const bool typed : {false, true})
    {
        Editing absent;
        leave_then_create(absent, typed);
        absent.files().hold_at(std::string(new_path), std::unexpected(app::FileFailure::not_found));
        absent.files().hold_stamp(std::string(new_path),
                                  std::unexpected(app::FileFailure::not_found));
        const auto same = absent.controller().apply_frame(app::OpenDocument{path_of(new_path)});
        expect(same.active_tab == 1 && vim_body(same) == (typed ? "mine" : "") &&
                   active_disk(absent) == app::DiskState::unwritten && notice(same) == "none",
               "landing while the file is still missing changes nothing and says nothing");
    }
}

// ただの切り替え（帯のクリック・題名のダブルクリック・`gt`）はファイルに触れない。
void verify_switching_reads_nothing()
{
    for (const bool pinned : {false, true})
    {
        Editing editing;
        leave_then_create(editing, false);
        auto &controller = editing.controller();
        const std::size_t reads = editing.reads().requests().size();
        const std::size_t stamps = editing.files().stamp_checks();
        if (pinned)
        {
            applied(controller, app::PinTab{1});
        }
        else
        {
            applied(controller, app::SwitchTab{1});
        }
        applied(controller, app::SwitchTab{0});
        const auto walked = controller.apply_frame(app::WalkRecentTab{core::TabStep::next});
        expect(walked.active_tab == 1 && vim_body(walked).empty(),
               "Ctrl+Tab shows the tab without reading it");
        applied(controller, app::SettleRecentTab{});
        applied(controller, app::SwitchTab{0});
        static_cast<void>(run_ex(controller, "tabnext"));
        const auto shown = controller.frame();
        expect(shown.active_tab == 1 && vim_body(shown).empty() &&
                   editing.reads().requests().size() == reads &&
                   editing.files().stamp_checks() == stamps,
               "switching tabs reads neither the file nor its stamp");
    }
}

// 名前の検査か親のフォルダに掛かっても、在るファイルなら分けて開く（レビュー m2）。
void verify_split_opens_existing()
{
    Editing editing;
    prepare(editing);
    editing.files().hold_at("C:\\deep\\old.txt", Bytes{"old"});
    editing.files().hold_stamp("C:\\deep\\old.txt", outside_stamp);
    const auto opened = run_ex(editing.controller(), "vs C:\\deep\\old.txt");
    expect(opened.layout == core::SplitLayout::vertical && opened.tabs.size() == 2 &&
               vim_body(opened) == "old",
           "a file that exists is opened in the split even when its folder is not seen");
}

// `:wq` `:x` と、閉じるときの「保存する」（ui が送る SaveDocument）。問いが立ち、タブは閉じず
// 未保存のまま残る（レビュー n5）。
void verify_closing_asks()
{
    for (const std::string_view command : {"wq", "x", ""})
    {
        Editing editing;
        prepare(editing);
        auto &controller = editing.controller();
        static_cast<void>(run_ex(controller, "tabe C:\\work\\new.txt"));
        applied(controller, app::InsertText{"mine"});
        create_outside(editing, "theirs");
        const auto stopped = command.empty() ? controller.apply_frame(app::SaveDocument{
                                                   path_of(new_path), core::TextEncoding::utf8})
                                             : run_ex(controller, std::string(command));
        expect(editing.files().writes() == 0 &&
                   question_of(editing) == std::optional{app::OutsideChange::created} &&
                   stopped.tabs.size() == 2 && !stopped.close_request.has_value() &&
                   stopped.document.save_state == core::SaveState::modified,
               "saving to close stops with the question and keeps the tab");
    }
}

// 面の最後の行の出どころ。
[[nodiscard]] std::optional<core::PaletteOrigin> last_origin(const app::EditorFrame &frame)
{
    return frame.command_palette.has_value() && !frame.command_palette.value().rows.empty()
               ? frame.command_palette.value().rows.back().origin
               : std::nullopt;
}

// 選んでいる行の出どころ（窓の先頭は 0 の形だけで使う）。
[[nodiscard]] std::optional<core::PaletteOrigin> selected_origin(const app::EditorFrame &frame)
{
    if (!frame.command_palette.has_value())
    {
        return std::nullopt;
    }
    const auto &shown = frame.command_palette.value();
    return shown.selected < shown.rows.size() ? shown.rows.at(shown.selected).origin : std::nullopt;
}

[[nodiscard]] std::size_t listed_total(const app::EditorFrame &frame)
{
    return frame.command_palette.has_value() ? frame.command_palette.value().total : 0;
}

// 段 2（D197・#2538）: `:e {無い名前}` の面に「新しいファイル」の行。Enter でその名前の空の文書。
void verify_edit_lists_new_file()
{
    Editing editing;
    prepare(editing);
    auto &controller = editing.controller();
    const auto stamps = editing.files().stamp_checks();
    const auto listed = run_ex(controller, "e C:\\work\\new.txt");
    expect(listed_total(listed) == 1 && listed.tabs.size() == 1 &&
               last_origin(listed) == std::optional{core::PaletteOrigin::new_file} &&
               editing.files().stamp_checks() == stamps + 1 && editing.files().writes() == 0 &&
               editing.previews().touches() == 0,
           ":e with a missing name lists one new file row and opens nothing yet");
    const auto opened = controller.apply_frame(app::SubmitCommand{});
    expect(shows_new(opened) && opened.tabs.size() == 2 && notice(opened) == new_notice &&
               !opened.command_palette.has_value() && editing.files().writes() == 0,
           "choosing the row opens an empty document of that name");
    applied(controller, app::SwitchTab{0});
    const auto again = run_ex(controller, "e C:\\work\\new.txt");
    expect(listed_total(again) == 1 &&
               last_origin(again) == std::optional{core::PaletteOrigin::tab},
           "a name that has a tab lists the tab, not a new file");
}

// 行は候補の後ろ。打ち足すと絞り込みの文字として照合し、ファイルには触れない。
void verify_edit_new_file_place()
{
    Editing editing;
    prepare(editing);
    editing.history().serve(app::FileHistory{{path_of("D:\\old\\new.txt")}});
    auto &controller = editing.controller();
    const auto listed = run_ex(controller, "e C:\\work\\new.txt");
    applied(controller, app::CancelCommand{});
    expect(listed_total(listed) == 1, "the full path matches only the new file");
    editing.files().resolve_to(path_of(new_path));
    const auto named = run_ex(controller, "e new.txt");
    expect(listed_total(named) == 2 &&
               selected_origin(named) == std::optional{core::PaletteOrigin::history} &&
               last_origin(named) == std::optional{core::PaletteOrigin::new_file},
           "the row follows the other hits and the first hit stays selected");
    const auto stamps = editing.files().stamp_checks();
    const auto folders = editing.files().folder_checks();
    const auto typed = controller.apply_frame(app::CommandText{"x"});
    expect(listed_total(typed) == 0 && editing.files().stamp_checks() == stamps &&
               editing.files().folder_checks() == folders,
           "typing on filters the row like any other and touches no file");
}

// 行を出さない形: 在るファイル・分からない（読めない）・親が無い・使えない名前・フォルダ・引数
// なし・タブの一覧。Ctrl+P を打って開いた面も今のまま。
void verify_edit_without_new_file()
{
    for (const std::string_view command :
         {"e C:\\work\\a.txt", "e C:\\work\\unknown.txt", "e C:\\gone\\new.txt",
          "e C:\\work\\a<b.txt", "e C:\\work\\sub", "e", "b C:\\work\\new.txt"})
    {
        Editing editing;
        prepare(editing);
        editing.files().hold_folder("C:\\work\\sub");
        editing.files().hold_stamp("C:\\gone\\new.txt",
                                   std::unexpected(app::FileFailure::not_found));
        editing.files().hold_stamp("C:\\work\\a<b.txt",
                                   std::unexpected(app::FileFailure::not_found));
        const auto frame = run_ex(editing.controller(), std::string(command));
        expect(frame.command_palette.has_value() &&
                   last_origin(frame) != std::optional{core::PaletteOrigin::new_file},
               "a name that exists or cannot be written has no new file row");
    }
    Editing present;
    prepare(present);
    present.files().hold_stamp(std::string(new_path), outside_stamp);
    expect(listed_total(run_ex(present.controller(), "e C:\\work\\new.txt")) == 0,
           "a file that exists has no new file row");
    Editing typed;
    prepare(typed);
    applied(typed.controller(), app::OpenCommandPalette{});
    const auto searched = typed.controller().apply_frame(app::CommandText{"C:\\work\\new.txt"});
    expect(listed_total(searched) == 0, "the search typed in Ctrl+P is not a file to create");
}

// 行の上のブックマークは断る（無いファイルを登録しない）。選ぶ前に外で出来ていたら読む。
void verify_edit_new_file_row_edges()
{
    Editing editing;
    prepare(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "e C:\\work\\new.txt"));
    const auto refused = controller.apply_frame(app::ToggleBookmark{});
    expect(editing.bookmarks().writes() == 0 && notice(refused) != "none",
           "a file that does not exist yet cannot be bookmarked");
    create_outside(editing, "theirs");
    const auto opened = controller.apply_frame(app::SubmitCommand{});
    expect(vim_body(opened) == "theirs" && active_disk(editing) == app::DiskState::agreed,
           "a file created before Enter is read like any other");
}

// 起動引数で controller を作る。C:\\work は在り、a.txt のほかは無い。
[[nodiscard]] std::vector<app::OpenDocument>
arguments_of(const std::vector<std::string_view> &names)
{
    std::vector<app::OpenDocument> documents;
    documents.reserve(names.size());
    for (const std::string_view name : names)
    {
        documents.push_back(app::OpenDocument{path_of(name)});
    }
    return documents;
}

void prepare_start(ScriptedFiles &files, ScriptedDocumentReads & /*reads*/)
{
    files.hold_at("C:\\work\\a.txt", Bytes{"a"});
    files.hold_at("C:\\work\\b.txt", Bytes{"b"});
    files.hold_at("C:\\work\\denied.txt", std::unexpected(app::FileFailure::access_denied));
    files.hold_folder("C:\\work");
}

// 段 3（D197・#2538）: 起動引数の無い名前は聞かずに空の文書。在る物は今までどおり。
void verify_start_with_new_file()
{
    Editing one(SessionReading{}, arguments_of({new_path}), prepare_start);
    const auto alone = one.controller().frame();
    expect(shows_new(alone) && alone.tabs.size() == 1 && notice(alone) == new_notice &&
               one.files().writes() == 0 && one.files().stamp_checks() == 0 &&
               one.files().folder_checks() == 1,
           "a missing argument starts with an empty document of that name");
    Editing mixed(
        SessionReading{},
        arguments_of({"C:\\work\\a.txt", new_path, "C:\\work\\b.txt", "C:\\work\\last.txt"}),
        prepare_start);
    const auto all = mixed.controller().frame();
    expect(all.tabs.size() == 4 && all.active_tab == 3 && all.tabs.at(0).title.text() == "a.txt" &&
               all.tabs.at(1).title.text() == "new.txt" &&
               all.tabs.at(1).disk == app::DiskState::unwritten &&
               all.tabs.at(2).title.text() == "b.txt" &&
               all.tabs.at(3).title.text() == "last.txt" &&
               !all.document.last_failure.has_value() && mixed.files().folder_checks() == 2,
           "each missing argument gets its own empty document in the order given");
}

// 見つからない以外の失敗と、書けない名前は今までどおり失敗の箱。起動の後の OpenDocument も同じ。
void verify_start_failures()
{
    for (const auto &[name, failure] :
         {std::pair{std::string_view{"C:\\work\\denied.txt"}, app::FileFailure::access_denied},
          std::pair{std::string_view{"C:\\gone\\new.txt"}, app::FileFailure::not_found},
          std::pair{std::string_view{"C:\\work\\a<b.txt"}, app::FileFailure::not_found}})
    {
        Editing editing(SessionReading{}, arguments_of({name}), prepare_start);
        const auto frame = editing.controller().frame();
        expect(frame.tabs.size() == 1 && !frame.document.path.has_value() &&
                   frame.document.last_failure == std::optional{failure},
               "an argument that cannot become a new document still fails with the dialog");
    }
    Editing started(SessionReading{}, arguments_of({"C:\\work\\a.txt"}), prepare_start);
    applied(started.controller(), app::OpenDocument{path_of(new_path)});
    const auto later = started.controller().frame();
    expect(later.tabs.size() == 1 &&
               later.document.last_failure == std::optional{app::FileFailure::not_found},
           "opening a missing file after the start is still a failure");
}

// new.txt に打った本文を合図で退避した写し。
[[nodiscard]] app::AutosaveSnapshot drafted()
{
    Editing editing;
    prepare(editing);
    static_cast<void>(run_ex(editing.controller(), "tabe C:\\work\\new.txt"));
    applied(editing.controller(), app::InsertText{"draft"});
    applied(editing.controller(), app::AutosaveTick{});
    return editing.autosave().stored().back();
}

// 次の起動の残骸として戻す。戻す前に問うだけでは印を読まない。
void restore(Editing &editing, const app::AutosaveRemnant &remnant)
{
    editing.autosave().remain(remnant, "draft");
    static_cast<void>(editing.controller().autosave_remnants());
    expect(editing.files().stamp_checks() == 0, "listing the remnants reads no stamp");
    applied(editing.controller(), app::RestoreAutosave{});
}

[[nodiscard]] app::AutosaveRemnant remnant_of(const app::AutosaveSnapshot &snapshot)
{
    return app::AutosaveRemnant{"2533/0",       snapshot.id,    snapshot.path,
                                snapshot.title, snapshot.caret, snapshot.form};
}

// 退避から戻しても「まだ書いていない」のまま（#2533）。形の無い前の版の残骸も同じ。最初の保存は
// 新しく作る。
void verify_restored_unwritten()
{
    for (const bool formed : {true, false})
    {
        Editing editing;
        prepare(editing);
        auto remnant = remnant_of(drafted());
        if (!formed)
        {
            remnant.form.reset();
        }
        restore(editing, remnant);
        const auto shown = editing.controller().frame();
        expect(shown.document.path == std::optional{path_of(new_path)} &&
                   vim_body(shown) == "draft" &&
                   shown.document.save_state == core::SaveState::modified &&
                   active_disk(editing) == app::DiskState::unwritten &&
                   editing.files().stamp_checks() == 1,
               "a draft whose file does not exist comes back as never written, with one check");
        static_cast<void>(run_ex(editing.controller(), "w"));
        expect(editing.files().written_at(new_path) == std::optional{std::string("draft")} &&
                   editing.files().write_mode() == app::FileWriteMode::create_new &&
                   active_disk(editing) == app::DiskState::agreed,
               "its first write creates the file");
    }
}

// 戻した後に外で同じ名前が出来たら、書かずに聞く。
void verify_restored_created_outside()
{
    Editing editing;
    prepare(editing);
    restore(editing, remnant_of(drafted()));
    create_outside(editing, "theirs");
    static_cast<void>(run_ex(editing.controller(), "w"));
    expect(question_of(editing) == std::optional{app::OutsideChange::created} &&
               editing.files().writes() == 0,
           "a file made outside after the restore is not overwritten without asking");
}

// 戻して書かずに窓を閉じても、一覧にも履歴にも名前を残さない（a.txt は載る）。
void verify_restored_not_remembered()
{
    for (const std::size_t shown : {0U, 1U})
    {
        Editing editing;
        prepare(editing);
        restore(editing, remnant_of(drafted()));
        applied(editing.controller(), app::SwitchTab{shown});
        applied(editing.controller(), app::EndSession{app::SessionEnd::window_closed});
        const auto session = editing.session().written().value_or(app::Session{{}, 0});
        const auto history = editing.history().written().value_or(app::FileHistory{});
        expect(session.tabs.size() == 1 && session.tabs.front().path.text() == "C:\\work\\a.txt" &&
                   history.files == std::vector{path_of("C:\\work\\a.txt")},
               "a restored draft never written is remembered nowhere");
    }
    Editing closed;
    prepare(closed);
    restore(closed, remnant_of(drafted()));
    static_cast<void>(run_ex(closed.controller(), "bd!"));
    expect(closed.controller().frame().tabs.size() == 1 && closed.history().writes() == 0,
           "closing the restored draft records nothing");
}

// ファイルが在る・読めない・無題は今までどおり。無題は印を読まない。
void verify_restored_others_agree()
{
    using Stamp = std::expected<app::FileStamp, app::FileFailure>;
    const auto snapshot = drafted();
    for (const Stamp stamp :
         {Stamp{outside_stamp}, Stamp{std::unexpected(app::FileFailure::unreadable)}})
    {
        Editing editing;
        prepare(editing);
        editing.files().hold_stamp(std::string(new_path), stamp);
        restore(editing, remnant_of(snapshot));
        expect(active_disk(editing) == app::DiskState::agreed &&
                   editing.files().stamp_checks() == 1,
               "a file that exists or cannot be looked at is restored as before");
    }
    Editing untitled;
    prepare(untitled);
    auto remnant = remnant_of(snapshot);
    remnant.path.reset();
    restore(untitled, remnant);
    expect(active_disk(untitled) == app::DiskState::agreed && untitled.files().stamp_checks() == 0,
           "an untitled draft is restored as before without looking at any file");
}
} // namespace

void verify_unwritten_document_contracts()
{
    verify_open_forms();
    verify_open_places();
    verify_refused_names();
    verify_other_ways_unchanged();
    verify_first_write();
    verify_closed_without_writing();
    verify_session_and_history();
    verify_created_outside();
    verify_created_in_between();
    verify_other_name();
    verify_reload();
    verify_customization_template();
    verify_trashed_folder();
    verify_landing_reads();
    verify_landing_finishes_like_opening();
    verify_landing_on_empty_file();
    verify_landing_keeps_typed();
    verify_switching_reads_nothing();
    verify_split_opens_existing();
    verify_closing_asks();
    verify_edit_lists_new_file();
    verify_edit_new_file_place();
    verify_edit_without_new_file();
    verify_edit_new_file_row_edges();
    verify_start_with_new_file();
    verify_start_failures();
    verify_restored_unwritten();
    verify_restored_created_outside();
    verify_restored_not_remembered();
    verify_restored_others_agree();
}
} // namespace nenenib::tests
