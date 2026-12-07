#pragma once

#include <cstdint>

namespace nenenib::core::detail
{
// 'whichwrap' の値を変える書き方（Vim の stropt_get_newval の OP_NONE / OP_ADDING / OP_REMOVING /
// OP_PREPENDING・#2213）。読むのは ExWhichWrapOption.cpp の `switch` の 1 か所。
enum class WhichWrapOperation : std::uint8_t
{
    assign,
    add,
    remove,
    prepend,
};
} // namespace nenenib::core::detail
