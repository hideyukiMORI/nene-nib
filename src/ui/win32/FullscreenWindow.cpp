#include "FullscreenWindow.hpp"

#include "FullscreenBounds.hpp"
#include "LayoutRect.hpp"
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

// モニターの矩形 → 全画面の窓の矩形（core の 1 本）。
[[nodiscard]] RECT covering(const RECT &monitor) noexcept
{
    const auto bounds = core::fullscreen_bounds(
        core::LayoutRect{monitor.left, monitor.top, monitor.right, monitor.bottom});
    return RECT{bounds.left, bounds.top, bounds.right, bounds.bottom};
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
    // 置き方は入る前に読む（閉じるときの記録・決定 6）。
    placement_ = window_placement_of(window);
    bounds_ = bounds;
    const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    removed_style_ = style & frame_style;
    // 先に印を立てる。SetWindowPos の中で届く WM_NCCALCSIZE・WM_SIZE・WM_MOVE が全画面として
    // 答える（client を内へ寄せない・合わせ直しは矩形が同じなので動かない）。
    active_ = true;
    static_cast<void>(SetWindowLongPtrW(window, GWL_STYLE, style & ~frame_style));
    place(window, covering(monitor.value()), quiet_move | SWP_FRAMECHANGED);
}

void FullscreenWindow::leave(HWND window) noexcept
{
    if (!active_)
    {
        return;
    }
    active_ = false;
    const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    static_cast<void>(SetWindowLongPtrW(window, GWL_STYLE, style | removed_style_));
    place(window, bounds_, quiet_move | SWP_FRAMECHANGED);
    placement_ = std::nullopt;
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
    const RECT target = covering(monitor.value());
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
    return monitor.has_value() ? covering(monitor.value()) : suggested;
}

bool FullscreenWindow::take_command(HWND window, WPARAM command) noexcept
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

std::optional<core::WindowPlacement> FullscreenWindow::placement_of(HWND window) const
{
    return active_ ? placement_ : window_placement_of(window);
}
} // namespace nenenib::ui::win32
