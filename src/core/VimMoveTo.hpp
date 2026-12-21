#pragma once

#include "Offset.hpp"
#include "VimMoveUndo.hpp"

namespace nenenib::core
{
// キャレットを動かすだけの効果。選択は畳む（Vim には VISUAL まで選択が無い）。undo は INSERT の
// 中で単位を切るか（VimMoveUndo）で、切らないのは `<C-g>U` の後の左右の移動だけ（#2128 の段 1）。
struct VimMoveTo
{
    Offset caret;
    VimMoveUndo undo = VimMoveUndo::sealed;
};
} // namespace nenenib::core
