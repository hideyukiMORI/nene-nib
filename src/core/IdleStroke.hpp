#pragma once

#include "IdlePoint.hpp"
#include "IdleTint.hpp"

#include <cstdint>

namespace nenenib::core
{
// 演出が描く線の 1 区間（ADR 0203 の決定 4・B の橙の線）。太さは core の定数 idle_pen_stroke_dips。
// 公開 aggregate（CPP-003）。
struct IdleStroke
{
    IdlePoint from;
    IdlePoint to;
    IdleTint tint = IdleTint::accent;
    std::uint8_t opacity = 0;
};
} // namespace nenenib::core
