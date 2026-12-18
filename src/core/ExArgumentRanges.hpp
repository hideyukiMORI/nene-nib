#pragma once

#include "OffsetRange.hpp"

#include <optional>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// 行の中の引数の範囲（`.nibrc` の検査と書き直し・#2326）。区切りは Ex の評価（ExResult.cpp）と
// 同じ関数で、ここで字句を作り直さない（ARC-001）。範囲は text の先頭からのバイトの位置。
//
// `:set` 系（`set` `se` `setlocal` `setglobal` の省略の形も）の行の引数の列。範囲の付いた行・
// `:set` 系でない行は値なし。引数の無い `:set` は空の列。
[[nodiscard]] std::optional<std::vector<OffsetRange>> ex_set_argument_ranges(std::string_view text);
// `:colorscheme` の行の引数（前後の空白を除く）。`:colorscheme` の行でなければ値なし。
[[nodiscard]] std::optional<OffsetRange> ex_colorscheme_argument_range(std::string_view text);
} // namespace nenenib::core
