// 起動画面を放置したときの遊びの演出の窓の側（ADR 0203 の決定 1・2・5・#2205）。窓は OS の最後の
// 入力の番号と始めない条件を合図 IdlePlayTick で送るだけで、数える・始める・止めるは controller が
// 決める。OS を読むのは 30 秒の合図と、演出の最中の動きの合図と押しを捨てるときだけで、打鍵と
// マウスの動きの道では読まない。
#include "EditorWindow.hpp"
#include "EditorWindowDetail.hpp"

#include "IdlePlay.hpp"
#include "IdlePlayPress.hpp"
#include "IdlePlayTick.hpp"

#include <windows.h>

#include <bit>
#include <cstring>

namespace nenenib::ui::win32
{
namespace
{
// GUID_CONSOLE_DISPLAY_STATE（{6FE69556-704A-47A0-8F24-C28D936FDA47}）。WinNT.h の宣言は定義を
// 別の lib に持つので、値をここに書く。
constexpr GUID display_state_setting{
    0x6FE69556, 0x704A, 0x47A0, {0x8F, 0x24, 0xC2, 0x8D, 0x93, 0x6F, 0xDA, 0x47}};
// 画面の状態の値（0 は消灯・1 は点灯・2 は暗くした）。
constexpr DWORD display_off = 0;
} // namespace

// 見えているか: 画面が点いていて、最小化されず、見えていて、前面の窓が自分（ADR 0203 の決定 2 の
// 「隠れた」）。
core::IdlePlayGate EditorWindow::idle_play_gate() const
{
    const bool visible = display_on_ && IsIconic(window_) == FALSE &&
                         IsWindowVisible(window_) != FALSE && GetForegroundWindow() == window_;
    return core::idle_play_gate(idle_watch_.surroundings(), visible, animation_setting_);
}

void EditorWindow::send_idle_play_tick()
{
    idle_input_ = idle_watch_.input_serial();
    send(application::IdlePlayTick{idle_input_, idle_play_gate()});
    if (controller_.idle_play_running())
    {
        watch_display_state();
    }
}

void EditorWindow::follow_idle_play_clock()
{
    if (idle_play_shown_.has_value() &&
        (idle_play_shown_.value() != idle_play_generation_ || !caret_motion_timing_))
    {
        idle_play_generation_ = idle_play_shown_.value();
        idle_play_start_ = clock_.milliseconds();
    }
}

// 隠れた窓では gate が hidden の合図で演出を消す（決定 2・6）。見えていれば番号を比べる（決定 5）。
void EditorWindow::watch_idle_play_input()
{
    if (!idle_play_shown_.has_value())
    {
        return;
    }
    const bool hidden = IsIconic(window_) != FALSE || IsWindowVisible(window_) == FALSE;
    if (hidden || idle_watch_.input_serial() != idle_input_)
    {
        send_idle_play_tick();
    }
}

// 押しの前に合図を送り（押しで OS の入力の番号が変わっているので止まる）、押しは捨てる。
bool EditorWindow::swallow_idle_press(UINT message, LPARAM data)
{
    if (!idle_play_press(message) || !controller_.idle_play_running())
    {
        return false;
    }
    send_idle_play_tick();
    return idle_play_swallows(message, detail::low_word_of(data), detail::high_word_of(data),
                              active_body(controller_.delivery().settings).band);
}

// 消灯の知らせは演出が最初に始まったときに 1 回だけ登録する（起動と打鍵の道に何も足さない）。
void EditorWindow::watch_display_state()
{
    if (display_notify_ != nullptr || window_ == nullptr)
    {
        return;
    }
    display_notify_ = RegisterPowerSettingNotification(window_, &display_state_setting,
                                                       DEVICE_NOTIFY_WINDOW_HANDLE);
}

void EditorWindow::forget_display_state() noexcept
{
    if (display_notify_ != nullptr)
    {
        static_cast<void>(UnregisterPowerSettingNotification(display_notify_));
        display_notify_ = nullptr;
    }
}

// 画面が消えたら演出を止める（ADR 0203 の決定 2）。ほかの電源の知らせは既定の処理へ渡す。
LRESULT EditorWindow::read_display_state(WPARAM word, LPARAM data)
{
    if (word != PBT_POWERSETTINGCHANGE || data == 0)
    {
        return DefWindowProcW(window_, WM_POWERBROADCAST, word, data);
    }
    const auto *setting = std::bit_cast<const POWERBROADCAST_SETTING *>(data);
    if (setting->PowerSetting != display_state_setting || setting->DataLength < sizeof(DWORD))
    {
        return DefWindowProcW(window_, WM_POWERBROADCAST, word, data);
    }
    DWORD state = display_off;
    std::memcpy(&state, static_cast<const void *>(setting->Data), sizeof(state));
    display_on_ = state != display_off;
    if (!display_on_ && controller_.idle_play_running())
    {
        send_idle_play_tick();
    }
    return TRUE;
}
} // namespace nenenib::ui::win32
