#pragma once

#include <cstddef>

namespace nenenib::core
{
// 読んだ字の終わりが開きタグの中のとき、そのタグ（#2128 の段 2・ADR 0209 の決定 2）。head は最後の
// タグの頭の `<` の位置、quoted は終わりが属性の値の引用符の中か。
struct MarkupOpenTag
{
    std::size_t head = 0;
    bool quoted = false;
};
} // namespace nenenib::core
