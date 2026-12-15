#pragma once

#include <windows.h>

#include <cstdint>

namespace nenenib::ui::win32
{
// flip model の frame の待ち（WaitForSingleObjectEx）の結果
// （ADR 0133 の 2026-12-15 の追補・#2287）。待ちは alertable にしないので
// WAIT_IO_COMPLETION は来ない。semaphore に WAIT_ABANDONED は無い。
enum class FrameWait : std::uint8_t
{
    signaled,
    timed_out,
    failed
};

[[nodiscard]] constexpr FrameWait frame_wait_of(DWORD waited) noexcept
{
    if (waited == WAIT_OBJECT_0)
    {
        return FrameWait::signaled;
    }
    return waited == WAIT_TIMEOUT ? FrameWait::timed_out : FrameWait::failed;
}
} // namespace nenenib::ui::win32
