#pragma once

#include "NibrcLine.hpp"

#include <cstddef>
#include <vector>

namespace nenenib::core
{
// 行に分けた `.nibrc`（#2326）。bom は先頭の UTF-8 BOM のバイト数（0 か 3）。lines は全部の行で、
// 最後の改行の後ろの空の行は数えない。
struct NibrcText
{
    std::size_t bom;
    std::vector<NibrcLine> lines;
};
} // namespace nenenib::core
