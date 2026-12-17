#pragma once

#include "InputText.hpp"

#include <cstddef>

namespace nenenib::core
{
// `.nibrc` の大きさの上限（ADR 0206・#2326）。超えたら全体を読まずに 1 つの誤りにする。行の数の
// 上限は置かない（この上限で抑える）。1 行の上限は `:` の入力行と同じ input_line_limit で、Ex の
// 評価が too_long で断る（ここに別の数を持たない）。
inline constexpr std::size_t nibrc_byte_limit = std::size_t{64} * 1024U;
inline constexpr std::size_t nibrc_line_limit = input_line_limit;
} // namespace nenenib::core
