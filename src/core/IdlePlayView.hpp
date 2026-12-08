#pragma once

#include "IdlePlayKind.hpp"

#include <cstdint>
#include <optional>

namespace nenenib::core
{
// frame に載る演出の表示値（ADR 0203 の決定 3）。frame は経過 ms から割った frame の番号（1 秒に
// 60）、left_frame は止めた frame の番号（戻りの途中だけ値）。ui は読むだけ（ARC-011）。公開
// aggregate（CPP-003）。
struct IdlePlayView
{
    IdlePlayKind kind = IdlePlayKind::pen;
    std::uint32_t seed = 0;
    std::uint32_t serial = 0;
    std::uint32_t frame = 0;
    std::optional<std::uint32_t> left_frame;
};
} // namespace nenenib::core
