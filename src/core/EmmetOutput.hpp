#pragma once

#include "EmmetRequest.hpp"

#include <cstddef>
#include <limits>
#include <string>

namespace nenenib::core
{
// 出力を書いている途中の値（ADR 0201 の決定 3）。上流の emmet の出力の流れ（output stream と walk
// state）と同じ欄で、level は今の字下げの段、field は次の跳び先の番号の起点（上流の state.field）。
// 跳び先は番号が最も小さい物（同じ番号なら先に書いた物）を jump_* に残す。EmmetRender.cpp だけが
// 使う。
struct EmmetOutput
{
    EmmetRequest request;
    std::string text;
    std::ptrdiff_t level = 0;
    std::size_t field = 1;
    std::size_t jump_index = std::numeric_limits<std::size_t>::max();
    std::size_t jump_begin = 0;
    std::size_t jump_end = 0;
};
} // namespace nenenib::core
