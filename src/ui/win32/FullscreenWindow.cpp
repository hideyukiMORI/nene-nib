#include "FullscreenWindow.hpp"

#include "FittedWindow.hpp"
#include "LayoutRect.hpp"
#include "ScreenArea.hpp"
#include "WindowFit.hpp"
#include "WindowPlacementCalls.hpp"

namespace nenenib::ui::win32
{
namespace
{
// 全画面の間に外す枠の印（影・Snap・縁の伸縮・帯）。WS_MINIMIZEBOX と WS_SYSMENU は残す（タスク
// バーのボタンで最小化して戻せる）。
constexpr LONG_PTR frame_style = WS_CAPTION | WS_THICKFRAME;
constexpr UINT quiet_move = SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE;

// モニターの物理の端（rcMonitor）。取れなければ値なし。
[[nodiscard]] std::optional<RECT> monitor_of(HMONITOR monitor) noexcept
{
    MONITORINFO information{};
    information.cbSize = static_cast<DWORD>(sizeof(information));
    if (monitor == nullptr || GetMonitorInfoW(monitor, &information) == 0)
    {
        return std::nullopt;
    }
    return information.rcMonitor;
}

// 窓の居る画面の作業領域と窓の DPI（戻り先の判定の current）。読めなければ原点の空の領域。
[[nodiscard]] core::ScreenArea current_screen(HWND window) noexcept
{
    MONITORINFO information{};
    information.cbSize = static_cast<DWORD>(sizeof(information));
    core::LayoutRect work{0, 0, 0, 0};
    if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &information) != 0)
    {
        const RECT &area = information.rcWork;
        work = core::LayoutRect{area.left, area.top, area.right, area.bottom};
    }
    return core::ScreenArea{work, GetDpiForWindow(window)};
}

[[nodiscard]] bool same_rect(const RECT &left, const RECT &right) noexcept
{
    return left.left == right.left && left.top == right.top && left.right == right.right &&
           left.bottom == right.bottom;
}

void place(HWND window, const RECT &bounds, UINT flags) noexcept
{
    static_cast<void>(SetWindowPos(window, nullptr, bounds.left, bounds.top,
                                   bounds.right - bounds.left, bounds.bottom - bounds.top, flags));
}
} // namespace

bool FullscreenWindow::active() const noexcept
{
    return active_;
}

void FullscreenWindow::toggle(HWND window)
{
    if (active_)
    {
        leave(window);
        return;
    }
    enter(window);
}

