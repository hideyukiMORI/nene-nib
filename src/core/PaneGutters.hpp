#pragma once

#include "GutterDigits.hpp"

#include <cstdint>

namespace nenenib::core
{
// 枠ごとの行番号の欄の桁（gutter_digits・#1936）。位置の順で、first は左か上の枠、second は右か
// 下の枠（PaneLayouts と同じ）。1 枠では second を読まない。既定は 6 桁で、今までの幅。どの欄も
// 単独で妥当な値なので公開 aggregate（CPP-003）。
struct PaneGutters
{
    std::uint8_t first = gutter_base_digits;
    std::uint8_t second = gutter_base_digits;
};

[[nodiscard]] constexpr bool operator==(const PaneGutters &left, const PaneGutters &right) noexcept
{
    return left.first == right.first && left.second == right.second;
}
} // namespace nenenib::core
