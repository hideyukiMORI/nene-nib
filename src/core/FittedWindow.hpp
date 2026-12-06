#pragma once

#include "LayoutRect.hpp"

#include <cstdint>

namespace nenenib::core
{
// window_fit の「記録どおり」（ADR 0199 の決定 4）。bounds は通常時の窓の矩形で、大きさは dpi
// （検査に通った画面の DPI）に合わせてある。窓を作った後の実際の DPI が違えば、ui が大きさだけを
// 比で合わせ直す（決定 6）。maximized は最大化で見せるか。最大化の記録の大きさが収まらず帯の掛かる
// 画面で最大化するとき（2026-12-06 の追補）は、bounds
// はその画面の既定の矩形（default_window_bounds）。
struct FittedWindow
{
    LayoutRect bounds;
    std::uint32_t dpi;
    bool maximized;
};
} // namespace nenenib::core
