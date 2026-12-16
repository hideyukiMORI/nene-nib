#pragma once

#include <cstdint>

namespace nenenib::application
{
// 描けなかった frame の失敗の分け方（ADR 0133 の 2026-12-15 の追補・#2287）。
// device_lost は device が外れた、frame_wait は device が生きたまま frame の待ちが
// 立たなかった（時間切れ・待ちの失敗）、other はそれ以外の描画の失敗。
// ui の失敗の種類はこの 3 つのどれかに写す。値が増えたら render_step の switch が落ちる。
enum class RenderFault : std::uint8_t
{
    device_lost,
    frame_wait,
    other
};
} // namespace nenenib::application
