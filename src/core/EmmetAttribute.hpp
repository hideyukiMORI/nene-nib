#pragma once

#include <optional>
#include <string>

namespace nenenib::core
{
// 省略記法の要素の 1 つの属性（ADR 0201 の決定 2）。`#id` は名前 id、`.class` は名前 class の属性
// で、書いた順に並ぶ。value の値なしは「値を書いていない」（`[title]`・`.` だけ）で、出力では跳び先
// になる（真偽の属性は名前を値にする）。値の中の `${N}` `${N:仮の値}` は跳び先の印。expression は
// 値を `{式}` で書いた（`[href={url}]`・jsx の `.{a}`・上流の valueType `expression`・出力は引用符
// の代わりに `{ }`）、multiple は jsx の `..a` `##a` のように印を続けて書いた（上流の multiple・
// jsx の出力は `styleName` と `{ }`）。quoted は値を引用符で書いた（`[title="a"]`）。
// boolean は名前の終わりに `.` を付けた真偽の属性（`[disabled.]`・値が無ければ名前を値にする）。
// implied は名前の頭に `!` を付けた属性（`[!title]`・値を書いた物だけを出力する）。
// 名前が空の属性は `[]` と `["a"]` で、出力しないが、`{文字}` を要素（`<div>`）にする。
struct EmmetAttribute
{
    std::string name;
    std::optional<std::string> value;
    bool expression = false;
    bool multiple = false;
    bool quoted = false;
    bool boolean = false;
    bool implied = false;
};
} // namespace nenenib::core
