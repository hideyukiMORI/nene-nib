#pragma once

#include "Offset.hpp"

#include <cstddef>
#include <optional>

namespace nenenib::core
{
// 回数ぶん探す検索が、前に着いた位置へ戻ったかを見る覚え（#1334・#2469）。first は 1 回目に着いた
// 位置、anchor は anchored 歩目に着いた位置。値の書き手は vim_cycled_step の 1 本。
struct VimMatchCycle
{
    Offset first;
    Offset anchor;
    std::size_t anchored;
};

// step 歩目（0 から）に at へ着いた後の、進めてよい歩の番号。1
// 歩の答えは起点の位置だけで決まるので、
// 前に着いた位置へ戻れば、列はその間の長さの繰り返しになる。残りの回数から繰り返しの分を飛ばす。
// 輪に入る前の助走（同じ位置に留まる後ろ向きの `e` など）があると 1 回目の位置へは戻らないので、
// 歩の数が倍になるたびに覚え直す anchor とも比べる。歩く数は、違う位置の数の 4 倍までで止まる。
[[nodiscard]] std::size_t vim_cycled_step(std::optional<VimMatchCycle> &cycle, Offset at,
                                          std::size_t step, std::size_t count) noexcept;
} // namespace nenenib::core
