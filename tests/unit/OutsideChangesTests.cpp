// 外で書き換わったファイル（#2166・ADR 0202 の段 1）。保存の前の確かめ（決定 6）・読み直し（決定
// 5）・ 印の持ち回り（決定 1・2）・stamp を呼ぶ道の数（決定
// 9）。印は替え玉が試験の決めた値を返し、時計は 読まない。問いの箱と答えの後の一歩は ui の
// --save-question（nib_window_tests）が見る。
#include "DocumentByteLimit.hpp"
#include "Editing.hpp"
#include "EditorOperation.hpp"
#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InputText.hpp"
#include "OpenDocument.hpp"
#include "OutsideChange.hpp"
#include "OutsideQuestion.hpp"
#include "ReloadDocument.hpp"
#include "SaveDocument.hpp"
#include "SaveGuard.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using app::FileStamp;
using app::OutsideChange;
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

[[nodiscard]] std::optional<OutsideChange> question_of(Editing &editing)
{
    const auto question = editing.controller().delivery().outside_question;
    return question.has_value() ? std::optional{question.value().change} : std::nullopt;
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
               question_of(editing) == OutsideChange::changed &&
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
    expect(editing.files().writes() == 0 && question_of(editing) == OutsideChange::missing,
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

// Vim のモードで開いた note.txt（印 opened_stamp）に keys を打ち、外の版 outside を読み直す。
// 読み直した後の本文は読んだ本文とバイトで同じで、保存済みになる（#2166 のレビュー M1）。
[[nodiscard]] bool reloads_exactly(std::string opened, std::string_view keys, std::string outside,
                                   std::string_view expected)
{
    Editing editing;
    editing.files().hold_stamp(note, opened_stamp);
    editing.reads().stamp_at(note, opened_stamp);
    open_vim_document(editing, std::move(opened));
    vim_normal(editing.controller(), keys);
    editing.files().hold(Bytes{std::move(outside)});
    editing.reads().stamp_at(note, outside_stamp);
    applied(editing.controller(), app::ReloadDocument{});
    return editing.controller().text().text() == expected &&
           save_state_of(editing) == core::SaveState::saved;
}

// Vim のモードで opened を開いて 1 字消し、outside を読み直した後に見える行の数。
[[nodiscard]] std::size_t vim_lines_after_reload(std::string opened, std::string outside)
{
    Editing editing;
    open_vim_document(editing, std::move(opened));
    vim_normal(editing.controller(), "x");
    editing.files().hold(Bytes{std::move(outside)});
    applied(editing.controller(), app::ReloadDocument{});
    return editing.controller().frame().total_lines;
}

// Vim のモードの読み直し（M1）:全部の行を消した後（本文は空で eol の旗が立ったまま）・末尾に改行の
// 無いファイル・空のファイル・改行の形が外で変わった・BOM・lone CR。
void verify_vim_reload()
{
    expect(reloads_exactly("a\nb\n", "ggdG", "a\nb\n", "a\nb\n"),
           "reloading after ggdG gives back the file without an extra line break");
    expect(reloads_exactly("a\nb\n", "ggdG", "abc", "abc"),
           "reloading after ggdG keeps a file that does not end with a line break");
    expect(reloads_exactly("a\nb\n", "x", "", ""), "reloading an emptied file gives an empty text");
    expect(reloads_exactly("abc", "x", "abc\n", "abc\n"),
           "a line break added outside is read back without a second one");
    expect(reloads_exactly("a\nb\n", "x", "a\nb", "a\nb"),
           "a final line break removed outside stays removed");
    expect(reloads_exactly("a\nb\n", "x", "a\r\nb\r\n", "a\r\nb\r\n"),
           "a line ending changed outside is read back as it is");
    expect(reloads_exactly("a\nb\n", "x",
                           "\xEF\xBB\xBF"
                           "a\nb\n",
                           "a\nb\n"),
           "a BOM added outside reads back the text");
    expect(reloads_exactly("a\rb\n", "x", "a\rc\n", "a\rc\n"), "a lone CR is read back as it is");
    // eol の旗も読んだ本文から決め直す（Vim のモードに最後の空の行が見えない）。
    expect(vim_lines_after_reload("abc", "abc\n") == 1U,
           "a final line break added outside does not show an empty last line");
    expect(vim_lines_after_reload("abc\n", "abc") == 1U,
           "a final line break removed outside leaves one line");
}

constexpr char other[] = "C:\\work\\other.txt";

// other.txt（タブ 0）と note.txt（タブ 1・"typed " を打った・アクティブ）を開き、note.txt を外で
// 書き換えて保存し、問いを立てる。
[[nodiscard]] std::optional<OutsideQuestion> asked_in_second_tab(Editing &editing)
{
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    editing.files().hold_at(other, Bytes{"other\n"});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(other).value()});
    open_typed(editing);
    editing.files().hold(Bytes{"alpha\nfrom outside\n"});
    editing.files().hold_stamp(note, outside_stamp);
    applied(editing.controller(), save_note());
    return editing.controller().delivery().outside_question;
}

