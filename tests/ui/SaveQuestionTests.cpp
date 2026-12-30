#include "AutosaveId.hpp"
#include "DisplayLanguage.hpp"
#include "FilePath.hpp"
#include "OutsideChange.hpp"
#include "OutsideQuestion.hpp"
#include "OutsideStep.hpp"
#include "SaveAnswer.hpp"
#include "SaveDocument.hpp"
#include "SaveGuard.hpp"
#include "SaveQuestion.hpp"
#include "SaveQuestionText.hpp"
#include "SaveStep.hpp"
#include "TextEncoding.hpp"
#include "WindowChecks.hpp"

#include <windows.h>

#include <algorithm>
#include <initializer_list>
#include <ranges>
#include <utility>

namespace nenenib::tests::ui
{
namespace
{
using nenenib::core::SaveQuestionText;
using nenenib::ui::win32::save_answer_of;
using nenenib::ui::win32::save_buttons;
using nenenib::ui::win32::save_message;
using nenenib::ui::win32::save_step;
using nenenib::ui::win32::SaveAnswer;
using nenenib::ui::win32::SaveButton;
using nenenib::ui::win32::SaveQuestion;
using nenenib::ui::win32::SaveStep;

// ボタンの id → 答え（#1282）。保存する → 保存の道・保存しない → 閉じる・キャンセル → 何もしない。
// 箱を出せなかった 0 と知らない id は閉じない側（キャンセル）に倒す。
void verify_answers()
{
    expect(save_answer_of(IDYES) == SaveAnswer::save, "the save button answers save");
    expect(save_answer_of(IDNO) == SaveAnswer::discard, "the discard button answers discard");
    expect(save_answer_of(IDCANCEL) == SaveAnswer::cancel, "the cancel button answers cancel");
    expect(save_answer_of(0) == SaveAnswer::cancel, "a dialog that failed answers cancel");
    expect(save_answer_of(IDOK) == SaveAnswer::cancel, "an unknown button answers cancel");
}

[[nodiscard]] bool buttons_are(SaveQuestion question, std::initializer_list<SaveButton> expected)
{
    return std::ranges::equal(save_buttons(question), expected);
}

// 2 つの形のボタンの並び・既定（先頭）・文の名前と、各ボタンの答え（ADR 0133 の決定 2・3）。
void verify_buttons()
{
    expect(buttons_are(SaveQuestion::unsaved, {{IDYES, SaveQuestionText::save_button},
                                               {IDNO, SaveQuestionText::discard_button},
                                               {IDCANCEL, SaveQuestionText::cancel_button}}),
           "closing asks save, discard and cancel with save as the default");
    expect(buttons_are(SaveQuestion::rendering_lost, {{IDYES, SaveQuestionText::save_button},
                                                      {IDNO, SaveQuestionText::discard_button}}),
           "losing the rendering asks save and discard without cancel");
    expect(save_message(SaveQuestion::unsaved) == SaveQuestionText::unsaved_question &&
               save_message(SaveQuestion::rendering_lost) ==
                   SaveQuestionText::rendering_lost_question,
           "each form shows its own question");
    const auto answers_match = [](const SaveButton &button)
    {
        switch (button.second)
        {
        case SaveQuestionText::save_button:
            return save_answer_of(button.first) == SaveAnswer::save;
        case SaveQuestionText::discard_button:
        case SaveQuestionText::nibrc_discard_button:
            return save_answer_of(button.first) == SaveAnswer::discard;
        case SaveQuestionText::cancel_button:
        case SaveQuestionText::nibrc_fix_button:
            return save_answer_of(button.first) == SaveAnswer::cancel;
        case SaveQuestionText::overwrite_button:
        case SaveQuestionText::recreate_button:
            return save_answer_of(button.first) == SaveAnswer::save;
        case SaveQuestionText::save_elsewhere_button:
            return save_answer_of(button.first) == SaveAnswer::save_elsewhere;
        case SaveQuestionText::reload_button:
            return save_answer_of(button.first) == SaveAnswer::reload;
        case SaveQuestionText::unsaved_question:
        case SaveQuestionText::rendering_lost_question:
        case SaveQuestionText::outside_changed_question:
        case SaveQuestionText::outside_missing_question:
        case SaveQuestionText::outside_created_question:
        case SaveQuestionText::nibrc_errors_question:
        case SaveQuestionText::nibrc_lost_question:
            return false;
        }
        std::unreachable();
    };
    expect(std::ranges::all_of(save_buttons(SaveQuestion::unsaved), answers_match) &&
               std::ranges::all_of(save_buttons(SaveQuestion::rendering_lost), answers_match) &&
               std::ranges::all_of(save_buttons(SaveQuestion::changed_outside), answers_match) &&
               std::ranges::all_of(save_buttons(SaveQuestion::changed_outside_closing),
                                   answers_match) &&
               std::ranges::all_of(save_buttons(SaveQuestion::missing_outside), answers_match) &&
               std::ranges::all_of(save_buttons(SaveQuestion::created_outside), answers_match) &&
               std::ranges::all_of(save_buttons(SaveQuestion::created_outside_closing),
                                   answers_match) &&
               std::ranges::all_of(save_buttons(SaveQuestion::nibrc_errors), answers_match) &&
               std::ranges::all_of(save_buttons(SaveQuestion::nibrc_errors_lost), answers_match),
           "every button's id answers what its label says");
}

// 外の変更の問いの 3 つの形（ADR 0202 の決定 6）。既定（先頭）は「別の名前で保存」と「元の場所に
// 作り直す」で、閉じる確認の中の形には「外の版を読み直す」が無い。
void verify_outside_buttons()
{
    using nenenib::ui::win32::reload_button_id;
    using nenenib::ui::win32::save_elsewhere_button_id;
    expect(buttons_are(SaveQuestion::changed_outside,
                       {{save_elsewhere_button_id, SaveQuestionText::save_elsewhere_button},
                        {IDYES, SaveQuestionText::overwrite_button},
                        {reload_button_id, SaveQuestionText::reload_button},
                        {IDCANCEL, SaveQuestionText::cancel_button}}),
           "a file changed outside asks save elsewhere (default), overwrite, reload and cancel");
    expect(buttons_are(SaveQuestion::changed_outside_closing,
                       {{save_elsewhere_button_id, SaveQuestionText::save_elsewhere_button},
                        {IDYES, SaveQuestionText::overwrite_button},
                        {IDCANCEL, SaveQuestionText::cancel_button}}),
           "the same question inside a closing confirmation has no reload button");
    expect(buttons_are(SaveQuestion::missing_outside,
                       {{IDYES, SaveQuestionText::recreate_button},
                        {save_elsewhere_button_id, SaveQuestionText::save_elsewhere_button},
                        {IDCANCEL, SaveQuestionText::cancel_button}}),
           "a file gone outside asks recreate (default), save elsewhere and cancel");
    expect(save_message(SaveQuestion::changed_outside) ==
                   SaveQuestionText::outside_changed_question &&
               save_message(SaveQuestion::changed_outside_closing) ==
                   SaveQuestionText::outside_changed_question &&
               save_message(SaveQuestion::missing_outside) ==
                   SaveQuestionText::outside_missing_question,
           "the outside questions name what happened to the file");
    expect(save_answer_of(save_elsewhere_button_id) == SaveAnswer::save_elsewhere &&
               save_answer_of(reload_button_id) == SaveAnswer::reload,
           "the outside buttons answer save elsewhere and reload");
}

// 外の変更の問いの答えの後の一歩（決定 6）。閉じる確認の中の形では読み直しは一歩にならない。
void verify_outside_steps()
{
    using nenenib::ui::win32::outside_step;
    using nenenib::ui::win32::OutsideStep;
    expect(
        outside_step(SaveQuestion::changed_outside, SaveAnswer::save) == OutsideStep::overwrite &&
            outside_step(SaveQuestion::missing_outside, SaveAnswer::save) == OutsideStep::overwrite,
        "overwrite and recreate both write past the check");
    expect(outside_step(SaveQuestion::changed_outside, SaveAnswer::save_elsewhere) ==
               OutsideStep::save_elsewhere,
           "save elsewhere opens the save-as dialog");
    expect(outside_step(SaveQuestion::changed_outside, SaveAnswer::reload) == OutsideStep::reload &&
               outside_step(SaveQuestion::changed_outside_closing, SaveAnswer::reload) ==
                   OutsideStep::stay,
           "reload is a step only where the question offers it");
    expect(outside_step(SaveQuestion::changed_outside, SaveAnswer::cancel) == OutsideStep::stay &&
               outside_step(SaveQuestion::missing_outside, SaveAnswer::discard) ==
                   OutsideStep::stay,
           "cancel (and a dialog that failed) writes nothing");
    expect(save_step(SaveQuestion::unsaved, SaveAnswer::save_elsewhere) == SaveStep::stay &&
               save_step(SaveQuestion::rendering_lost, SaveAnswer::reload) ==
                   SaveStep::close_keeping,
           "the closing questions treat the outside answers as cancel");
}

// まだ書いていない名前で外に先に出来ていた問い（D198・#2538）。文だけが違い、ボタンと一歩は外で
// 書き換わった問いと同じ。
void verify_created_outside_question()
{
    using nenenib::application::OutsideChange;
    using nenenib::ui::win32::outside_question_shown;
    using nenenib::ui::win32::outside_step;
    using nenenib::ui::win32::OutsideStep;
    expect(outside_question_shown(OutsideChange::created, false) == SaveQuestion::created_outside &&
               outside_question_shown(OutsideChange::created, true) ==
                   SaveQuestion::created_outside_closing,
           "a file created outside first asks its own question");
    expect(std::ranges::equal(save_buttons(SaveQuestion::created_outside),
                              save_buttons(SaveQuestion::changed_outside)) &&
               std::ranges::equal(save_buttons(SaveQuestion::created_outside_closing),
                                  save_buttons(SaveQuestion::changed_outside_closing)),
           "the buttons stay those of the changed file");
    expect(save_message(SaveQuestion::created_outside) ==
                   SaveQuestionText::outside_created_question &&
               save_message(SaveQuestion::created_outside_closing) ==
                   SaveQuestionText::outside_created_question,
           "both forms say that the file was created outside");
    expect(outside_step(SaveQuestion::created_outside, SaveAnswer::reload) == OutsideStep::reload &&
               outside_step(SaveQuestion::created_outside_closing, SaveAnswer::reload) ==
                   OutsideStep::stay &&
               outside_step(SaveQuestion::created_outside, SaveAnswer::save) ==
                   OutsideStep::overwrite,
           "the answers lead to the same steps");
}

// どの形で聞くか（#2166 のレビュー m4）。閉じる確認の中から入った保存の問いに読み直すは出ない
// （読み直した本文が保存済みになって確認が通り、自分の変更が消える事故を避ける・決定 6）。上書きの
// 答えは止めた保存を確かめを飛ばす印と立てた文書を添えて送り直す（m1）。
void verify_outside_wiring()
{
    namespace app = nenenib::application;
    using nenenib::ui::win32::outside_overwrite;
    using nenenib::ui::win32::outside_question_shown;
    expect(outside_question_shown(app::OutsideChange::changed, false) ==
                   SaveQuestion::changed_outside &&
               outside_question_shown(app::OutsideChange::changed, true) ==
                   SaveQuestion::changed_outside_closing &&
               outside_question_shown(app::OutsideChange::missing, false) ==
                   SaveQuestion::missing_outside &&
               outside_question_shown(app::OutsideChange::missing, true) ==
                   SaveQuestion::missing_outside,
           "a question raised while closing never offers reload");
    const app::SaveDocument stopped{nenenib::core::FilePath::parse("C:\\work\\note.txt").value(),
                                    nenenib::core::TextEncoding::utf8};
    const app::OutsideQuestion question{app::OutsideChange::changed, app::AutosaveId{7}, stopped};
    const auto again = outside_overwrite(question);
    expect(again.path.text() == stopped.path.text() && again.encoding == stopped.encoding &&
               again.guard == app::SaveGuard::overwrite && again.answering.has_value() &&
               again.answering.value() == app::AutosaveId{7},
           "overwrite sends the stopped save again past the check, naming the tab that asked");
}

// 誤りが残った `.nibrc` のタブを閉じる問い（D175 の (5)・#2472）。戻って直す（既定・Esc も箱を
// 出せなかったときも）は閉じず、変更を捨てて閉じるは捨てた扱い。「保存する」は無い。
void verify_nibrc_question()
{
    expect(
        buttons_are(SaveQuestion::nibrc_errors, {{IDCANCEL, SaveQuestionText::nibrc_fix_button},
                                                 {IDNO, SaveQuestionText::nibrc_discard_button}}) &&
            save_message(SaveQuestion::nibrc_errors) == SaveQuestionText::nibrc_errors_question,
        "closing a .nibrc with errors asks only to go back (default) or to discard");
    expect(save_step(SaveQuestion::nibrc_errors, SaveAnswer::cancel) == SaveStep::stay &&
               save_step(SaveQuestion::nibrc_errors, SaveAnswer::discard) ==
                   SaveStep::close_discarding,
           "going back keeps the tab and discarding closes it");
    expect(buttons_are(SaveQuestion::nibrc_errors_lost,
                       {{nenenib::ui::win32::save_elsewhere_button_id,
                         SaveQuestionText::save_elsewhere_button},
                        {IDNO, SaveQuestionText::nibrc_discard_button}}) &&
               save_message(SaveQuestion::nibrc_errors_lost) ==
                   SaveQuestionText::nibrc_lost_question,
           "with no draft either, losing the rendering offers another name (default) or discard");
    expect(save_step(SaveQuestion::nibrc_errors_lost, SaveAnswer::save_elsewhere) ==
                   SaveStep::save_elsewhere &&
               save_step(SaveQuestion::nibrc_errors_lost, SaveAnswer::discard) ==
                   SaveStep::close_discarding &&
               save_step(SaveQuestion::nibrc_errors_lost, SaveAnswer::cancel) ==
                   SaveStep::close_keeping,
           "that question saves elsewhere, discards, or closes without discarding if not shown");
}

// 答えの後の一歩（ADR 0133 の追補 #1282）。キャンセル（箱を出せなかったも含む）は閉じる確認では
// 閉じず、描画を失った後では閉じるが捨てたことにしない（自動退避を残す・ADR 0137 の決定 5）。
void verify_steps()
{
    for (const auto question : {SaveQuestion::unsaved, SaveQuestion::rendering_lost})
    {
        expect(save_step(question, SaveAnswer::save) == SaveStep::save,
               "saving goes down the save path in both forms");
        expect(save_step(question, SaveAnswer::discard) == SaveStep::close_discarding,
               "discarding closes and counts as discarded in both forms");
    }
    expect(save_step(SaveQuestion::unsaved, SaveAnswer::cancel) == SaveStep::stay,
           "cancelling the closing question keeps the window");
    expect(save_step(SaveQuestion::rendering_lost, SaveAnswer::cancel) == SaveStep::close_keeping,
           "a lost-rendering question that could not be shown closes without discarding");
}

// 文は core の 1 か所で、ボタンは OS の既定の文言（はい／いいえ）に依らない。
void verify_texts()
{
    using nenenib::core::save_question_text;
    expect(
        save_question_text(SaveQuestionText::unsaved_question, core::DisplayLanguage::japanese) ==
            "変更が保存されていません。保存しますか。",
        "the closing question keeps its wording");
    expect(save_question_text(SaveQuestionText::rendering_lost_question,
                              core::DisplayLanguage::japanese)
               .starts_with("描画できなくなったので閉じます"),
           "the lost-rendering question starts as ADR 0133 decision 3 says");
    expect(save_question_text(SaveQuestionText::save_button, core::DisplayLanguage::japanese) ==
                   "保存する(&Y)" &&
               save_question_text(SaveQuestionText::discard_button,
                                  core::DisplayLanguage::japanese) == "保存しない(&N)" &&
               save_question_text(SaveQuestionText::cancel_button,
                                  core::DisplayLanguage::japanese) == "キャンセル",
           "the buttons carry our own labels with the Y and N access keys");
}
} // namespace

void verify_save_question()
{
    verify_answers();
    verify_buttons();
    verify_steps();
    verify_texts();
    verify_outside_buttons();
    verify_outside_steps();
    verify_outside_wiring();
    verify_created_outside_question();
    verify_nibrc_question();
}
} // namespace nenenib::tests::ui
