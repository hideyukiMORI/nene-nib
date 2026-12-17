#pragma once

#include "VimOptionTreatment.hpp"

#include <cstddef>
#include <string>

namespace nenenib::core
{
// `:set` の引数のうち、受けたが効かない物（#2336・ADR 0207 の決定 4）。argument は `:set` の行の
// 引数の位置（0 から・ex_set_argument_ranges と同じ数え方）、name は長い名前、treatment は inert
// か reserved か fixed（Nib の値と違う値・値は表の Nib の値）。`.nibrc` の警告の元（Nibrc.cpp）。
struct ExUnapplied
{
    std::size_t argument;
    std::string name;
    VimOptionTreatment treatment;
    // 知らせの印の後ろの字（名前か、fixed は `laststatus=2`）。
    std::string shown = {};
};
} // namespace nenenib::core
