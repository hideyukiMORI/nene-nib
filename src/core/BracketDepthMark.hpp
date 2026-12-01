#pragma once

#include "Column.hpp"

#include <cstddef>

namespace nenenib::core
{
// 括弧の色分けの 1 字（ADR 0193 の決定 11・#2093）。column は ColorSpan と同じ本文の
// 桁（code point の序数・行頭が Column{1}）、depth は虹の色の段（開きは開く前の深さ、
// 閉じは閉じた後の深さ・0 から）。renderer は rainbow_colors の
// `depth mod 取れた数` の色で塗る。公開 aggregate（CPP-003）。
struct BracketDepthMark
{
    Column column;
    std::size_t depth;
};

[[nodiscard]] constexpr bool operator==(const BracketDepthMark &left,
                                        const BracketDepthMark &right) noexcept
{
    return left.column == right.column && left.depth == right.depth;
}
} // namespace nenenib::core
