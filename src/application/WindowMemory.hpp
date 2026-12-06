#pragma once

#include "WindowPlacement.hpp"

#include <optional>

namespace nenenib::application
{
// window.v1 の中身（ADR 0199 の決定 2・3）。restore は「窓の位置と大きさを覚えるか」の選択
// （既定は覚える・`:set restorewindow`）、placement は最後に閉じた窓の記録（未記録なら空）。
// restore が偽でも記録は消さずに残す（使わないだけ）。
struct WindowMemory
{
    bool restore = true;
    std::optional<core::WindowPlacement> placement = std::nullopt;
};

[[nodiscard]] constexpr bool operator==(const WindowMemory &left,
                                        const WindowMemory &right) noexcept
{
    return left.restore == right.restore && left.placement == right.placement;
}
} // namespace nenenib::application
