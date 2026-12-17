#pragma once

#include <cstdint>

namespace nenenib::core
{
// `:set` の 1 つの引数の書き方（#2326）。assigned は値を決める形（`name` `noname` `name=v`
// `name&`）、 operated は `+=` `-=` `^=`、toggled は `!` と `inv`。
enum class NibrcArgumentForm : std::uint8_t
{
    assigned,
    operated,
    toggled
};
} // namespace nenenib::core
