#pragma once

#include <cstdint>

namespace nenenib::core
{
// 演出の格子（ADR 0203 の決定 4）。本文の欄に入る本文の字体の半角の升の列の数と行の数。公開
// aggregate（CPP-003）。
struct IdlePlayGrid
{
    std::uint16_t columns = 0;
    std::uint16_t rows = 0;
};
} // namespace nenenib::core
