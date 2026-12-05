#include "WindowPlacementCalls.hpp"

#include "DefaultWindow.hpp"
#include "DevicePixels.hpp"
#include "LayoutRect.hpp"

#include <ShellScalingApi.h>

#include <bit>
#include <cstdint>
#include <variant>

namespace nenenib::ui::win32
{
namespace
{
// EnumDisplayMonitors の受け手。data は screen_areas の列（std::bit_cast で戻す・CPP-009）。
BOOL CALLBACK collect_screen(HMONITOR monitor, HDC, LPRECT, LPARAM data)
{
    auto *const screens = std::bit_cast<std::vector<core::ScreenArea> *>(data);
    MONITORINFO information{};
    information.cbSize = static_cast<DWORD>(sizeof(information));
    if (GetMonitorInfoW(monitor, &information) == 0)
    {
        return TRUE;
    }
    UINT dpi_x = core::reference_dpi;
    UINT dpi_y = core::reference_dpi;
    if (FAILED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpi_x, &dpi_y)))
    {
        dpi_x = core::reference_dpi;
    }
    const RECT &work = information.rcWork;
    screens->push_back(
        core::ScreenArea{core::LayoutRect{work.left, work.top, work.right, work.bottom}, dpi_x});
    return TRUE;
}

// 作業領域の座標の矩形を画面座標へ（タスクバーが左か上にあると原点がずれる）。
[[nodiscard]] RECT screen_rect_of(HWND window, RECT normal) noexcept
{
    MONITORINFO information{};
    information.cbSize = static_cast<DWORD>(sizeof(information));
    if (GetMonitorInfoW(MonitorFromRect(&normal, MONITOR_DEFAULTTONEAREST), &information) == 0 &&
        GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &information) == 0)
    {
        return normal;
    }
    const LONG dx = information.rcWork.left - information.rcMonitor.left;
    const LONG dy = information.rcWork.top - information.rcMonitor.top;
    return RECT{normal.left + dx, normal.top + dy, normal.right + dx, normal.bottom + dy};
}

// 判定の答えの 2 つの選択肢（fitted_window が std::visit で写す）。
[[nodiscard]] std::optional<core::FittedWindow> fitted_of(const core::FittedWindow &fitted) noexcept
{
    return fitted;
}

[[nodiscard]] std::optional<core::FittedWindow> fitted_of(const core::DefaultWindow &) noexcept
{
    return std::nullopt;
}
} // namespace

std::vector<core::ScreenArea> screen_areas()
{
    std::vector<core::ScreenArea> screens;
    static_cast<void>(EnumDisplayMonitors(nullptr, nullptr, collect_screen,
                                          std::bit_cast<LPARAM>(&screens)));
    return screens;
}

std::optional<core::WindowPlacement> window_placement_of(HWND window)
{
    WINDOWPLACEMENT placement{};
    placement.length = static_cast<UINT>(sizeof(placement));
    if (window == nullptr || GetWindowPlacement(window, &placement) == 0)
    {
        return std::nullopt;
    }
    const bool minimized = IsIconic(window) != 0;
    const bool maximized = IsZoomed(window) != 0 ||
                           (minimized && (placement.flags & WPF_RESTORETOMAXIMIZED) != 0U);
    RECT bounds{};
    if (minimized || maximized)
    {
        bounds = screen_rect_of(window, placement.rcNormalPosition);
    }
    else if (GetWindowRect(window, &bounds) == 0)
    {
        return std::nullopt;
    }
    return core::WindowPlacement{bounds.left,
                                 bounds.top,
                                 bounds.right - bounds.left,
                                 bounds.bottom - bounds.top,
                                 GetDpiForWindow(window),
                                 maximized};
}

std::optional<core::FittedWindow> fitted_window(const core::WindowFit &fit) noexcept
{
    return std::visit([](const auto &answer) noexcept { return fitted_of(answer); }, fit);
}

bool shown_maximized(const core::WindowFit &fit) noexcept
{
    return std::visit([](const auto &answer) noexcept { return answer.maximized; }, fit);
}
} // namespace nenenib::ui::win32
