#pragma once

#include <windows.h>

namespace nenenib::ui::win32
{
// 起動画面の遊びの演出の最中に捨てる押し（ADR 0203 の決定 5）。左・中・右の押し（ダブルクリックの
// 2 回目を含む）は演出を止めるだけで、押した所の行を実行しない。離し・マウスの動き・ホイールは
// 捨てない（押しの無い離しは今の道で何もしない）。窓を作らずに試せるようここに置く
// （nib_window_tests の `--idle-play`）。
[[nodiscard]] constexpr bool idle_play_swallows(UINT message) noexcept
{
    return message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK || message == WM_MBUTTONDOWN ||
           message == WM_MBUTTONDBLCLK || message == WM_RBUTTONDOWN || message == WM_RBUTTONDBLCLK;
}
} // namespace nenenib::ui::win32
