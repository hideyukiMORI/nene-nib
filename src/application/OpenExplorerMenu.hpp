#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace nenenib::application
{
// 左の木の右クリックのメニューを開く（#1014・ADR 0204 の決定 4）。x と y は開く点（クライアント
// 座標の物理画素）。row は右クリックした木の行（行の外なら木の行の数）で、controller がその行を
// 選んでから開く（行の外なら選びを外す・作る場所はルートになる）。メニューキーと Shift+F10
// は値なしで、 今の選びのまま開く。使う人の操作なので keeps_tab_walk にも begin_intent
// の表にも書かない。
struct OpenExplorerMenu
{
    std::int32_t x;
    std::int32_t y;
    std::optional<std::size_t> row;
};
} // namespace nenenib::application