void FullscreenWindow::enter(HWND window)
{
    const auto monitor = monitor_of(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
    RECT bounds{};
    if (!monitor.has_value() || IsIconic(window) != 0 || GetWindowRect(window, &bounds) == 0)
    {
        return;
    }
    // 置き方は入る前に読む（閉じるときの記録・戻り先の判定・決定 4 と 6）。読めなければ入らない。
    const auto placement = window_placement_of(window);
    if (!placement.has_value())
    {
        return;
    }
    placement_ = placement;
    bounds_ = bounds;
    const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    removed_style_ = style & frame_style;
    // 先に印を立てる。SetWindowPos の中で届く WM_NCCALCSIZE・WM_SIZE・WM_MOVE が全画面として
    // 答える（client を内へ寄せない・合わせ直しは矩形が同じなので動かない）。
    active_ = true;
    static_cast<void>(SetWindowLongPtrW(window, GWL_STYLE, style & ~frame_style));
    place(window, monitor.value(), quiet_move | SWP_FRAMECHANGED);
}

void FullscreenWindow::leave(HWND window)
{
    if (!active_ || !placement_.has_value())
    {
        return;
    }
    active_ = false;
    const core::WindowPlacement entered = placement_.value();
    placement_ = std::nullopt;
    // 枠の印を足し戻し、最大化の印は入る前の値に揃える（全画面の間に外から変わっても・m2）。
    const LONG_PTR style = (GetWindowLongPtrW(window, GWL_STYLE) | removed_style_) &
                           ~static_cast<LONG_PTR>(WS_MAXIMIZE);
    const LONG_PTR zoomed = entered.maximized ? static_cast<LONG_PTR>(WS_MAXIMIZE) : 0;
    const auto moved = core::fullscreen_return(entered, screen_areas(), current_screen(window));
    if (!moved.has_value())
    {
        static_cast<void>(SetWindowLongPtrW(window, GWL_STYLE, style | zoomed));
        place(window, bounds_, quiet_move | SWP_FRAMECHANGED);
        return;
    }
    // 入る前の置き方が今の画面に置けない: 通常の窓として置き直し（大きさは起動の place_window と
    // 同じく窓の DPI へ比で合わせる）、最大化だったならその画面で最大化する。
    const core::FittedWindow &fitted = moved.value();
    const auto from = static_cast<int>(fitted.dpi);
    const auto to = static_cast<int>(GetDpiForWindow(window));
    const core::LayoutRect &target = fitted.bounds;
    static_cast<void>(SetWindowLongPtrW(window, GWL_STYLE, style));
    place(window,
          RECT{target.left, target.top, target.left + MulDiv(core::width_of(target), to, from),
               target.top + MulDiv(core::height_of(target), to, from)},
          quiet_move | SWP_FRAMECHANGED);
    if (fitted.maximized)
    {
        ShowWindow(window, SW_MAXIMIZE);
    }
}

bool FullscreenWindow::refit(HWND window) noexcept
{
    // 合わせ直しの SetWindowPos の中で届く WM_SIZE・WM_MOVE からは動かさない（OS が矩形を
    // そのとおりに置けなくても、入れ子が続かない）。
    if (!active_ || refitting_ || IsIconic(window) != 0)
    {
        return false;
    }
    const auto monitor = monitor_of(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
    RECT placed{};
    if (!monitor.has_value() || GetWindowRect(window, &placed) == 0)
    {
        return false;
    }
    const RECT target = monitor.value();
    if (same_rect(placed, target))
    {
        return false;
    }
    refitting_ = true;
    place(window, target, quiet_move);
    refitting_ = false;
    return true;
}

RECT FullscreenWindow::dpi_bounds(const RECT &suggested) const noexcept
{
    if (!active_)
    {
        return suggested;
    }
    const auto monitor = monitor_of(MonitorFromRect(&suggested, MONITOR_DEFAULTTONEAREST));
    return monitor.has_value() ? monitor.value() : suggested;
}

bool FullscreenWindow::take_command(HWND window, WPARAM command)
{
    if (!active_)
    {
        return false;
    }
    // 下位 4 bit は OS が使う（WM_SYSCOMMAND の約束）。OS の命令は開いた集合（CPP-017）。
    constexpr WPARAM command_mask = 0xFFF0U;
    switch (command & command_mask)
    {
    case SC_MOVE:
    case SC_SIZE:
        return true;
    case SC_MAXIMIZE:
    case SC_RESTORE:
        if (IsIconic(window) != 0)
        {
            return false;
        }
        leave(window);
        return true;
    default:
        return false;
    }
}

bool FullscreenWindow::borderless(HWND window) const noexcept
{
    return IsZoomed(window) != 0 || active_;
}

bool FullscreenWindow::insets_client(HWND window) const noexcept
{
    return IsZoomed(window) != 0 && !active_;
}

bool FullscreenWindow::take_caption(HWND window, UINT message, WPARAM hit)
{
    if (!active_ || hit != HTCAPTION)
    {
        return false;
    }
    if (message == WM_NCLBUTTONDBLCLK)
    {
        leave(window);
    }
    return true;
}

bool FullscreenWindow::take_maximize_button(HWND window)
{
    if (!active_)
    {
        return false;
    }
    leave(window);
    return true;
}

std::optional<core::WindowPlacement> FullscreenWindow::placement_of(HWND window) const
{
    return active_ ? placement_ : window_placement_of(window);
}
} // namespace nenenib::ui::win32
