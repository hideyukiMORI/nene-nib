#pragma once

#include "LayoutRect.hpp"
#include "VimKeysColumns.hpp"

#include <array>
#include <cstdint>

namespace nenenib::core
{
// 鍵の問いの面の矩形（物理画素・ADR 0210 の決定 6）。描画と当たりが同じ値を読む。card の中で、
// close（×）と buttons（Vim・Windows の順）は送りに依らず動かない。残りの字は clip の中を scroll
// だけ上へ送った所で、clip に収まれば scroll_limit は 0。header と rows は表の行の箱（列は
// vim_keys_cell）で、上下の余白を含む。
struct VimKeysLayout
{
    LayoutRect veil;
    LayoutRect card;
    LayoutRect close;
    LayoutRect clip;
    LayoutRect title;
    LayoutRect description;
    LayoutRect header;
    std::array<LayoutRect, 9> rows;
    LayoutRect lost;
    LayoutRect escape;
    std::array<LayoutRect, 2> buttons;
    VimKeysColumns columns;
    std::int32_t scroll;
    std::int32_t scroll_limit;
    std::uint32_t dpi;
};
} // namespace nenenib::core
