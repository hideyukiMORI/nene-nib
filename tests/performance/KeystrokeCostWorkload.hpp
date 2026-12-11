#pragma once

#include <cstdint>

namespace nenenib::tests::performance
{
// 1 打鍵の道の確保の回数と確保した byte 数の和を数える 6 つの道（#2276）。暖機の後の
// counted_keys 打鍵の合計を数え、KeystrokeAllocationBudgets.hpp の上限と比べる。
// ordinary_empty: 通常モードで空の文書に 1 字。ordinary_middle: 通常モードで 1,000 行の文書の
// 500 行目に 1 字。vim_insert_middle: 同じ所で Vim の INSERT の 1 字。language_diagnostics:
// 言語サーバーの替え玉が動き、診断が 100 件出ている C++ の文書の同じ所に 1 字。
// split_other_document: 2 枠で、もう 1 つの枠が別の文書を見ている時の 1 字。frame_after_key:
// ordinary_middle の 1 字の後の frame() 1 回（打鍵は数えない）。
enum class KeystrokeCostWorkload : std::uint8_t
{
    ordinary_empty,
    ordinary_middle,
    vim_insert_middle,
    language_diagnostics,
    split_other_document,
    frame_after_key
};
} // namespace nenenib::tests::performance
