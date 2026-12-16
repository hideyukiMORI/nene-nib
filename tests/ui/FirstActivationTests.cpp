#include "FirstActivation.hpp"
#include "WindowChecks.hpp"

#include <bit>
#include <cstdint>
#include <optional>

namespace nenenib::tests::ui
{
namespace
{
// 窓の HANDLE は比べるだけなので、作らずに値で用意する。
HWND handle(std::uintptr_t value)
{
    return std::bit_cast<HWND>(value);
}

void verify_first_show()
{
    using nenenib::ui::win32::first_show_command;
    expect(first_show_command(false, std::nullopt) == SW_SHOWNOACTIVATE,
           "a plain start shows the window without activating it");
    expect(first_show_command(false, WORD{SW_SHOWNORMAL}) == SW_SHOWNOACTIVATE &&
               first_show_command(false, WORD{SW_SHOW}) == SW_SHOWNOACTIVATE &&
               first_show_command(false, WORD{SW_SHOWDEFAULT}) == SW_SHOWNOACTIVATE,
           "a launcher asking for the ordinary show (Explorer) still shows without activating");
    expect(first_show_command(true, std::nullopt) == SW_SHOWMAXIMIZED &&
               first_show_command(true, WORD{SW_SHOWMINNOACTIVE}) == SW_SHOWMAXIMIZED,
           "a window restored maximized shows maximized as before");
    expect(first_show_command(false, WORD{SW_SHOWMINNOACTIVE}) == SW_SHOW &&
               first_show_command(false, WORD{SW_SHOWMINIMIZED}) == SW_SHOW &&
               first_show_command(false, WORD{SW_SHOWMAXIMIZED}) == SW_SHOW &&
               first_show_command(false, WORD{SW_SHOWNOACTIVATE}) == SW_SHOW &&
               first_show_command(false, WORD{SW_HIDE}) == SW_SHOW,
           "any other show the launcher names goes through SW_SHOW for Windows to substitute");
}

void verify_activation_after_first_frame()
{
    using nenenib::ui::win32::activates_after_first_frame;
    const HWND self = handle(0x10);
    const HWND launcher = handle(0x20);
    const HWND elsewhere = handle(0x30);
    expect(activates_after_first_frame(SW_SHOWNOACTIVATE, launcher, launcher, self),
           "the launcher still in front lets the window come forward after the first frame");
    expect(activates_after_first_frame(SW_SHOWNOACTIVATE, launcher, nullptr, self) &&
               activates_after_first_frame(SW_SHOWNOACTIVATE, nullptr, nullptr, self),
           "no window in front also lets it come forward");
    expect(activates_after_first_frame(SW_SHOWNOACTIVATE, launcher, self, self),
           "a window already in front asks again harmlessly");
    expect(!activates_after_first_frame(SW_SHOWNOACTIVATE, launcher, elsewhere, self),
           "a person who moved to another window before the first frame keeps it");
    expect(!activates_after_first_frame(SW_SHOWMAXIMIZED, launcher, launcher, self) &&
               !activates_after_first_frame(SW_SHOW, launcher, launcher, self),
           "a window shown activated (maximized or named by the launcher) is not brought forward");
}
} // namespace

// 起動の窓を活性化せずに見せ、最初の frame の後に前へ出す判定（ADR 0013 の追補 2026-12-16・
// #895）。窓は作らず、前面にも出さない（前面化そのものは施主の机の筋書きで確かめる）。
void verify_first_activation()
{
    verify_first_show();
    verify_activation_after_first_frame();
}
} // namespace nenenib::tests::ui
