#pragma once

#include "Palette.hpp"

#include <d2d1.h>

#include <cstdint>

namespace nenenib::ui::win32
{
// 操作中の枠の印を描く先（ADR 0148 の 2026-12-10 の追補・#2233）。target と brush は製品では
// Direct2D の描画先、tests/ui は WIC の bitmap の描画先。dpi は線の太さを物理画素に丸めるため。
// 色は palette のトークン（accent と background）だけ（ADR 0008）。
struct PaneEmphasisCanvas
{
    ID2D1RenderTarget *target = nullptr;
    ID2D1SolidColorBrush *brush = nullptr;
    core::Palette palette{};
    std::uint32_t dpi = 0;
};
} // namespace nenenib::ui::win32
