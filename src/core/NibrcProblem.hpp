#pragma once

#include "NibrcProblemKind.hpp"

#include <cstddef>
#include <string>

namespace nenenib::core
{
// `.nibrc` の 1 行の問題（ADR 0206 の決定 6・#2326）。kind が閉じた選択肢で、ほかの欄は kind が
// 使うものだけを持つ（使わない欄は空か 0）。name は打った名前か引数、candidate は近い名前（無ければ
// 空）、limit は上限の数、line は関わる別の行の番号、value は Nib の値。
struct NibrcProblem
{
    NibrcProblemKind kind;
    std::string name = {};
    std::string candidate = {};
    std::size_t limit = 0;
    std::size_t line = 0;
    // Nib の値（fixed_option の `8` `on`）。
    std::string value = {};
};
} // namespace nenenib::core
