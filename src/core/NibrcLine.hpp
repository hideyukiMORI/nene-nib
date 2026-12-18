#pragma once

#include "NibrcLineKind.hpp"

#include <cstddef>

namespace nenenib::core
{
// `.nibrc` の 1 行の位置（#2326）。どれもファイルの先頭（BOM を含む）からのバイトの位置。
// begin は行の頭、command は行の頭の空白と `:` を落とした中身の頭、end は改行の前、next は次の行の
// 頭（改行の後・最後の行で改行が無ければ end と同じ）。number は 1 から数える行の番号。
struct NibrcLine
{
    std::size_t number;
    std::size_t begin;
    std::size_t command;
    std::size_t end;
    std::size_t next;
    NibrcLineKind kind;
};
} // namespace nenenib::core