// 問いは立てた文書と止めた保存を運ぶ。答えが別のタブに届いたら書かない・読み直さない・1 行知らせる
// （#2166 のレビュー m1）。
void verify_question_names_its_tab()
{
    Editing editing;
    const auto question = asked_in_second_tab(editing);
    expect(question.has_value() && editing.controller().tab_ids().size() == 2U &&
               question.value().document ==
                   editing.controller().tab_ids().at(editing.controller().active_tab()) &&
               question.value().save.path.text() == note,
           "the question names the tab and the save it stopped");
    if (!question.has_value())
    {
        return;
    }
    applied(editing.controller(), app::SwitchTab{0});
    auto again = question.value().save;
    again.guard = app::SaveGuard::overwrite;
    again.answering = question.value().document;
    applied(editing.controller(), again);
    applied(editing.controller(), app::ReloadDocument{question.value().document});
    expect(editing.files().writes() == 0 && editing.controller().text().text() == "other\n" &&
               editing.controller().frame().command_message.has_value(),
           "an answer that reaches another tab writes nothing and reloads nothing");
    applied(editing.controller(), app::SwitchTab{1});
    applied(editing.controller(), again);
    expect(editing.files().writes() == 1 && save_state_of(editing) == core::SaveState::saved,
           "the same answer on the tab that asked writes it");
}

// 再生の中で問いが立ったら、Ex の失敗と同じく残りの鍵を打ち切る（`:w<CR>gt` の gt は走らない）。
// 問いの後ろの保存も走らないので、問いが出たまま書かれる事は無い（m1）。
void verify_question_cuts_replay()
{
    Editing editing;
    static_cast<void>(asked_in_second_tab(editing));
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    vim_normal(editing.controller(), ":w<CR>gt");
    expect(editing.controller().active_tab() == 1U && question_of(editing).has_value() &&
               editing.files().writes() == 0,
           "a question raised while replaying keys stops the keys after it");
    vim_normal(editing.controller(), ":w<CR>:w!<CR>");
    expect(editing.files().writes() == 0 && question_of(editing).has_value(),
           "a save after the question in the same keys does not run");
}

// 保存の改行の形を本文と違う形にして保存した文書は、時刻だけの変化では聞かない（m2・D134 の (5)）。
void verify_converted_save_is_quiet()
{
    Editing editing;
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    editing.files().hold(Bytes{"alpha\r\n"});
    editing.files().hold_stamp(note, opened_stamp);
    editing.reads().stamp_at(note, opened_stamp);
    applied(editing.controller(), app::OpenDocument{sample_path()});
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(run_ex(editing.controller(), "set ff=unix"));
    editing.files().stamp_writes(saved_stamp);
    static_cast<void>(run_ex(editing.controller(), "w"));
    editing.files().hold(Bytes{"alpha\n"});
    editing.files().hold_stamp(note, outside_stamp);
    static_cast<void>(run_ex(editing.controller(), "w"));
    expect(editing.files().writes() == 2 && !question_of(editing).has_value(),
           "a file saved in another line ending form is quiet when only its stamp changed");
}

