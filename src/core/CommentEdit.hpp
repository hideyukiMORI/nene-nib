#pragma once

#include <cstddef>
#include <string>

namespace nenenib::core
{
// 行コメントの切り替えの 1 つの編集（ADR 0165 の追補 A2）。対象の行の中の line 番目（0
// 始まり）の行の バイト区間 [begin, end) を text
// で置き換える。付けるのは空の区間への挿入、外すのは空の text。
struct CommentEdit
{
    std::size_t line;
    std::size_t begin;
    std::size_t end;
    std::string text;
};
} // namespace nenenib::core
