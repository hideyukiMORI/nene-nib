#pragma once

#include <cstdint>

namespace nenenib::core
{
// 省略記法を展開できなかった理由（ADR 0201 の決定 1・ARC-010）。unreadable は記法として読めない
// 列（閉じない `)`・回数の後の名前の無い `*` など）、too_large は省略記法か展開した要素の数が上限
// （emmet_abbreviation_limit・emmet_node_limit）を越えた列。
enum class EmmetFailure : std::uint8_t
{
    unreadable,
    too_large
};
} // namespace nenenib::core
