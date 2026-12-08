#pragma once

#include <cstdint>

namespace nenenib::core
{
// `:tabmove` の引数の形（#2191・Vim 9.1 の `:help :tabmove`）。after は `:tabmove N`（N 番目の
// タブの後ろ・0 は先頭）、right は `+N`、left は `-N`、last は引数なしと `$`。値が増えたら
// tab_moved_to の switch が落ちる（CPP-002）。
enum class ExTabMoveBy : std::uint8_t
{
    after,
    right,
    left,
    last
};
} // namespace nenenib::core
