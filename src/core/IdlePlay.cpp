// 起動画面を放置したときの遊びの演出の数え（ADR 0203 の決定 1〜3）。時計・乱数・OS に触れない
// （ARC-007）。
#include "IdlePlay.hpp"

#include "IntegerHash.hpp"

#include <algorithm>
#include <cstdint>

namespace nenenib::core
{
IdlePlayGate idle_play_gate(IdleSurroundings surroundings, bool visible, bool animated) noexcept
{
    if (!visible)
    {
        return IdlePlayGate::hidden;
    }
    if (!animated)
    {
        return IdlePlayGate::still;
    }
    if (surroundings.remote)
    {
        return IdlePlayGate::remote;
    }
    if (surroundings.fullscreen_busy)
    {
        return IdlePlayGate::fullscreen;
    }
    return surroundings.on_battery ? IdlePlayGate::battery : IdlePlayGate::open;
}

IdleWaitStep idle_wait_followed(IdleWait wait, IdleWatch watch) noexcept
{
    if (!watch.ground || watch.gate != IdlePlayGate::open || watch.input != wait.input)
    {
        return IdleWaitStep{IdleWait{watch.input, 0}, false};
    }
    const auto quiet =
        std::min<std::uint16_t>(static_cast<std::uint16_t>(wait.quiet + 1U), idle_play_quiet_ticks);
    return IdleWaitStep{IdleWait{watch.input, quiet}, quiet >= idle_play_quiet_ticks};
}

std::uint32_t idle_play_frame(std::uint32_t elapsed_ms) noexcept
{
    constexpr std::uint64_t per_second = 1000;
    return static_cast<std::uint32_t>((std::uint64_t{elapsed_ms} * idle_play_frames_per_second) /
                                      per_second);
}

std::uint32_t idle_play_seed(std::uint32_t input, std::uint32_t serial) noexcept
{
    constexpr std::uint32_t golden = 0x9E3779B9U;
    return mixed32(input ^ (serial * golden));
}
} // namespace nenenib::core
