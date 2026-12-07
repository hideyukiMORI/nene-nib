#pragma once

#include "IdlePoint.hpp"
#include "IdleTint.hpp"

#include <cstdint>

namespace nenenib::core
{
// 演出が描く 1 字（ADR 0203 の決定 4）。at はその字の升の左上、opacity は 0〜255。公開 aggregate
// （CPP-003）。
struct IdleGlyph
{
    char32_t character = U' ';
    IdlePoint at;
    IdleTint tint = IdleTint::text;
    std::uint8_t opacity = 0;
};
} // namespace nenenib::core