// 比べの縁（m4）: 未保存の変更が無い文書・比べの上限を超える大きさ・消えた後のキャンセルの後。
void verify_compare_edges()
{
    Editing clean;
    applied(clean.controller(), app::VisibleLines{vim_visible_lines});
    clean.files().hold(Bytes{"alpha\n"});
    clean.files().hold_stamp(note, opened_stamp);
    clean.reads().stamp_at(note, opened_stamp);
    applied(clean.controller(), app::OpenDocument{sample_path()});
    clean.files().hold_stamp(note, outside_stamp);
    clean.files().stamp_writes(saved_stamp);
    applied(clean.controller(), save_note());
    expect(clean.files().writes() == 1 && !question_of(clean).has_value(),
           "an unchanged document over the same text on disk saves quietly");
    clean.files().hold(Bytes{"beta\n"});
    clean.files().hold_stamp(note, outside_stamp);
    applied(clean.controller(), save_note());
    expect(clean.files().writes() == 1 && question_of(clean) == OutsideChange::changed,
           "an unchanged document over other text on disk asks");
    Editing large;
    open_typed(large);
    const std::size_t reads = large.reads().requests().size();
    large.files().hold_stamp(note, FileStamp{core::outside_compare_bytes + 1U, 200});
    applied(large.controller(), save_note());
    expect(large.files().writes() == 0 && large.reads().requests().size() == reads &&
               question_of(large) == OutsideChange::changed,
           "a file above the compare limit is not read and asks");
    Editing gone;
    open_typed(gone);
    gone.files().hold_stamp(note, std::unexpected(app::FileFailure::not_found));
    applied(gone.controller(), save_note());
    applied(gone.controller(), save_note());
    expect(gone.files().writes() == 0 && gone.files().stamp_checks() == 2 &&
               question_of(gone) == OutsideChange::missing,
           "after a cancelled question a deleted file asks again");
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

// 外で替わったファイルに、比べられない版（読みが裏へ回る・読めない）か同じ字の別の文字コードの版が
// あれば、保存は書かずに聞く。
[[nodiscard]] bool asks_over(Bytes outside, std::size_t defer_above)
{
    Editing editing;
    open_typed(editing);
    editing.files().hold(std::move(outside));
    editing.files().hold_stamp(note, outside_stamp);
    if (defer_above > 0)
    {
        editing.reads().defer_above(defer_above);
    }
    applied(editing.controller(), save_note());
    return editing.files().writes() == 0 && question_of(editing) == OutsideChange::changed;
}

// 確かめの縁: 文書を名前の違うファイルへ書く保存は確かめない。比べられない外の版は聞く。読み直しで
// ファイルを読めなければ本文を変えずに失敗を残す。
void verify_outside_edges()
{
    Editing elsewhere;
    open_typed(elsewhere);
    applied(elsewhere.controller(),
            app::SaveDocument{core::FilePath::parse(other).value(), core::TextEncoding::utf8,
                              app::FileWriteMode::replace, app::SaveIdentity::update_document,
                              app::SaveGuard::check});
    expect(elsewhere.files().writes() == 1 && elsewhere.files().stamp_checks() == 0,
           "a save of the document into another file does not read the stamp");
    expect(asks_over(Bytes{"alpha\n"}, 4), "a file whose read would go to the background asks");
    expect(asks_over(std::unexpected(app::FileFailure::access_denied), 0),
           "a file that cannot be read for the compare asks");
    expect(asks_over(Bytes{std::string("\xFF\xFE"
                                       "a\0l\0p\0h\0a\0\n\0",
                                       14)},
                     0),
           "the same text in another encoding asks");
    Editing gone;
    open_typed(gone);
    gone.files().hold(std::unexpected(app::FileFailure::not_found));
    const std::string kept = gone.controller().text().text();
    applied(gone.controller(), app::ReloadDocument{});
    expect(gone.controller().text().text() == kept &&
               gone.controller().frame().document.last_failure ==
                   std::optional{app::FileFailure::not_found},
           "a reload of a file that cannot be read keeps the text and records the failure");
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
    verify_vim_reload();
    verify_question_names_its_tab();
    verify_question_cuts_replay();
    verify_converted_save_is_quiet();
    verify_compare_edges();
    verify_outside_edges();
    verify_outside_checks();
    verify_reload_finish();
}
} // namespace nenenib::tests
