#pragma once

#include <cstdint>

namespace nenenib::core
{
// 行をつなぐ所に入れる空白の決め方（#2367・施主決定 D178・Vim の do_join）。`gJ` と `:j!` は
// none、`J` と `:j` は 'joinspaces' の値で sentence（既定・文の終わりの `.` `?` `!` の後に 2 つ）か
// word（`:set nojoinspaces`・1 つ）。決めるのは detail::join_spacing の 1 か所。
enum class VimJoinSpacing : std::uint8_t
{
    // 何も落とさず、空白を入れない（`gJ` `:j!`）。
    none,
    // 次の行の先頭の空白を落とし、空白を 1 つ入れる（'nojoinspaces'）。
    word,
    // word に加えて、前の行が `.` `?` `!` で終わるならもう 1 つ入れる（'joinspaces'）。
    sentence
};
} // namespace nenenib::core
