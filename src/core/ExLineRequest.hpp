#pragma once

#include "ExRange.hpp"

namespace nenenib::core
{
// 範囲だけの Ex の行（`:N` `:$` `:+2` `:'a` `:1,3` `:1 2` `:.,.+N`・ADR 0022 の追補 #847 / #1526 /
// #2048）。range は書いたままの番地の列で、行に解くのは本文とマークを知っている engine
// （vim_line_jumped・Vim の ex_range_without_command）。行き先は最後の番地の行で、本文の行数を
// 超えたら最後の行・0 は 1 行目・負とマークが無いのは断り（E16・E20）。番地の無い range は
// 「動かさない」（VISUAL の `:` が置く `:'<,'>` だけの行・Vim は選択の先の端に残す・実測）。
struct ExLineRequest
{
    ExRange range;
};
} // namespace nenenib::core
