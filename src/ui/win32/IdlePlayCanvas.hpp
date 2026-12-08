#pragma once

#include "LayoutRect.hpp"
#include "Palette.hpp"

#include <d2d1.h>

namespace nenenib::ui::win32
{
// 起動画面の遊びの演出を描く先（ADR 0203 の決定 4・6）。target と brush は製品では Direct2D の描画
// 先、tests/ui は WIC の bitmap の描画先。band は薄さを掛けて切る本文の帯、origin は格子の左上
// （物理画素）、cell_width と cell_height は 1 升の大きさ（物理画素）、stroke
// は線の太さ（物理画素）、 nib_height はペン先の高さ（物理画素）。色は palette のトークンだけ（ADR
// 0008）。
struct IdlePlayCanvas
{
    ID2D1RenderTarget *target = nullptr;
    ID2D1SolidColorBrush *brush = nullptr;
    core::LayoutRect band{};
    D2D1_POINT_2F origin{};
    float cell_width = 0.0F;
    float cell_height = 0.0F;
    float stroke = 0.0F;
    float nib_height = 0.0F;
    core::Palette palette{};
};
} // namespace nenenib::ui::win32
