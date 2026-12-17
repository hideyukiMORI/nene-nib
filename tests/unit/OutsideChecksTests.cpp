// 外で書き換わったファイルに気付く（#2327・ADR 0202 の段 2）。窓が前面に戻った合図と `:checktime`
// の 印の確かめ（決定 2・3）・中身の比べと聞かずの読み直し（決定 4・5）・タブの印の値（決定 7）・
// `autoread`（決定 8）・自分の保存と確かめの行き違い。印は替え玉が試験の決めた値を返し、時計は
// 読まない。裏の仕事は替え玉が預け、試験が finish で届ける（時計で待たない）。
#include "CancelCommand.hpp"
#include "CheckOutsideChanges.hpp"
#include "CloseTab.hpp"
#include "DiskState.hpp"
#include "DocumentReadThread.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FileWriteMode.hpp"
#include "FirstFramePresented.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InsertText.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "SaveDocument.hpp"
#include "SaveGuard.hpp"
#include "SaveIdentity.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WindowActivated.hpp"
#include "WorkCompleted.hpp"

#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using app::DiskState;
using app::FileStamp;

constexpr char note[] = "C:\\work\\note.txt";
constexpr char other[] = "C:\\work\\other.txt";
constexpr FileStamp opened_stamp{6, 100};
constexpr FileStamp outside_stamp{19, 200};
constexpr FileStamp saved_stamp{12, 300};

// note.txt を "alpha\n" と印 opened_stamp で開く（未保存の変更なし）。
void open_note(Editing &editing)
{
    // 起動の表示を済ませる（その後の前面化から確かめる・追補 4）。
    applied(editing.controller(), app::FirstFramePresented{});
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    editing.files().hold_at(note, Bytes{"alpha\n"});
    editing.files().hold_stamp(note, opened_stamp);
    editing.reads().stamp_at(note, opened_stamp);
    editing.stamps().hold(note, opened_stamp);
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(note).value()});
}

// 外の道具が path を bytes に書き換え、印を stamp にした。
void write_outside(Editing &editing, const char *path, std::string bytes, FileStamp stamp)
{
    editing.files().hold_at(path, Bytes{std::move(bytes)});
    editing.files().hold_stamp(path, stamp);
    editing.reads().stamp_at(path, stamp);
    editing.stamps().hold(path, stamp);
}

// 窓が前面に戻り、印の答えが届く（裏の読みはまだ届けない）。
void activate(Editing &editing)
{
    applied(editing.controller(), app::WindowActivated{});
    editing.stamps().finish();
    applied(editing.controller(), app::WorkCompleted{});
}

// 預けた比べの読みを届ける。
void finish_reads(Editing &editing)
{
    editing.reads().finish_all();
    applied(editing.controller(), app::WorkCompleted{});
}

[[nodiscard]] app::SaveDocument save_note()
{
    return app::SaveDocument{core::FilePath::parse(note).value(), core::TextEncoding::utf8,
                             app::FileWriteMode::replace, app::SaveIdentity::update_document,
                             app::SaveGuard::check};
}

[[nodiscard]] DiskState active_disk(Editing &editing)
{
    const auto frame = editing.controller().frame();
    return frame.tabs.at(editing.controller().active_tab()).disk;
}

[[nodiscard]] core::SaveState save_state_of(Editing &editing)
{
    return editing.controller().delivery().document.save_state;
}

[[nodiscard]] bool has_message(Editing &editing)
{
    return editing.controller().frame().command_message.has_value();
}

[[nodiscard]] std::size_t worker_reads(Editing &editing)
{
    std::size_t count = 0;
    for (const auto &request : editing.reads().requests())
    {
        count += request.thread == app::DocumentReadThread::worker ? 1U : 0U;
    }
    return count;
}

