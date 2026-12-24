#pragma once

#include <cstdint>

namespace nenenib::core
{
// 検索の足し（Vim の search-offset・#2469）の数え始め。
enum class VimSearchOffsetKind : std::uint8_t
{
    // `/foo/+1` `/foo/3`（当たりの行に足して行の頭へ・行単位）
    line,
    // `/foo/s+1` `/foo/b-1`（当たりの始まりから文字で数える）
    begin,
    // `/foo/e` `/foo/e+1`（当たりの最後の文字から数える・オペレータの後ろでは inclusive）
    end
};
} // namespace nenenib::core
