// 全画面表示（#2234・ADR 0199 の 2026-12-10 の追補）。F11 の写しと、FullscreenWindow の出入り・
// 合わせ直し・窓のメニュー・閉じるときの置き方・窓の手続きが読む判定（縁・client の寄せ・帯の押し・
// □）を、表に出さない試験の窓で確かめる。判定は EditorWindow が 1 行で呼ぶ FullscreenWindow の
// メンバーを通して縛る（限界: EditorWindow の呼び出しの 1
// 行そのものは試験の外・本窓は作らない）。窓は見せない （WS_VISIBLE を付けず ShowWindow
// を呼ばない）ので前に出ず、鍵も送らない。入る・戻る・合わせ直しは
// SetWindowPos（SWP_NOACTIVATE・SWP_NOZORDER）だけで、見えない窓でも矩形と style は OS が持つ。
#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "FullscreenWindow.hpp"
#include "OperationBindings.hpp"
#include "OperationShortcut.hpp"
#include "WindowChecks.hpp"
#include "WindowHit.hpp"
#include "WindowPlacementCalls.hpp"

#include <windows.h>

#include <optional>

namespace nenenib::tests::ui
{
namespace
{
namespace win32 = nenenib::ui::win32;

constexpr LONG_PTR frame_style = WS_CAPTION | WS_THICKFRAME;

[[nodiscard]] bool same_rect(const RECT &left, const RECT &right) noexcept
{
    return left.left == right.left && left.top == right.top && left.right == right.right &&
           left.bottom == right.bottom;
}

[[nodiscard]] RECT window_rect(HWND window) noexcept
{
    RECT placed{};
    static_cast<void>(GetWindowRect(window, &placed));
    return placed;
}

[[nodiscard]] std::optional<RECT> monitor_rect(HWND window) noexcept
{
    MONITORINFO information{};
    information.cbSize = static_cast<DWORD>(sizeof(information));
    if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &information) == 0)
    {
        return std::nullopt;
    }
    return information.rcMonitor;
}

// 見せない試験の窓（主画面の作業領域の中）。style は製品の本窓と同じ WS_OVERLAPPEDWINDOW。
[[nodiscard]] HWND hidden_window(DWORD extra_style)
{
    return CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_OVERLAPPEDWINDOW | extra_style, 120,
                           140, 800, 500, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
}

void verify_fullscreen_key()
{
    using nenenib::core::EditMode;
    using nenenib::core::EditorOperation;
    using nenenib::core::operation_for;
    const auto plain = win32::operation_chord(VK_F11, false, false);
    expect(plain.has_value() &&
               operation_for(plain.value(), EditMode::ordinary) ==
                   EditorOperation::toggle_fullscreen &&
               operation_for(plain.value(), EditMode::vim) == EditorOperation::toggle_fullscreen,
           "F11 toggles the full screen in both modes");
    expect(!win32::operation_chord(VK_F11, false, true).has_value() &&
               !win32::operation_chord(VK_F11, true, false).has_value(),
           "Shift+F11 and Ctrl+F11 are not mapped");
    expect(!win32::operation_chord(VK_ESCAPE, false, false).has_value(),
           "Esc is not a full screen key (the Vim Esc stays)");
}

