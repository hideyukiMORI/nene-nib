#pragma once

#include <cstdint>

namespace nenenib::core
{
// `:sort` が行を比べる鍵の種類（#2435・Vim の ex_sort）。text は本文のバイト列（`i` で ASCII の
// 大小を畳む）、decimal は `n`（最初の 10 進数）、hexadecimal は `x`、octal は `o`、binary は
// `b`、floating は `f`（行の頭の浮動小数）。Vim は数の種類を 1 つしか受けない（2 つは E474）。
enum class ExSortKey : std::uint8_t
{
    text,
    decimal,
    hexadecimal,
    octal,
    binary,
    floating
};
} // namespace nenenib::core
