#pragma once

#include <cstdint>

namespace nenenib::core
{
// 今日の既定の窓の大きさ（DIP・default_window_bounds が画面の DPI に合わせる）。
inline constexpr std::int32_t default_window_width_dips = 640;
inline constexpr std::int32_t default_window_height_dips = 360;

// window_fit の「初期値」（ADR 0199 の決定 4）。位置と大きさは今日の既定（作業領域の中央）で、
// maximized は記録が最大化だったか（通常時の位置が検査に通らなくても最大化は引き継ぐ）。
struct DefaultWindow
{
    bool maximized;
};
} // namespace nenenib::core
