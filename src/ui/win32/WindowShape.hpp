#pragma once

#include "BodyLayout.hpp"
#include "ExplorerLayout.hpp"
#include "MinimapLayout.hpp"
#include "OperationGuideLayout.hpp"
#include "PaneLayouts.hpp"
#include "StatusBarLayout.hpp"
#include "TitleBarLayout.hpp"

#include <cstdint>

namespace nenenib::ui::win32
{
// 1 回の描き直しの窓の配置（描く先の大きさ width × height の物理画素から core の純関数が作る値の
// 組）。renderer が frame ごとに 1 回作り、窓の全部を描く道と、窓の絵の写しの上に演出を重ねる道
// （ADR 0203 の 2026-12-09 の追補・#2205）が同じ値を読む。body は操作中の枠。
struct WindowShape
{
    std::int32_t width;
    std::int32_t height;
    core::TitleBarLayout title;
    core::StatusBarLayout status;
    core::ExplorerLayout explorer;
    core::MinimapLayout minimap;
    core::PaneLayouts panes;
    core::BodyLayout body;
    core::OperationGuideLayout guide;
};
} // namespace nenenib::ui::win32
