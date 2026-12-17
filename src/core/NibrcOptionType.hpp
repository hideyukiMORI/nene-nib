#pragma once

#include <cstdint>

namespace nenenib::core
{
// `.nibrc` が見る option の値の型（#2326・ADR 0206 の決定 4 の追補 A）。今の値から動かす書き方を
// 誤りにするかは型ごとに nibrc_moves_value の網羅の switch が決める（新しい型を足したら落ちる）。
enum class NibrcOptionType : std::uint8_t
{
    // 真偽（`no{name}` が通る）。`!` `inv` は起動のたびに反転するので誤り。
    flag,
    // 数。`+=` `-=` `^=` は起動のたびに動くので誤り。
    number,
    // 字の並び（'whichwrap' 'clipboard'）。`+=` `-=` `^=` は 2 回あてても同じなので許す。
    list,
    // ほかの値（名前の選択・字体・パス）。動かす書き方を評価が持たない。
    text
};
} // namespace nenenib::core
