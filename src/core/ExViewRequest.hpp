#pragma once

#include "ExViewVerb.hpp"

#include <string>

namespace nenenib::core
{
// 見るだけの命令の要求（#2193 の段 2）。names は `:reg {名前…}` `:di {名前…}` の名前の字の列
// （Vim の ex_display と同じく字の集合として読む・空は全部）。ほかの命令では空。公開 aggregate
// （CPP-003）。
struct ExViewRequest
{
    ExViewVerb verb;
    std::string names;
};
} // namespace nenenib::core
