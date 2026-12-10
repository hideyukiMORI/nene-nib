#pragma once

#include "PaneGutters.hpp"
#include "SplitLayout.hpp"
#include "SplitShare.hpp"

namespace nenenib::core
{
// 本文の枠の配置と境界の位置を 1 つに畳んだ値（ADR 0148 の 2026-11-22 の追補・#1941）。
// pane_layouts の引数（tidy の引数 4 つの上限に収める）。layout が none なら share は読まない。
// gutters は枠ごとの行番号の欄の桁（#1936）で、窓の当たり・行数と描画が同じ値で欄の幅を決める。
// どの欄も単独で妥当な値なので公開 aggregate（CPP-003）。
struct PaneSplit
{
    SplitLayout layout = SplitLayout::none;
    SplitShare share{};
    PaneGutters gutters{};
};

[[nodiscard]] constexpr bool operator==(const PaneSplit &left, const PaneSplit &right) noexcept
{
    return left.layout == right.layout && left.share == right.share &&
           left.gutters == right.gutters;
}
} // namespace nenenib::core
