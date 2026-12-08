#pragma once

#include <cstdint>

namespace nenenib::core
{
// 演出の位置（ADR 0203 の決定 4）。本文の欄の左上の升を原点に、升の 1/256 の固定小数（x は升の
// 幅、y は行の高さを 256 とする）。公開 aggregate（CPP-003）。
struct IdlePoint
{
    std::int32_t x = 0;
    std::int32_t y = 0;
};
} // namespace nenenib::core
