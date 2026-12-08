#pragma once

#include "IdlePoint.hpp"
#include "IdleTint.hpp"

#include <cstdint>
#include <string>

namespace nenenib::core
{
// 演出が描く 1 字（ADR 0203 の決定 4 と 2026-12-07 の追補）。text は Vim の 1 文字（code point 1
// つと 直後の幅 0 の列・vim_character_end）の UTF-8、at はその字の升の左上、opacity は 0〜255。公開
// aggregate（CPP-003）。
struct IdleGlyph
{
    std::string text;
    IdlePoint at;
    IdleTint tint = IdleTint::text;
    std::uint8_t opacity = 0;
};
} // namespace nenenib::core
