#pragma once

#include "LayoutRect.hpp"
#include "VimKeysColumns.hpp"
#include "VimKeysHeights.hpp"

#include <array>
#include <cstdint>

namespace nenenib::core
{
// 鍵の問いの面の配置の材料（ADR 0210 の決定 6）。area は面を置ける帯（タイトルバーの下から
// ステータスバーの上）、buttons はボタンの字の幅（Vim・Windows の順）、scroll は状態の送り。
struct VimKeysLayoutRequest
{
    LayoutRect area;
    std::uint32_t dpi;
    VimKeysColumns columns;
    VimKeysHeights heights;
    std::array<std::int32_t, 2> buttons;
    std::int32_t scroll;
};
} // namespace nenenib::core
