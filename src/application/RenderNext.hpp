#pragma once

#include "RenderFault.hpp"
#include "RenderStep.hpp"

#include <cstdint>

namespace nenenib::application
{
// render_step の答え: 次の一歩と、窓が次に覚える「frame の待ちが続けて立たなかった回数」
// （ADR 0133 の 2026-12-15 の追補・#2287）。窓は数を自分で数えず、返った数を置くだけ。
struct RenderNext
{
    RenderStep step;
    std::uint32_t skipped_frames;
};

// 失敗の分け方と、frame の待ちが続けて立たなかった回数（1 回でも描けたら 0）から次の一歩と次の
// 数を決める純関数（ADR 0133 の 2026-12-15 の追補）。device lost は作り直し、それ以外の描画の失敗は
// 終わり（どちらも数は変えない）。frame の待ちは数を 1 増やし、frame_wait_skip_limit 回まで飛ばし、
// その次で作り直し、作り直した後も立たなければ終わり。
[[nodiscard]] RenderNext render_step(RenderFault fault, std::uint32_t skipped_frames) noexcept;
} // namespace nenenib::application
