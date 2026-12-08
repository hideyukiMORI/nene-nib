#pragma once

#include "IdlePlayKind.hpp"

#include <cstdint>
#include <optional>

namespace nenenib::core
{
// 演出の 1 回（ADR 0203 の決定 3）。seed は始めた合図の入力の番号と serial を混ぜた種、serial は
// 始まるたびに 1 つ進む番号（ui の経過の起点と合わせる）、elapsed は合図が運ぶ経過 ms、left_at は
// 止めた時点の経過 ms（値があれば戻りの 0.15 秒の途中）。controller の覚え。公開 aggregate
// （CPP-003）。
struct IdlePlayRun
{
    IdlePlayKind kind = IdlePlayKind::pen;
    std::uint32_t seed = 0;
    std::uint32_t serial = 0;
    std::uint32_t elapsed = 0;
    std::optional<std::uint32_t> left_at;
};
} // namespace nenenib::core
