#include "Win32IdleWatch.hpp"

#include <windows.h>

#include <shellapi.h>

#include <cstdint>

namespace nenenib::adapters::win32
{
namespace
{
// GetSystemPowerStatus の ACLineStatus の「電池」（1 は AC・255 は不明）。
constexpr BYTE on_battery_line = 0;

[[nodiscard]] bool fullscreen_busy() noexcept
{
    QUERY_USER_NOTIFICATION_STATE state{};
    if (FAILED(SHQueryUserNotificationState(&state)))
    {
        return false;
    }
    return state == QUNS_BUSY || state == QUNS_RUNNING_D3D_FULL_SCREEN ||
           state == QUNS_PRESENTATION_MODE;
}
} // namespace

std::uint32_t Win32IdleWatch::input_serial() noexcept
{
    LASTINPUTINFO last{};
    last.cbSize = sizeof(last);
    if (GetLastInputInfo(&last) == FALSE)
    {
        return 0;
    }
    return last.dwTime;
}

core::IdleSurroundings Win32IdleWatch::surroundings() noexcept
{
    SYSTEM_POWER_STATUS power{};
    const bool battery =
        GetSystemPowerStatus(&power) != FALSE && power.ACLineStatus == on_battery_line;
    return core::IdleSurroundings{battery, fullscreen_busy(),
                                  GetSystemMetrics(SM_REMOTESESSION) != 0};
}
} // namespace nenenib::adapters::win32
