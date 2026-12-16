#include "FirstActivation.hpp"

namespace nenenib::ui::win32
{
namespace
{
// 起こし手が名指ししても、今日の ShowWindow(SW_SHOW) と同じく「活性化して普通に見せる」値。
[[nodiscard]] bool plain_show(WORD requested) noexcept
{
    return requested == SW_SHOWNORMAL || requested == SW_SHOW || requested == SW_SHOWDEFAULT;
}
} // namespace

int first_show_command(bool maximized, std::optional<WORD> requested) noexcept
{
    if (maximized)
    {
        return SW_SHOWMAXIMIZED;
    }
    if (requested.has_value() && !plain_show(requested.value()))
    {
        return SW_SHOW;
    }
    return SW_SHOWNOACTIVATE;
}

bool activates_after_first_frame(int shown, HWND before, HWND now, HWND self) noexcept
{
    return shown == SW_SHOWNOACTIVATE && (now == nullptr || now == before || now == self);
}
} // namespace nenenib::ui::win32
