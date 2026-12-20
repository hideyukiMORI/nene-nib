#pragma once

#include <cstdint>

namespace nenenib::core
{
// INSERT の中の移動（VimMoveTo）が undo の単位を切るか（#2128 の段 1）。sealed は矢印・Home・End・
// `<C-g>u` で、controller が履歴の単位を閉じる。kept は `<C-g>U` の直後の同じ行の中の `<Left>`
// `<Right>`（Vim の i_CTRL-G_U・dont_sync_undo）で、INSERT を切らない。INSERT の外の移動は値に
// 依らず切らない。
enum class VimMoveUndo : std::uint8_t
{
    sealed,
    kept
};
} // namespace nenenib::core
