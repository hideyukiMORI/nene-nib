#pragma once

#include <cstdint>

namespace nenenib::ui::win32
{
enum class RenderFailure : std::uint8_t
{
    device_creation,
    swap_chain,
    composition,
    direct2d,
    directwrite,
    device_lost,
    // frame の待ちが立たなかったが device は外れていない（ADR 0133 の 2026-12-15 の追補・#2287）。
    frame_wait
};
} // namespace nenenib::ui::win32
