#pragma once

#include "LayoutRect.hpp"

#include <cstdint>

namespace nenenib::core
{
// 画面 1 つの作業領域（タスクバーを除いた矩形・物理画素の画面座標）とその DPI（ADR 0199 の
// 決定 4・5）。ui が EnumDisplayMonitors から作って window_fit へ渡す。
struct ScreenArea
{
    LayoutRect work;
    std::uint32_t dpi;
};
} // namespace nenenib::core
