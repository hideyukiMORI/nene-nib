#pragma once

#include "IdleGlyph.hpp"
#include "IdleNib.hpp"
#include "IdleStroke.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace nenenib::core
{
// 演出の 1 frame の「描く物の列」（ADR 0203 の決定 4）。veil は起動画面に掛ける本文の地の色の
// 薄さ（0〜255・決定 6）。描く順は veil → strokes → glyphs → nib。公開 aggregate（CPP-003）。
struct IdlePlayScene
{
    std::vector<IdleGlyph> glyphs;
    std::vector<IdleStroke> strokes;
    std::optional<IdleNib> nib;
    std::uint8_t veil = 0;
};
} // namespace nenenib::core
