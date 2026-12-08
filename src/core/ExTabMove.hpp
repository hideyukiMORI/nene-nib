#pragma once

#include "ExTabMoveBy.hpp"

#include <cstddef>

namespace nenenib::core
{
// `:tabmove` の読んだ引数（#2191）。number は after の N と right / left の N（`+` `-` だけは
// 1）で、 last では読まない。範囲の外かどうかは本数を知っている controller が tab_moved_to
// で決める。
struct ExTabMove
{
    ExTabMoveBy by;
    std::size_t number;
};
} // namespace nenenib::core
