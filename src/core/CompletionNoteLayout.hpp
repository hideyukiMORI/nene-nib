#pragma once

#include "LayoutRect.hpp"

#include <cstdint>

namespace nenenib::core
{
// 補完の面の説明の欄の置き場（#2337・D176 の (1)）。area は欄が取れる一番大きい矩形（クライアント
// 座標の物理画素）、beside は面の右に置いたこと（偽は面のキャレットと反対の側・下）、upward は欄を
// area の下の辺に揃えて上へ伸ばすこと（面がキャレットの上にあるとき・キャレットの行へ伸ばさない）。
// 中身の高さに合わせた欄の矩形は completion_note_panel が area から引く。
struct CompletionNoteLayout
{
    LayoutRect area;
    bool beside;
    bool upward;
    std::uint32_t dpi;
};
} // namespace nenenib::core