// 通常の窓から入って戻る。
void verify_normal_round_trip(HWND window, const RECT &monitor)
{
    win32::FullscreenWindow fullscreen;
    const RECT before = window_rect(window);
    const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    const auto record = win32::window_placement_of(window);
    fullscreen.toggle(window);
    const RECT inside = window_rect(window);
    expect(fullscreen.active() && same_rect(inside, monitor),
           "entering covers exactly the monitor the window is on");
    expect((GetWindowLongPtrW(window, GWL_STYLE) & frame_style) == 0,
           "the caption and the sizing frame are taken off while full screen");
    expect(IsWindowVisible(window) == FALSE, "entering does not show the window");
    expect(record.has_value() && fullscreen.placement_of(window) == record,
           "closing while full screen records the placement from before entering");
    const RECT borders =
        win32::resize_borders(8, fullscreen.borderless(window), inside, std::optional{monitor});
    // モニターの端に接した辺は最大化でなくても 0 になるので、縁を消す判定そのものも読む。
    expect(fullscreen.borderless(window) && same_rect(borders, RECT{0, 0, 0, 0}) &&
               !fullscreen.insets_client(window),
           "the edges cannot be grabbed and the client is not inset while full screen");
    expect(same_rect(fullscreen.dpi_bounds(RECT{monitor.left + 10, monitor.top + 10,
                                                monitor.left + 300, monitor.top + 200}),
                     monitor),
           "a DPI change while full screen covers the monitor under the suggested rectangle");
    static_cast<void>(SetWindowPos(window, nullptr, monitor.left + 30, monitor.top + 20, 500, 300,
                                   SWP_NOZORDER | SWP_NOACTIVATE));
    expect(fullscreen.refit(window) && same_rect(window_rect(window), monitor) &&
               !fullscreen.refit(window),
           "a window moved while full screen is fitted back to its monitor once");
    expect(fullscreen.take_command(window, SC_MOVE) && fullscreen.take_command(window, SC_SIZE) &&
               !fullscreen.take_command(window, SC_CLOSE) &&
               !fullscreen.take_command(window, SC_MINIMIZE) && fullscreen.active(),
           "moving and sizing from the window menu are swallowed while full screen");
    fullscreen.toggle(window);
    expect(!fullscreen.active() && same_rect(window_rect(window), before) &&
               GetWindowLongPtrW(window, GWL_STYLE) == style,
           "leaving puts back the rectangle and the frame from before entering");
    expect(fullscreen.placement_of(window) == win32::window_placement_of(window) &&
               !fullscreen.refit(window) && !fullscreen.take_command(window, SC_MOVE) &&
               !fullscreen.borderless(window) &&
               !fullscreen.take_caption(window, WM_NCLBUTTONDOWN, HTCAPTION) &&
               !fullscreen.take_maximize_button(window),
           "after leaving the window is an ordinary window again");
    // 窓のメニューの「元に戻す」（最小化していない窓）は全画面をやめる。
    fullscreen.toggle(window);
    expect(fullscreen.take_command(window, SC_RESTORE) && !fullscreen.active() &&
               same_rect(window_rect(window), before),
           "Restore from the window menu leaves the full screen");
}

// 帯の押しと □（窓の手続きの press_caption と activate_caption が 1 行で呼ぶ）。
void verify_caption_presses(HWND window)
{
    win32::FullscreenWindow fullscreen;
    const RECT before = window_rect(window);
    fullscreen.toggle(window);
    expect(fullscreen.take_caption(window, WM_NCLBUTTONDOWN, HTCAPTION) && fullscreen.active() &&
               !fullscreen.take_caption(window, WM_NCLBUTTONDOWN, HTCLOSE) &&
               !fullscreen.take_caption(window, WM_NCLBUTTONDOWN, HTMAXBUTTON),
           "pressing the empty band is swallowed while full screen and the buttons are not");
    expect(fullscreen.take_caption(window, WM_NCLBUTTONDBLCLK, HTCAPTION) && !fullscreen.active() &&
               same_rect(window_rect(window), before),
           "double-clicking the empty band leaves the full screen");
    fullscreen.toggle(window);
    expect(fullscreen.take_maximize_button(window) && !fullscreen.active() &&
               same_rect(window_rect(window), before),
           "the maximize button leaves the full screen");
}

