#pragma once

#include "LayoutRect.hpp"

#include <windows.h>

#include <cstdint>

namespace nenenib::ui::win32
{
// 演出の最中に演出を止める押し（ADR 0203 の決定 5）。左・中・右の押し（ダブルクリックの 2 回目を
// 含む）。離し・マウスの動き・ホイールは押しではない（押しの無い離しは今の道で何もしない）。
[[nodiscard]] constexpr bool idle_play_press(UINT message) noexcept
{
    return message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK || message == WM_MBUTTONDOWN ||
           message == WM_MBUTTONDBLCLK || message == WM_RBUTTONDOWN || message == WM_RBUTTONDBLCLK;
}

// 演出の最中の押しを捨てるか（ADR 0203 の決定 5 と 2026-12-07 の追補・点 → 捨てるかを決めるのは
// この 1 か所）。演出で薄くしている所（本文の帯 band）の押しだけを捨てる（演出を止めるだけで、
// 押した所の行を実行しない）。薄くなっていない所（タブの帯・エクスプローラーの面・窓の枠）の押しは
// 演出を止めて、そのまま普通に効く。窓を作らずに試せるようここに置く（nib_window_tests の
// `--idle-play`）。
[[nodiscard]] constexpr bool idle_play_swallows(UINT message, std::int32_t x, std::int32_t y,
                                                const core::LayoutRect &band) noexcept
{
    return idle_play_press(message) && core::contains(band, x, y);
}
} // namespace nenenib::ui::win32
