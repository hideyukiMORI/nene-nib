#pragma once

#include "IdleSurroundings.hpp"
#include "IdleWatchPort.hpp"

#include <cstdint>

namespace nenenib::adapters::win32
{
// 起動画面の放置を見る OS の口（ADR 0203 の決定 1・2）。input_serial は GetLastInputInfo の dwTime
// （読めなければ 0・等しいかだけで比べる番号として渡す）。surroundings は GetSystemPowerStatus の
// AC の 状態（0 だけを電池に数え、不明の 255 は数えない）・SHQueryUserNotificationState（全画面の
// D3D・ 発表の形・忙しい全画面を fullscreen_busy
// に。読めなければ偽）・GetSystemMetrics(SM_REMOTESESSION)。 どれも状態を持たない。
class Win32IdleWatch final : public application::IdleWatchPort
{
  public:
    Win32IdleWatch() = default;
    ~Win32IdleWatch() override = default;
    Win32IdleWatch(const Win32IdleWatch &) = delete;
    Win32IdleWatch(Win32IdleWatch &&) = delete;
    Win32IdleWatch &operator=(const Win32IdleWatch &) = delete;
    Win32IdleWatch &operator=(Win32IdleWatch &&) = delete;

    [[nodiscard]] std::uint32_t input_serial() noexcept override;
    [[nodiscard]] core::IdleSurroundings surroundings() noexcept override;
};
} // namespace nenenib::adapters::win32
