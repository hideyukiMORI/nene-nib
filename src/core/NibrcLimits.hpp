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
// 1 回の重ねで持つ問題の上限（#2326）。超えた分は数だけ数え（NibrcOverlay.dropped）、正しい行は
// 上限の後も全部重ねる。誤りだらけの大きなファイルで候補を探す費用を抑える。
inline constexpr std::size_t nibrc_issue_limit = 100;
} // namespace nenenib::core
