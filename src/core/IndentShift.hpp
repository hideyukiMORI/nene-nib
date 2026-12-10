#pragma once

#include <cstdint>

namespace nenenib::core
{
// 通常モードの字下げを動かす向き（#2250・ADR 0196 の 2026-12-10 の追補 #2250）。deeper は Tab の
// 鍵（1 段深く）、shallower は Shift+Tab の鍵（1 段浅く）。閉じた enum なので、向きが増えたら
// 写す switch が落ちる（CPP-002）。
enum class IndentShift : std::uint8_t
{
    deeper,
    shallower
};
} // namespace nenenib::core
