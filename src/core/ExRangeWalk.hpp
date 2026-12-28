#pragma once

#include "ExRange.hpp"

namespace nenenib::core
{
// 断られた Ex の行の範囲（ADR 0168 の追補・#2343）。Vim は命令の名前と引数を調べる前に範囲を歩く
// ので、断られた行でも `;` のカーソル・直前の検索・検索の履歴は残り、歩けなければその報せが先に
// 出る（vim_range_walked）。検索と `;` を含む範囲（ex_range_walks）だけを運ぶ。
struct ExRangeWalk
{
    ExRange range;
};
} // namespace nenenib::core
