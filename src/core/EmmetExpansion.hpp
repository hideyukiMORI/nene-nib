#pragma once

#include <cstddef>
#include <string>

namespace nenenib::core
{
// 展開した本文と最初の跳び先（ADR 0201 の決定 5）。跳び先は text の中のバイトの区間 [jump_begin,
// jump_end) で、空の属性の値・空の要素の中は空の区間、雛形の仮の値（`input` の `text`）はその文字の
// 区間。跳び先の無い展開（`br`）は text の終わりの空の区間。
struct EmmetExpansion
{
    std::string text;
    std::size_t jump_begin;
    std::size_t jump_end;
};
} // namespace nenenib::core
