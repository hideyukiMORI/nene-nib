// 外で書き換わったファイル（#2166・ADR 0202 の段 1）。保存の前の確かめ（決定 6）・読み直し（決定
// 5）・ 印の持ち回り（決定 1・2）・stamp を呼ぶ道の数（決定
// 9）。印は替え玉が試験の決めた値を返し、時計は 読まない。問いの箱と答えの後の一歩は ui の
// --save-question（nib_window_tests）が見る。
#include "Editing.hpp"
#include "EditorOperation.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InputText.hpp"
#include "OpenDocument.hpp"
#include "OutsideQuestion.hpp"
#include "ReloadDocument.hpp"
#include "SaveDocument.hpp"
#include "SaveGuard.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <optional>
#include <string>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using app::FileStamp;
using app::OutsideQuestion;

constexpr char note[] = "C:\\work\\note.txt";
constexpr FileStamp opened_stamp{6, 100};
constexpr FileStamp outside_stamp{6, 200};
constexpr FileStamp saved_stamp{12, 300};

// note.txt を "alpha\n" と印 opened_stamp で開き、"typed " を打つ。
void open_typed(Editing &editing)
{
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    editing.files().hold(Bytes{"alpha\n"});
    editing.files().hold_stamp(note, opened_stamp);
    editing.reads().stamp_at(note, opened_stamp);
    applied(editing.controller(), app::OpenDocument{sample_path()});
    applied(editing.controller(), app::InsertText{"typed "});
}

[[nodiscard]] app::SaveDocument save_note(app::SaveGuard guard = app::SaveGuard::check)
{
    return app::SaveDocument{sample_path(), core::TextEncoding::utf8, app::FileWriteMode::replace,
                             app::SaveIdentity::update_document, guard};
}

[[nodiscard]] std::optional<OutsideQuestion> question_of(Editing &editing)
{
    return editing.controller().delivery().outside_question;
}

[[nodiscard]] core::SaveState save_state_of(Editing &editing)
{
    return editing.controller().delivery().document.save_state;
}

// 外で中身が替わった: 保存は書かずに問いを立て、未保存のまま。上書きの答え（guard overwrite）は
// 確かめずに書く。書いた後の印を覚えるので、続く保存は問わない。
void verify_changed_outside()
{
    Editing editing;
    open_typed(editing);
    editing.files().hold(Bytes{"alpha\nfrom outside\n"});
    editing.files().hold_stamp(note, outside_stamp);
    applied(editing.controller(), save_note());
    expect(editing.files().writes() == 0 && editing.files().stamp_checks() == 1 &&
               question_of(editing) == OutsideQuestion::changed &&
               save_state_of(editing) == core::SaveState::modified,
           "a save over a file changed outside writes nothing and asks once");
    applied(editing.controller(), app::InsertText{"x"});
    expect(!question_of(editing).has_value(), "the question lasts one intent");
    editing.files().stamp_writes(saved_stamp);
    applied(editing.controller(), save_note(app::SaveGuard::overwrite));
    expect(editing.files().writes() == 1 && editing.files().stamp_checks() == 1 &&
               save_state_of(editing) == core::SaveState::saved,
           "overwrite writes past the check without reading the stamp");
    applied(editing.controller(), app::InsertText{"y"});
    applied(editing.controller(), save_note());
    expect(editing.files().writes() == 2 && editing.files().stamp_checks() == 2 &&
               !question_of(editing).has_value(),
           "the stamp the write returned is the stamp the next save agrees with");
}

// 印だけが替わり中身が保存時点の本文と同じ（触っただけ・同じ中身で上書き）: 読んで比べて書く。
void verify_touched_outside()
{
    Editing editing;
    open_typed(editing);
    editing.files().hold_stamp(note, outside_stamp);
    const std::size_t reads = editing.reads().requests().size();
    applied(editing.controller(), save_note());
    expect(editing.files().writes() == 1 && !question_of(editing).has_value() &&
               editing.reads().requests().size() == reads + 1,
           "a new stamp over the same saved text is read once, compared and written");
}

// 外で消えた: 問い missing を立てて書かない。元の場所に作り直す（overwrite）は書く。
void verify_missing_outside()
{
    Editing editing;
    open_typed(editing);
    editing.files().hold_stamp(note, std::unexpected(app::FileFailure::not_found));
    applied(editing.controller(), save_note());
    expect(editing.files().writes() == 0 && question_of(editing) == OutsideQuestion::missing,
           "a save over a file deleted outside asks where to save");
    applied(editing.controller(), save_note(app::SaveGuard::overwrite));
    expect(editing.files().writes() == 1 && save_state_of(editing) == core::SaveState::saved,
           "recreating writes the file where it was");
}

