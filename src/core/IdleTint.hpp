#pragma once

#include <cstdint>

namespace nenenib::core
{
// 演出の色（ADR 0203 の決定 4）。core::Palette のトークンの名指しで、色の値は持たない（ui が
// frame.palette から引く・ADR 0008 決定 8）。値が増えたら写す側の switch が落ちる（CPP-002）。
enum class IdleTint : std::uint8_t
{
    text,
    accent
};
} // namespace nenenib::core
