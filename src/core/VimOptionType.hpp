#pragma once

#include <cstdint>

namespace nenenib::core
{
// `:set` の option の値の型（#2336・ADR 0207 の決定 2）。Vim 9.1 の実物から eng/vim-options.py が
// 読む。`.nibrc` の「今の値から動かす書き方」の検査（nibrc_moves_value）と、効き目の無い option の
// 値の検査（ex_table_option）が同じ型を読む。
enum class VimOptionType : std::uint8_t
{
    // 真偽（`no{name}` `inv{name}` `{name}!` が通る）。
    flag,
    // 数。`+=` `-=` `^=` は今の値から計算する。
    number,
    // 形を Vim の中の読みが決める字（パス・式・書式）。値の中身は検査しない。
    text,
    // 閉じた値の 1 つ（`ambiwidth=single`）。
    choice,
    // 閉じた値の `,` 区切りの並び（`belloff=all,esc`）。
    list,
    // 閉じた字の並び（`shortmess=at`・`whichwrap=b,s` の `,` も読む）。
    letters
};
} // namespace nenenib::core
