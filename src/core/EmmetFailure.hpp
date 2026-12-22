#pragma once

#include <cstdint>

namespace nenenib::core
{
// 省略記法を展開できなかった理由（ADR 0201 の決定 1・ARC-010）。unreadable は記法として読めない
// 列（閉じない `)`・回数の後の名前の無い `*`・段 1 に無い記法 `[disabled.]` など）、too_large は
// 省略記法・展開した要素の数・木の深さ・番号の始まり・展開した本文の大きさが上限
// （emmet_abbreviation_limit・emmet_node_limit・emmet_depth_limit・emmet_number_limit・
// emmet_output_limit）を越えた列。
enum class EmmetFailure : std::uint8_t
{
    unreadable,
    too_large
};
} // namespace nenenib::core
