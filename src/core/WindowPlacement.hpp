#pragma once

#include <cstdint>

namespace nenenib::core
{
// 閉じたときの窓の通常時の位置と大きさ（ADR 0199 の決定 2）。x / y は画面座標の左上、width /
// height は物理画素、dpi は記録したときの窓の DPI。96 DPI 単位に直さない（丸めで 1 px ずれる・
// Folio の実測）。各欄は互いに独立して妥当なので公開 aggregate（ADR 0007）。
struct WindowPlacement
{
    std::int32_t x;
    std::int32_t y;
    std::int32_t width;
    std::int32_t height;
    std::uint32_t dpi;
    bool maximized;
};

[[nodiscard]] constexpr bool operator==(const WindowPlacement &left,
                                        const WindowPlacement &right) noexcept
{
    return left.x == right.x && left.y == right.y && left.width == right.width &&
           left.height == right.height && left.dpi == right.dpi &&
           left.maximized == right.maximized;
}
} // namespace nenenib::core
