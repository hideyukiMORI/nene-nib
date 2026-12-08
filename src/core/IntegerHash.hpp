#pragma once

#include <cstdint>

namespace nenenib::core
{
// 32 ビットの整数の混ぜ（lowbias32・決定的）。打ったときの粒（ADR 0192 の追補）と起動画面の遊びの
// 演出（ADR 0203 の決定 4）が同じ 1 本を読む（ARC-001）。乱数・時刻を読まない（ARC-007）。「i
// 番目の 乱数」は mixed32(seed ^ (i × 0x9E3779B9)) の形で引き、生成器の状態を持たない。
[[nodiscard]] constexpr std::uint32_t mixed32(std::uint32_t value) noexcept
{
    constexpr std::uint32_t first = 0x7FEB352DU;
    constexpr std::uint32_t second = 0x846CA68BU;
    constexpr unsigned half = 16U;
    constexpr unsigned middle = 15U;
    value ^= value >> half;
    value *= first;
    value ^= value >> middle;
    value *= second;
    value ^= value >> half;
    return value;
}
} // namespace nenenib::core
