#pragma once

#include <cstddef>

namespace nenenib::core
{
// Ctrl-r。履歴の端では何も起きない（ARC-010）。count はやり直す単位の数で、残りより多ければ端で
// 止まる（VimUndo と同じ）。
struct VimRedo
{
    std::size_t count = 1;
};
} // namespace nenenib::core
