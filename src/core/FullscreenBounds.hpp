#pragma once

#include "LayoutRect.hpp"

namespace nenenib::core
{
// 全画面表示の窓の矩形（#2234・ADR 0199 の 2026-12-10 の追補の決定 3）。入力は窓の居るモニターの
// 矩形（rcMonitor・作業領域ではなく物理の端・物理画素）、答えは窓の矩形。OS の全画面の扱い
// （タスクバーが隠れる）に乗るため、窓の矩形はモニターの矩形とちょうど同じにする（内へも外へも
// 寄せない）。入る・DPI の変更・画面の構成の変更・ほかのモニターへ移された後の合わせ直しが、この
// 1 本を読む（ARC-001）。ui は Win32 を呼ぶだけで、矩形を自分で作らない。
[[nodiscard]] constexpr LayoutRect fullscreen_bounds(const LayoutRect &monitor) noexcept
{
    return LayoutRect{monitor.left, monitor.top, monitor.right, monitor.bottom};
}
} // namespace nenenib::core
