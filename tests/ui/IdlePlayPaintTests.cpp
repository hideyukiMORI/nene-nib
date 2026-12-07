// 起動画面を放置したときの遊びの演出の窓の部品（ADR 0203 の段 1・#2205）。押しを捨てる集合・
// タイマーの写し・間隔を確かめる（窓・device・時計は使わない）。絵の画素は段 1 の後半の commit。
#include "IdlePlayPress.hpp"
#include "WindowChecks.hpp"
#include "WindowTimer.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>

namespace nenenib::tests::ui
{
namespace
{
namespace win32 = nenenib::ui::win32;

void verify_window_parts()
{
    expect(
        win32::idle_play_swallows(WM_LBUTTONDOWN) && win32::idle_play_swallows(WM_LBUTTONDBLCLK) &&
            win32::idle_play_swallows(WM_MBUTTONDOWN) && win32::idle_play_swallows(WM_RBUTTONDOWN),
        "the left, middle and right presses are swallowed during the play");
    expect(!win32::idle_play_swallows(WM_LBUTTONUP) && !win32::idle_play_swallows(WM_MOUSEMOVE) &&
               !win32::idle_play_swallows(WM_MOUSEWHEEL) && !win32::idle_play_swallows(WM_KEYDOWN),
           "releases, moves, the wheel and keys are not swallowed");
    expect(win32::window_timer_of(9) == std::optional{win32::WindowTimer::idle_play} &&
               win32::idle_play_interval_milliseconds == 30'000,
           "the idle timer is window timer 9 at 30 seconds");
}
} // namespace

void verify_idle_play_paint()
{
    verify_window_parts();
}
} // namespace nenenib::tests::ui