// 印を読めない（拒否など）は確かめを諦めて保存を続ける。印の無い文書（無題・印を返さない読み）は
// stamp を呼ばない。
void verify_unknown_stamp()
{
    Editing refused;
    open_typed(refused);
    refused.files().hold_stamp(note, std::unexpected(app::FileFailure::access_denied));
    applied(refused.controller(), save_note());
    expect(refused.files().writes() == 1 && !question_of(refused).has_value(),
           "a stamp that cannot be read does not stop the save");
    Editing unstamped;
    applied(unstamped.controller(), app::VisibleLines{vim_visible_lines});
    unstamped.files().hold(Bytes{"alpha\n"});
    applied(unstamped.controller(), app::OpenDocument{sample_path()});
    applied(unstamped.controller(), app::InsertText{"typed "});
    applied(unstamped.controller(), save_note());
    expect(unstamped.files().writes() == 1 && unstamped.files().stamp_checks() == 0,
           "a document without a stamp saves without asking the port");
}

// Ex の保存（決定 6）: `:w` は確かめる・`:w!` は確かめない・`:w 別の名前` は確かめない・
// 変わっていない `:up` は印を読まない。
void verify_ex_saves()
{
    Editing editing;
    open_typed(editing);
    editing.files().stamp_writes(saved_stamp);
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    editing.files().hold(Bytes{"changed outside\n"});
    editing.files().hold_stamp(note, outside_stamp);
    static_cast<void>(run_ex(editing.controller(), "w"));
    expect(editing.files().writes() == 0 && editing.files().stamp_checks() == 1,
           ":w over a file changed outside writes nothing");
    static_cast<void>(run_ex(editing.controller(), "w C:\\work\\other.txt"));
    expect(editing.files().writes() == 1 && editing.files().stamp_checks() == 1,
           ":w to another name does not read the stamp");
    static_cast<void>(run_ex(editing.controller(), "w!"));
    expect(editing.files().writes() == 2 && editing.files().stamp_checks() == 1,
           ":w! writes past the check");
    static_cast<void>(run_ex(editing.controller(), "up"));
    expect(editing.files().writes() == 2 && editing.files().stamp_checks() == 1,
           ":up with nothing to write never reads the stamp");
    // `!` の付いた保存は全部、問いを飛ばす（ADR 0202 の 2026-12-07 の追補）。
    editing.files().hold_stamp(note, outside_stamp);
    applied(editing.controller(), app::InsertText{"x"});
    static_cast<void>(run_ex(editing.controller(), "up"));
    expect(editing.files().writes() == 2 && editing.files().stamp_checks() == 2,
           ":up over a file changed outside asks instead of writing");
    static_cast<void>(run_ex(editing.controller(), "up!"));
    expect(editing.files().writes() == 3 && editing.files().stamp_checks() == 2,
           ":up! writes a changed document past the check");
}

// 読み直し（決定 5）: 外の版の本文になり、保存済みになり、undo の 1 歩で前の本文に戻る。印は
// 読んだときの値に替わるので、続く保存は問わない。
void verify_reload()
{
    Editing editing;
    open_typed(editing);
    editing.files().hold(Bytes{"alpha\nfrom outside\n"});
    editing.files().hold_stamp(note, outside_stamp);
    editing.reads().stamp_at(note, outside_stamp);
    const std::string before = editing.controller().text().text();
    applied(editing.controller(), app::ReloadDocument{});
    expect(editing.controller().text().text() == "alpha\nfrom outside\n" &&
               save_state_of(editing) == core::SaveState::saved,
           "reloading takes the outside text and counts as saved");
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
    expect(editing.controller().text().text() == before &&
               save_state_of(editing) == core::SaveState::modified,
           "one undo brings back the text before the reload");
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::redo});
    applied(editing.controller(), app::InsertText{"z"});
    applied(editing.controller(), save_note());
    expect(editing.files().writes() == 1 && !question_of(editing).has_value(),
           "after a reload the outside stamp is the one the save agrees with");
}

// 読み直せない文書: 無題は知らせて何もしない。`:e!` は読み直しの操作を ui へ頼む（未保存の問いは
// ui が出す）。
void verify_reload_requests()
{
    Editing untitled;
    applied(untitled.controller(), app::InsertText{"x"});
    applied(untitled.controller(), app::ReloadDocument{});
    expect(untitled.controller().text().text() == "x" && untitled.bell().rings() == 1,
           "an untitled document cannot be reloaded");
    // 読みが裏へ回る大きさ（替え玉では defer_above で小さく置く）は、鐘を鳴らさず 1
    // 行だけ知らせる。
    Editing large;
    open_typed(large);
    large.reads().defer_above(4);
    const std::string kept = large.controller().text().text();
    applied(large.controller(), app::ReloadDocument{});
    expect(large.controller().text().text() == kept && large.bell().rings() == 0 &&
               large.controller().frame().command_message.has_value(),
           "a file too large to reload yet only gets a notice");
    Editing editing;
    open_typed(editing);
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(run_ex(editing.controller(), "e!"));
    expect(editing.controller().delivery().operation_request ==
               core::EditorOperation::reload_document,
           ":e! asks the window to run the reload operation");
}
} // namespace

void verify_outside_changes_scope()
{
    verify_changed_outside();
    verify_touched_outside();
    verify_missing_outside();
    verify_unknown_stamp();
    verify_ex_saves();
    verify_reload();
    verify_reload_requests();
}
} // namespace nenenib::tests
