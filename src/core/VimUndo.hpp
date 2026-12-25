#pragma once

#include <cstddef>

namespace nenenib::core
{
// u。履歴の端では何も起きない（ARC-010）。戻す中身は EditHistory が持つ。count は戻す単位の数で、
// 履歴より多ければ端で止まる（Vim の u_doit・ADR 0181 の追補）。
struct VimUndo
{
    std::size_t count = 1;
};
} // namespace nenenib::core
