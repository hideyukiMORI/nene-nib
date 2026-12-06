#pragma once

#include <optional>
#include <string>

namespace nenenib::core
{
// 省略記法の要素の 1 つの属性（ADR 0201 の決定 2）。`#id` は名前 id、`.class` は名前 class の属性
// で、書いた順に並ぶ。value の値なしは「値を書いていない」（`[title]`・`.` だけ）で、出力では跳び先
// になる（真偽の属性は名前を値にする）。値の中の `${N}` `${N:仮の値}` は跳び先の印。
struct EmmetAttribute
{
    std::string name;
    std::optional<std::string> value;
};
} // namespace nenenib::core
