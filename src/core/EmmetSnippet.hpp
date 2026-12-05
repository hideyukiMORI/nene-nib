#pragma once

#include <string_view>

namespace nenenib::core
{
// 別名の表の 1 行（ADR 0201 の決定 2）。name は省略記法の要素の名前（`a`・`link:css`・`!`）、
// abbreviation はそれが広がる省略記法（`a[href]`・`img[src alt]/`）で、同じ読みの関数で読む。
struct EmmetSnippet
{
    std::string_view name;
    std::string_view abbreviation;
};
} // namespace nenenib::core
