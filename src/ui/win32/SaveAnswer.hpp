#pragma once

#include <windows.h>

namespace nenenib::ui::win32
{
// 「保存しますか」の答え（ADR 0133 の追補 #1282）。保存する → 保存の道、保存しない → 閉じる、
// キャンセル。箱を出せなかったときもキャンセルに倒し、行き先は save_step が形ごとに決める。
// 外の変更の問い（ADR 0202 の決定 6）では save が「上書きして保存」「元の場所に作り直す」で、
// save_elsewhere（別の名前で保存）と reload（外の版を読み直す）を足す。行き先は outside_step。
enum class SaveAnswer
{
    save,
    discard,
    cancel,
    save_elsewhere,
    reload,
};

// 外の変更の問いのボタンの id（ADR 0202 の決定 6）。MessageBox の
// id（IDOK〜IDCONTINUE）と重ならない 値で、TaskDialog の custom button の id として返る。
inline constexpr int save_elsewhere_button_id = 100;
inline constexpr int reload_button_id = 101;

// 押されたボタンの id → 答え。ボタンの id は MessageBox と同じ IDYES / IDNO / IDCANCEL。道具
// （eng/window_driver.py の dismiss_dialog）は TaskDialog に TDM_CLICK_BUTTON で同じ id を送る
// （TaskDialog は posted の WM_COMMAND を受けない）。答えの後の一歩は SaveStep.hpp の save_step。
[[nodiscard]] constexpr SaveAnswer save_answer_of(int button) noexcept
{
    if (button == IDYES)
    {
        return SaveAnswer::save;
    }
    if (button == IDNO)
    {
        return SaveAnswer::discard;
    }
    if (button == save_elsewhere_button_id)
    {
        return SaveAnswer::save_elsewhere;
    }
    if (button == reload_button_id)
    {
        return SaveAnswer::reload;
    }
    return SaveAnswer::cancel;
}
} // namespace nenenib::ui::win32
