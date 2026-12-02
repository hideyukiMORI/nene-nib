#pragma once

#include <array>
#include <optional>
#include <utility>

namespace nenenib::core
{
// 始まりの括弧と探す相手の 1 組（first が始まり）。
using BracketPair = std::pair<char, char>;

// 'matchpairs' の既定（開き, 閉じ）。この版は設定を持たない（ADR 0152 の限界）。`%`・matchparen
// （VimMatchingPair）と括弧の色分けの深さ（BracketDepth・ADR 0193 の決定 11）が読む表の 1 つ。
inline constexpr std::array<BracketPair, 3> match_pairs{{{'(', ')'}, {'[', ']'}, {'{', '}'}}};

// 括弧 → （始まり, 相手）。括弧でなければ nullopt。
[[nodiscard]] constexpr std::optional<BracketPair> bracket_of(char byte) noexcept
{
    for (const BracketPair pair : match_pairs)
    {
        if (pair.first == byte)
        {
            return pair;
        }
        if (pair.second == byte)
        {
            return BracketPair{pair.second, pair.first};
        }
    }
    return std::nullopt;
}

// 開きの括弧か。
[[nodiscard]] constexpr bool bracket_opens(char byte) noexcept
{
    for (const BracketPair pair : match_pairs)
    {
        if (pair.first == byte)
        {
            return true;
        }
    }
    return false;
}
} // namespace nenenib::core
