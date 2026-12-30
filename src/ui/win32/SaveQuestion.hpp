#pragma once

#include "SaveAnswer.hpp"
#include "SaveQuestionText.hpp"
#include "SaveSubject.hpp"

#include <windows.h>

#include <array>
#include <span>
#include <utility>

namespace nenenib::ui::win32
{
// 「保存しますか」の 2 つの形（ADR 0133 の決定 2・3）。箱は TaskDialogIndirect の custom button
// で出し、ボタンの文言も core の save_question_text から引く（ADR 0133 の追補 #1282）。
enum class SaveQuestion
{
    // 保存する／保存しない／キャンセル（Esc と × はキャンセル）。
    unsaved,
    // 保存する／保存しない（取消は無い。Esc と × は効かない・MB_YESNO と同じ）。
    rendering_lost,
    // 保存の前の確かめの問い（ADR 0202 の決定 6）。開いた後に外で書き換わった:
    // 別の名前で保存…（既定） ／上書きして保存／外の版を読み直す／キャンセル。
    changed_outside,
    // 窓やタブを閉じる確認の中から保存に入ったとき: 読み直すを除いた 3 つ（読み直すと確認が通って
    // 自分の変更が undo ごと消えるため）。
    changed_outside_closing,
    // 外で消えた: 元の場所に作り直す（既定）／別の名前で保存…／キャンセル。
    missing_outside,
    // まだ 1
    // 度も書いていない名前で、外に先に同じ名前のファイルが出来ていた（D198・#2538）。文だけが
    // 違い、ボタンは changed_outside（閉じる確認の中は changed_outside_closing）と同じ。
    created_outside,
    created_outside_closing,
    // 誤りが残った `.nibrc` のタブを閉じる（D175 の (5)・#2472）: 戻って直す（既定・Esc と × も
    // これ）／変更を捨てて閉じる。保存は出来ないので「保存する」は出さない。
    nibrc_errors,
    // 描画を失って閉じるとき、誤りが残った `.nibrc` を自動退避にも残せなかった: 別の名前で保存…
    // （既定）／変更を捨てて閉じる。取消は無い（窓は描けない）。
    nibrc_errors_lost,
};

// 箱のボタン 1 つ（id と文の名前）。行の型を足さず std::pair の別名で書く（CPP-011）。
using SaveButton = std::pair<int, core::SaveQuestionText>;

inline constexpr std::array<SaveButton, 3> unsaved_buttons{{
    {IDYES, core::SaveQuestionText::save_button},
    {IDNO, core::SaveQuestionText::discard_button},
    {IDCANCEL, core::SaveQuestionText::cancel_button},
}};

inline constexpr std::array<SaveButton, 2> rendering_lost_buttons{{
    {IDYES, core::SaveQuestionText::save_button},
    {IDNO, core::SaveQuestionText::discard_button},
}};

inline constexpr std::array<SaveButton, 4> changed_outside_buttons{{
    {save_elsewhere_button_id, core::SaveQuestionText::save_elsewhere_button},
    {IDYES, core::SaveQuestionText::overwrite_button},
    {reload_button_id, core::SaveQuestionText::reload_button},
    {IDCANCEL, core::SaveQuestionText::cancel_button},
}};

inline constexpr std::array<SaveButton, 3> changed_outside_closing_buttons{{
    {save_elsewhere_button_id, core::SaveQuestionText::save_elsewhere_button},
    {IDYES, core::SaveQuestionText::overwrite_button},
    {IDCANCEL, core::SaveQuestionText::cancel_button},
}};

inline constexpr std::array<SaveButton, 3> missing_outside_buttons{{
    {IDYES, core::SaveQuestionText::recreate_button},
    {save_elsewhere_button_id, core::SaveQuestionText::save_elsewhere_button},
    {IDCANCEL, core::SaveQuestionText::cancel_button},
}};

inline constexpr std::array<SaveButton, 2> nibrc_errors_buttons{{
    {IDCANCEL, core::SaveQuestionText::nibrc_fix_button},
    {IDNO, core::SaveQuestionText::nibrc_discard_button},
}};

inline constexpr std::array<SaveButton, 2> nibrc_errors_lost_buttons{{
    {save_elsewhere_button_id, core::SaveQuestionText::save_elsewhere_button},
    {IDNO, core::SaveQuestionText::nibrc_discard_button},
}};

// 並びの順に左から出し、先頭が既定のボタン（MB_DEFBUTTON1 と同じ）。
[[nodiscard]] constexpr std::span<const SaveButton> save_buttons(SaveQuestion question) noexcept
{
    switch (question)
    {
    case SaveQuestion::unsaved:
        return unsaved_buttons;
    case SaveQuestion::rendering_lost:
        return rendering_lost_buttons;
    case SaveQuestion::changed_outside:
    case SaveQuestion::created_outside:
        return changed_outside_buttons;
    case SaveQuestion::changed_outside_closing:
    case SaveQuestion::created_outside_closing:
        return changed_outside_closing_buttons;
    case SaveQuestion::missing_outside:
        return missing_outside_buttons;
    case SaveQuestion::nibrc_errors:
        return nibrc_errors_buttons;
    case SaveQuestion::nibrc_errors_lost:
        return nibrc_errors_lost_buttons;
    }
    std::unreachable();
}

[[nodiscard]] constexpr core::SaveQuestionText save_message(SaveQuestion question) noexcept
{
    switch (question)
    {
    case SaveQuestion::unsaved:
        return core::SaveQuestionText::unsaved_question;
    case SaveQuestion::rendering_lost:
        return core::SaveQuestionText::rendering_lost_question;
    case SaveQuestion::changed_outside:
    case SaveQuestion::changed_outside_closing:
        return core::SaveQuestionText::outside_changed_question;
    case SaveQuestion::missing_outside:
        return core::SaveQuestionText::outside_missing_question;
    case SaveQuestion::created_outside:
    case SaveQuestion::created_outside_closing:
        return core::SaveQuestionText::outside_created_question;
    case SaveQuestion::nibrc_errors:
        return core::SaveQuestionText::nibrc_errors_question;
    case SaveQuestion::nibrc_errors_lost:
        return core::SaveQuestionText::nibrc_lost_question;
    }
    std::unreachable();
}

// 箱を出して答えを返す。入れ子のメッセージループを回す（MessageBoxW と同じ）。
// 文は subject.language の文（#1019・ui は controller の display_language から引く）。subject.name
// は 文の置き場 {0} に入るファイル名（外の変更の問い・ADR 0202 の決定
// 6）で、置き場の無い文には使わない。
[[nodiscard]] SaveAnswer ask_save(HWND owner, const wchar_t *title, SaveQuestion question,
                                  SaveSubject subject);
} // namespace nenenib::ui::win32
