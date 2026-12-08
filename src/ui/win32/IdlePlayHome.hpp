#pragma once

#include "IdlePoint.hpp"
#include "LayoutRect.hpp"

#include <cmath>
#include <cstdint>

namespace nenenib::ui::win32
{
// 起動画面の 1 行の home（ADR 0203 の決定 6 と 2026-12-07 の追補 5・段 3）。起動画面の配置
// （core::start_screen_layout の物理画素の欄 area）の左端と縦の中ほどを、本文の欄 content の左上を
// 原点にした升の固定小数（1/256 升）へ割る。縦は行の高さ line_height の 1
// 行を欄の上下の中央に置いた 上端（題の欄は 1.5 行の高さ）。升の幅か行の高さが 0
// 以下なら原点。格子の外の値もそのまま返す（外の 行は C の絵が描かない）。窓の大きさと DPI
// が替われば配置と升が替わり、毎 frame 作り直す。
[[nodiscard]] inline core::IdlePoint idle_play_home(const core::LayoutRect &area,
                                                    const core::LayoutRect &content,
                                                    float cell_width,
                                                    std::int32_t line_height) noexcept
{
    constexpr float unit = 256.0F;
    if (cell_width <= 0.0F || line_height <= 0)
    {
        return {};
    }
    const float x = static_cast<float>(area.left - content.left) / cell_width;
    const float top = static_cast<float>(area.top - content.top) +
                      (static_cast<float>((area.bottom - area.top) - line_height) / 2.0F);
    const float y = top / static_cast<float>(line_height);
    return core::IdlePoint{static_cast<std::int32_t>(std::floor(x * unit)),
                           static_cast<std::int32_t>(std::floor(y * unit))};
}
} // namespace nenenib::ui::win32
