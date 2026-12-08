#pragma once

#include <cstdint>

namespace nenenib::core
{
// 'whichwrap' の旗が名指す鍵の閉じた一覧（#2213・Vim の `:help 'whichwrap'` の表）。旗の字は
// VimWhichWrap.hpp の表の 1 か所が持つ。NORMAL と VISUAL の `<BS>`（b）・`<Space>`（s）・`h`・`l`・
// `<Left>`（<）・`<Right>`（>）・`~`、INSERT の `<Left>`（[）・`<Right>`（]）。
enum class VimWrapKey : std::uint8_t
{
    backspace,
    space,
    h,
    l,
    arrow_left,
    arrow_right,
    tilde,
    insert_left,
    insert_right
};
} // namespace nenenib::core
