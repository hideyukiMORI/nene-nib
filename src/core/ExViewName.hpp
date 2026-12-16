#pragma once

#include "ExViewVerb.hpp"

#include <cstddef>
#include <string_view>

namespace nenenib::core
{
// 状態を見るだけの命令の表の 1 行（#2193 の段 2・ExViewCommand.cpp）。命令の名前と最短の省略
// （Vim 9.1 の ex_cmds.h の `:reg` `:di` `:ju` `:changes` `:mes` `:f` `:as` `:pw`）と、名前の後ろに
// 名前の字の列を取るか（`:reg` `:di`）。
struct ExViewName
{
    std::string_view name;
    std::size_t shortest;
    ExViewVerb verb;
    bool takes_names;
};
} // namespace nenenib::core