// 未保存の変更が無いタブ: 印を確かめ（合図の時点では本文に触れない）、違えば裏で読み、聞かずに読み
// 直して保存済みのまま 1 行。undo の 1 歩で前の本文へ戻る。
void verify_clean_tab_reloads()
{
    Editing editing;
    open_note(editing);
    write_outside(editing, note, "alpha\nfrom outside\n", outside_stamp);
    applied(editing.controller(), app::WindowActivated{});
    expect(editing.stamps().checks() == 1 && editing.controller().text().text() == "alpha\n" &&
               worker_reads(editing) == 0,
           "the activation only asks for the stamps in the background");
    editing.stamps().finish();
    applied(editing.controller(), app::WorkCompleted{});
    expect(worker_reads(editing) == 1 && editing.controller().text().text() == "alpha\n",
           "a new stamp asks for one background read and leaves the text alone");
    finish_reads(editing);
    expect(editing.controller().text().text() == "alpha\nfrom outside\n" &&
               save_state_of(editing) == core::SaveState::saved &&
               active_disk(editing) == DiskState::agreed && has_message(editing),
           "a clean tab changed outside is reloaded without asking, stays saved and says so");
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
    expect(editing.controller().text().text() == "alpha\n" &&
               save_state_of(editing) == core::SaveState::modified,
           "one undo brings back the text before the automatic reload");
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::redo});
    activate(editing);
    expect(worker_reads(editing) == 1, "the reloaded stamp is the one the next check agrees with");
}

// 未保存の変更があるタブ: 本文に触れず diverged の印と 1 行。保存の時に聞く（段 1
// の問い）。同じ外の 版では 2 回目の合図で知らせ直さない。
void verify_unsaved_tab_diverges()
{
    Editing editing;
    open_note(editing);
    applied(editing.controller(), app::InsertText{"typed "});
    const std::string typed = editing.controller().text().text();
    write_outside(editing, note, "alpha\nfrom outside\n", outside_stamp);
    activate(editing);
    finish_reads(editing);
    expect(editing.controller().text().text() == typed &&
               save_state_of(editing) == core::SaveState::modified &&
               active_disk(editing) == DiskState::diverged && has_message(editing),
           "an unsaved tab changed outside keeps its text and shows the mark and one line");
    applied(editing.controller(), app::InsertText{"x"});
    activate(editing);
    expect(worker_reads(editing) == 1 && !has_message(editing) &&
               active_disk(editing) == DiskState::diverged,
           "the same outside version is not told twice");
    applied(editing.controller(), save_note());
    expect(editing.files().writes() == 0 &&
               editing.controller().delivery().outside_question.has_value(),
           "saving a diverged tab still asks");
}

// 時刻だけ変わった（中身は同じ）: 何も言わず、印を新しくする（次の確かめは読まない）。
void verify_touch_is_quiet()
{
    Editing editing;
    open_note(editing);
    write_outside(editing, note, "alpha\n", outside_stamp);
    activate(editing);
    finish_reads(editing);
    expect(editing.controller().text().text() == "alpha\n" && !has_message(editing) &&
               active_disk(editing) == DiskState::agreed &&
               editing.controller().history().size() == 0,
           "a new stamp over the same text says nothing and edits nothing");
    activate(editing);
    expect(worker_reads(editing) == 1, "the touched stamp is remembered");
}

// 脇のタブは印が違えば unverified を置くだけで読まない。切り替えたときに 1 回だけ裏で読む。
void verify_parked_tab_reads_on_switch()
{
    Editing editing;
    open_note(editing);
    editing.files().hold_at(other, Bytes{"other\n"});
    editing.stamps().hold(other, opened_stamp);
    editing.reads().stamp_at(other, opened_stamp);
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(other).value()});
    write_outside(editing, note, "alpha\nfrom outside\n", outside_stamp);
    activate(editing);
    expect(worker_reads(editing) == 0 &&
               editing.controller().frame().tabs.at(0).disk == DiskState::unverified,
           "a parked tab changed outside is marked and not read yet");
    applied(editing.controller(), app::SwitchTab{0});
    expect(worker_reads(editing) == 1 && editing.controller().text().text() == "alpha\n",
           "switching to the parked tab asks for one background read without waiting");
    finish_reads(editing);
    expect(editing.controller().text().text() == "alpha\nfrom outside\n" &&
               active_disk(editing) == DiskState::agreed,
           "the parked tab is reloaded after the switch");
    applied(editing.controller(), app::SwitchTab{1});
    applied(editing.controller(), app::SwitchTab{0});
    expect(worker_reads(editing) == 1, "a checked tab is not read again on the next switch");
}

