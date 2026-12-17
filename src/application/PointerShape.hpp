#pragma once

#include <cstdint>

namespace nenenib::application
{
// ドラッグが伸ばす選択の形（#2188・FR-003）。押したときの Alt を ui が覚えて、ドラッグの PointText
// に添える。block は Vim のモードの Alt+ドラッグで、NORMAL と INSERT からは矩形の VISUAL
// （`Ctrl-v`）を始める。通常モードはまだ矩形の選択を持たないので characters と同じに扱う（#2156）。
enum class PointerShape : std::uint8_t
{
    characters,
    block
};
} // namespace nenenib::application
