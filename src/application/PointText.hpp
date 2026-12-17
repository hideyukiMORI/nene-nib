#pragma once

#include "PointerClicks.hpp"
#include "PointerShape.hpp"
#include "SelectionAnchoring.hpp"

#include <cstdint>

namespace nenenib::application
{
// 本文の左上からの横位置と画面行。文書位置への変換はapplicationの共通経路。clicks は続けて押した
// 回数で、押しの 2 回目と 3 回目は anchoring を読まずに語と行を選ぶ（#1250）。Vim
// のモードのドラッグは anchoring が extend で、clicks は押しの回数（2
// 回目の後は語の単位で伸ばす）、shape は押したときの Alt（矩形・#2188）。
struct PointText
{
    float x;
    std::int64_t row;
    core::SelectionAnchoring anchoring;
    PointerClicks clicks;
    PointerShape shape = PointerShape::characters;
};
} // namespace nenenib::application