// 読みの途中で脇へ移ったタブの答えは使わず、unverified のまま残して戻ったときに読み直す。
void verify_read_for_left_tab()
{
    Editing editing;
    open_note(editing);
    editing.files().hold_at(other, Bytes{"other\n"});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(other).value()});
    applied(editing.controller(), app::SwitchTab{0});
    write_outside(editing, note, "alpha\nfrom outside\n", outside_stamp);
    activate(editing);
    applied(editing.controller(), app::SwitchTab{1});
    finish_reads(editing);
    expect(editing.controller().frame().tabs.at(0).disk == DiskState::unverified,
           "an answer for a tab that was left is dropped");
    applied(editing.controller(), app::SwitchTab{0});
    finish_reads(editing);
    expect(worker_reads(editing) == 2 &&
               editing.controller().text().text() == "alpha\nfrom outside\n",
           "coming back reads the tab again");
}

// `noautoread`: 未保存の変更が無くても読み直さず、印と 1 行。保存の確かめは切り替えに依らない。
void verify_noautoread()
{
    Editing editing;
    open_note(editing);
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(run_ex(editing.controller(), "set noautoread"));
    write_outside(editing, note, "alpha\nfrom outside\n", outside_stamp);
    activate(editing);
    finish_reads(editing);
    expect(editing.controller().text().text() == "alpha\n" &&
               active_disk(editing) == DiskState::diverged && has_message(editing),
           "with noautoread a clean tab is marked instead of reloaded");
    applied(editing.controller(), save_note());
    expect(editing.files().writes() == 0 &&
               editing.controller().delivery().outside_question.has_value(),
           "the save check does not depend on autoread");
}

// 消えた: missing と名前つきの 1 行（取り消し線の値）。戻ったら 1 行知らせて中身を比べ直す。
void verify_missing_and_back()
{
    Editing editing;
    open_note(editing);
    editing.stamps().hold(note, std::unexpected(app::FileFailure::not_found));
    activate(editing);
    const auto message = editing.controller().frame().command_message;
    expect(active_disk(editing) == DiskState::missing && message.has_value() &&
               message.value().text().find("note.txt") != std::string_view::npos &&
               worker_reads(editing) == 0,
           "a file deleted outside is marked missing with its name");
    applied(editing.controller(), app::SelectEditMode{core::EditMode::ordinary});
    activate(editing);
    expect(!has_message(editing), "a file still missing is not told again");
    editing.stamps().hold(note, std::unexpected(app::FileFailure::access_denied));
    activate(editing);
    expect(active_disk(editing) == DiskState::missing,
           "a stamp that cannot be read changes nothing");
    write_outside(editing, note, "alpha\n", opened_stamp);
    activate(editing);
    expect(has_message(editing) && worker_reads(editing) == 1,
           "a file that came back is told and compared again");
    finish_reads(editing);
    expect(active_disk(editing) == DiskState::agreed, "the same text back clears the mark");
}

// 自分の保存と確かめの行き違い: 印の答えも比べの読みも、届いた時点で文書の印が頼んだ時と違えば
// 捨てる（保存の直後の古い答えで読み直さない）。
void verify_own_save_crosses_check()
{
    Editing editing;
    open_note(editing);
    // 確かめの答えは外の印を運ぶが、届く前に自分の保存が通る（ファイルの印は開いたときのまま）。
    editing.stamps().hold(note, outside_stamp);
    applied(editing.controller(), app::WindowActivated{});
    applied(editing.controller(), app::InsertText{"x"});
    editing.files().stamp_writes(saved_stamp);
    applied(editing.controller(), save_note());
    editing.stamps().finish();
    applied(editing.controller(), app::WorkCompleted{});
    expect(editing.files().writes() == 1 && worker_reads(editing) == 0 &&
               active_disk(editing) == DiskState::agreed,
           "a stamp answer older than the own save is dropped");
    Editing reading;
    open_note(reading);
    write_outside(reading, note, "alpha\nfrom outside\n", outside_stamp);
    activate(reading);
    reading.files().hold_at(note, Bytes{"alpha\n"});
    reading.files().hold_stamp(note, opened_stamp);
    applied(reading.controller(), app::InsertText{"x"});
    reading.files().stamp_writes(saved_stamp);
    applied(reading.controller(), save_note());
    const std::string saved = reading.controller().text().text();
    finish_reads(reading);
    expect(reading.files().writes() == 1 && reading.controller().text().text() == saved &&
               save_state_of(reading) == core::SaveState::saved,
           "a background read older than the own save does not reload");
}

