#pragma once

#include "RenderFault.hpp"

#include <cstdint>

namespace nenenib::application
{
// frame の待ちが立たずに続けて飛ばしてよい回数。この回数を飛ばした後にまた立たなければ作り直しを
// 1 回試す（ADR 0133 の 2026-12-15 の追補・#2287）。数は時計ではなく回数で、持つのはここ 1 か所。
inline constexpr std::uint32_t frame_wait_skip_limit = 3;

// 描けなかった frame の次の一歩（ADR 0133 の 2026-12-15 の追補）。ui はこの値に従って動くだけ。
enum class RenderStep : std::uint8_t
{
    // その frame を描かずに飛ばし、描き直しを積み直す。
    skip_frame,
    // 古い renderer を先に解放して 1 回だけ作り直す（recover）。駄目なら abandon。
    recover,
    // 描画を失った終わり（abandon）へ。
    abandon
};

// 失敗の分け方と、その前に frame の待ちで続けて飛ばした回数（1 回でも描けたら 0）から次の一歩を
// 決める純関数（ADR 0133 の 2026-12-15 の追補）。device lost は作り直し、それ以外の描画の失敗は
// 終わり。frame の待ちは frame_wait_skip_limit 回まで飛ばし、その次で作り直し、作り直した後も
// 立たなければ終わり。
[[nodiscard]] RenderStep render_step(RenderFault fault, std::uint32_t skipped_frames) noexcept;
} // namespace nenenib::application