// 全画面の間に最小化して、その間の「最大化」で最大化の印が立っても、やめるときに入る前の値へ揃える
// （m2）。最小化の間の SC_MAXIMIZE と SC_RESTORE は既定の処理へ渡る（使い捨ての窓で確かめる・
// SetWindowLongPtrW は WS_MINIMIZE を立てられても外せないので、見せずに最小化を解く道が無い）。
// 既定の処理が立てる最大化の印は、試験の窓に印を直に立てて写す。
void verify_maximized_while_minimized(HWND window, const RECT &monitor)
{
    const HWND minimized = hidden_window(0);
    if (minimized != nullptr)
    {
        win32::FullscreenWindow iconic;
        iconic.toggle(minimized);
        static_cast<void>(SetWindowLongPtrW(minimized, GWL_STYLE,
                                            GetWindowLongPtrW(minimized, GWL_STYLE) | WS_MINIMIZE));
        expect(IsIconic(minimized) != 0 && !iconic.take_command(minimized, SC_MAXIMIZE) &&
                   !iconic.take_command(minimized, SC_RESTORE) && iconic.active() &&
                   !iconic.refit(minimized),
               "while minimized, Maximize and Restore go to the default handling and stay full "
               "screen");
        static_cast<void>(DestroyWindow(minimized));
    }
    win32::FullscreenWindow fullscreen;
    const RECT before = window_rect(window);
    const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    fullscreen.toggle(window);
    static_cast<void>(
        SetWindowLongPtrW(window, GWL_STYLE, GetWindowLongPtrW(window, GWL_STYLE) | WS_MAXIMIZE));
    static_cast<void>(SetWindowPos(window, nullptr, monitor.left, monitor.top, 600, 400,
                                   SWP_NOZORDER | SWP_NOACTIVATE));
    expect(IsZoomed(window) != 0 && fullscreen.refit(window) &&
               same_rect(window_rect(window), monitor),
           "the window maximized from the minimized state is fitted back to the monitor");
    fullscreen.toggle(window);
    expect(!fullscreen.active() && IsZoomed(window) == 0 &&
               same_rect(window_rect(window), before) &&
               GetWindowLongPtrW(window, GWL_STYLE) == style,
           "leaving puts the maximized mark back to the value from before entering");
}

// 最大化から入ったら最大化に戻る。
void verify_maximized_round_trip(HWND window, const RECT &monitor)
{
    win32::FullscreenWindow fullscreen;
    const RECT before = window_rect(window);
    const auto record = win32::window_placement_of(window);
    const bool inset_before = fullscreen.insets_client(window);
    fullscreen.toggle(window);
    expect(fullscreen.active() && same_rect(window_rect(window), monitor),
           "entering from the maximized window covers the monitor");
    expect(inset_before && !fullscreen.insets_client(window) && fullscreen.borderless(window),
           "the maximized window insets the client and the full screen does not");
    expect(record.has_value() && record.value().maximized &&
               fullscreen.placement_of(window) == record,
           "closing while full screen records the maximized placement from before entering");
    fullscreen.toggle(window);
    expect(!fullscreen.active() && IsZoomed(window) != 0 &&
               same_rect(window_rect(window), before) &&
               (GetWindowLongPtrW(window, GWL_STYLE) & frame_style) == frame_style,
           "leaving goes back to the maximized window");
    expect(win32::window_placement_of(window) == record && fullscreen.insets_client(window),
           "the normal position of the maximized window survives the full screen");
}
} // namespace

void verify_fullscreen_window()
{
    verify_fullscreen_key();
    const HWND window = hidden_window(0);
    const auto monitor = window == nullptr ? std::nullopt : monitor_rect(window);
    expect(monitor.has_value(), "the hidden test window is made on a monitor");
    if (monitor.has_value())
    {
        verify_normal_round_trip(window, monitor.value());
        verify_caption_presses(window);
        verify_maximized_while_minimized(window, monitor.value());
    }
    if (window != nullptr)
    {
        static_cast<void>(DestroyWindow(window));
    }
    const HWND maximized = hidden_window(WS_MAXIMIZE);
    const auto zoomed_monitor = maximized == nullptr ? std::nullopt : monitor_rect(maximized);
    if (zoomed_monitor.has_value() && IsZoomed(maximized) != 0)
    {
        verify_maximized_round_trip(maximized, zoomed_monitor.value());
    }
    else
    {
        unmeasured("a hidden window created with WS_MAXIMIZE is not maximized on this machine");
    }
    if (maximized != nullptr)
    {
        static_cast<void>(DestroyWindow(maximized));
    }
}
} // namespace nenenib::tests::ui