// 使う人の操作の途中（入力行・面）は揃った答えを採らず、終わった意図の出口で採る。
void verify_held_while_midway()
{
    Editing editing;
    open_note(editing);
    write_outside(editing, note, "alpha\nfrom outside\n", outside_stamp);
    activate(editing);
    applied(editing.controller(), app::OpenCommandPalette{});
    finish_reads(editing);
    expect(editing.controller().text().text() == "alpha\n",
           "a reload waits while the palette is open");
    applied(editing.controller(), app::CancelCommand{});
    expect(editing.controller().text().text() == "alpha\nfrom outside\n",
           "the held reload lands when the palette closes");
}

// `:checktime` と操作は合図と同じ確かめを頼む（使う人の操作の側）。印の無い文書は頼まない。
void verify_check_time()
{
    Editing editing;
    open_note(editing);
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(run_ex(editing.controller(), "checkt"));
    applied(editing.controller(), app::CheckOutsideChanges{});
    expect(editing.stamps().checks() == 2 && editing.stamps().requests().back().targets.size() == 1,
           ":checktime and the operation ask for the open file's stamp");
    expect(run_ex(editing.controller(), "checktime x").command_message.has_value() &&
               editing.stamps().checks() == 2,
           ":checktime refuses an argument");
    Editing untitled;
    applied(untitled.controller(), app::CheckOutsideChanges{});
    applied(untitled.controller(), app::WindowActivated{});
    expect(untitled.stamps().checks() == 0, "nothing with a stamp asks nothing");
}

// 起動の表示の間（最初の frame の合図の前）に来た前面化は何も頼まない。次の前面化から確かめる。
// 前面に出られずに起動したときは、後で初めて戻った前面化が確かめる（追補 4）。
void verify_startup_activation()
{
    for (const bool shown_in_front : {true, false})
    {
        Editing editing;
        applied(editing.controller(), app::VisibleLines{vim_visible_lines});
        editing.files().hold_at(note, Bytes{"alpha\n"});
        editing.reads().stamp_at(note, opened_stamp);
        editing.stamps().hold(note, opened_stamp);
        applied(editing.controller(), app::OpenDocument{core::FilePath::parse(note).value()});
        if (shown_in_front)
        {
            applied(editing.controller(), app::WindowActivated{});
        }
        applied(editing.controller(), app::FirstFramePresented{});
        expect(editing.stamps().checks() == 0, "the start display asks nothing");
        applied(editing.controller(), app::WindowActivated{});
        expect(editing.stamps().checks() == 1,
               shown_in_front ? "the next activation checks the open files"
                              : "the first return to a window started behind checks the files");
    }
}

// 答えの前に対象のタブを閉じて確かめ直しても、残った答えは引いて棚を空にする。棚は空から 1 つ以上に
// なったときだけ合図を出すので、残すと次の確かめの合図が出ない（レビュー 1）。
void verify_stale_answer_is_drained()
{
    Editing editing;
    editing.files().hold_at(other, Bytes{"other\n"});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(other).value()});
    open_note(editing);
    applied(editing.controller(), app::WindowActivated{});
    applied(editing.controller(), app::CloseTab{1});
    applied(editing.controller(), app::CheckOutsideChanges{});
    editing.stamps().finish();
    applied(editing.controller(), app::WorkCompleted{});
    open_note(editing);
    write_outside(editing, note, "alpha\nfrom outside\n", outside_stamp);
    applied(editing.controller(), app::WindowActivated{});
    editing.stamps().finish();
    applied(editing.controller(), app::WorkCompleted{});
    expect(editing.stamps().signals() == 2 && worker_reads(editing) == 1,
           "an answer for a closed tab is drained so the next check signals and is judged");
}

// 読みを頼んだ後・答えの前に打鍵したら、答えでは読み直さず diverged（本文を失わない）。
void verify_typed_before_answer()
{
    Editing editing;
    open_note(editing);
    write_outside(editing, note, "alpha\nfrom outside\n", outside_stamp);
    activate(editing);
    applied(editing.controller(), app::InsertText{"typed "});
    const std::string typed = editing.controller().text().text();
    finish_reads(editing);
    expect(editing.controller().text().text() == typed &&
               active_disk(editing) == DiskState::diverged,
           "typing before the answer keeps the typed text and marks the tab");
}

