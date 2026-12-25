#pragma once

#include "VimSearchOffsetKind.hpp"

#include <cstdint>

namespace nenenib::core
{
// 検索の足し 1 つ（Vim の spats[0].off・#2084 #2469）。直前の検索が覚え、`n` `N` と空のパターンの
// 検索が使い直す。どの値も単独で妥当な公開 aggregate で、比較は非メンバー（CPP-003）。
struct VimSearchOffset
{
    VimSearchOffsetKind kind;
    std::int64_t amount;
};

[[nodiscard]] constexpr bool operator==(const VimSearchOffset &left,
                                        const VimSearchOffset &right) noexcept
{
    return left.kind == right.kind && left.amount == right.amount;
}
} // namespace nenenib::core
