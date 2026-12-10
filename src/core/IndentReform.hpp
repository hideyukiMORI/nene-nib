#pragma once

#include "IndentForm.hpp"

#include <cstddef>

namespace nenenib::core
{
// F1 の操作の字下げの作り直しの行き先（#2231）。form が tabs のとき、桁を shift_columns（字下げの
// 幅・Vim の shiftwidth の 0 は 8 に読み替えた値）で割った段の数の Tab と余りの空白にする。spaces
// は shift_columns を読まない。
struct IndentReform
{
    IndentForm form;
    std::size_t shift_columns;
};
} // namespace nenenib::core