// 読みの失敗: 拒否と decode できないは agreed で黙る。読む前と後で印が違ったら unverified のまま、
// その場では読み直さず、次の前面化で読み直す（追補 4）。
void verify_failed_reads()
{
    for (const auto failure : {app::FileFailure::access_denied, app::FileFailure::undecodable})
    {
        Editing editing;
        open_note(editing);
        write_outside(editing, note, "alpha\nfrom outside\n", outside_stamp);
        activate(editing);
        editing.reads().fail(editing.reads().requests().back().ticket, failure);
        applied(editing.controller(), app::WorkCompleted{});
        expect(active_disk(editing) == DiskState::agreed && !has_message(editing) &&
                   editing.controller().text().text() == "alpha\n",
               "a refused or undecodable compare read says nothing and changes nothing");
    }
    Editing editing;
    open_note(editing);
    write_outside(editing, note, "alpha\nfrom outside\n", outside_stamp);
    activate(editing);
    editing.reads().fail(editing.reads().requests().back().ticket,
                         app::FileFailure::changed_while_reading);
    applied(editing.controller(), app::WorkCompleted{});
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    expect(active_disk(editing) == DiskState::unverified && worker_reads(editing) == 1 &&
               editing.controller().text().text() == "alpha\n",
           "a file that changed while read stays unverified and is not read again at once");
    activate(editing);
    finish_reads(editing);
    expect(worker_reads(editing) == 2 &&
               editing.controller().text().text() == "alpha\nfrom outside\n",
           "the next activation reads it again");
}

// 外で空になったファイルは、未保存の変更が無くても聞かずには読み直さない（書いている途中かも）。
void verify_emptied_file_is_not_taken()
{
    Editing editing;
    open_note(editing);
    write_outside(editing, note, "", outside_stamp);
    activate(editing);
    finish_reads(editing);
    expect(editing.controller().text().text() == "alpha\n" &&
               active_disk(editing) == DiskState::diverged && has_message(editing),
           "an emptied file is marked instead of replacing the text");
}

// ほかの書き手が書き込みで開いたまま（メモリーマップで埋める途中かも）のファイルは、未保存の変更が
// 無くても差し替えず、その読みの印を採らない。その後の保存は外の変更を聞く。書き手が閉じた後の
// 確かめは今までどおり読み直す（追補 4）。
void verify_writer_open_is_not_taken()
{
    Editing editing;
    open_note(editing);
    write_outside(editing, note, "alpha\nhalf", outside_stamp);
    editing.reads().writer_at(note, true);
    activate(editing);
    finish_reads(editing);
    expect(editing.controller().text().text() == "alpha\n" &&
               active_disk(editing) == DiskState::diverged && has_message(editing),
           "a file held open by a writer is marked instead of replacing the text");
    Editing saving;
    open_note(saving);
    write_outside(saving, note, "alpha\nhalf", outside_stamp);
    saving.reads().writer_at(note, true);
    activate(saving);
    finish_reads(saving);
    applied(saving.controller(), app::InsertText{"x"});
    applied(saving.controller(), save_note());
    expect(saving.files().writes() == 0 &&
               saving.controller().delivery().outside_question.has_value(),
           "a save after a read beside a writer asks about the outside change");
    write_outside(editing, note, "alpha\nwhole\n", outside_stamp);
    editing.reads().writer_at(note, false);
    activate(editing);
    finish_reads(editing);
    expect(editing.controller().text().text() == "alpha\nwhole\n" &&
               active_disk(editing) == DiskState::agreed,
           "after the writer closes the next check reloads the file");
}
} // namespace

void verify_outside_checks()
{
    verify_clean_tab_reloads();
    verify_unsaved_tab_diverges();
    verify_touch_is_quiet();
    verify_parked_tab_reads_on_switch();
    verify_read_for_left_tab();
    verify_noautoread();
    verify_missing_and_back();
    verify_own_save_crosses_check();
    verify_held_while_midway();
    verify_check_time();
    verify_startup_activation();
    verify_stale_answer_is_drained();
    verify_typed_before_answer();
    verify_failed_reads();
    verify_emptied_file_is_not_taken();
    verify_writer_open_is_not_taken();
}
} // namespace nenenib::tests
