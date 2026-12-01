#pragma once

#include "ExResult.hpp"
#include "ExWindowState.hpp"

#include <optional>
#include <string_view>

// `:set` の option のうち、値を設定に載せずに窓の記憶に持つもの（'wrapscan'・#1561 と、字下げの
// 'shiftwidth' 'expandtab' 'shiftround'・#2088・ADR 0196 の段 1）。読むのは ExResult.cpp の `:set`
// の 読みだけ。
namespace nenenib::core::detail
{
// 長い名前の今の読みの形へ写した後の 1 つの引数（`wrapscan` `nowrapscan`・`shiftwidth=N`・
// `expandtab` `noexpandtab`・`shiftround` `noshiftround`）。値は答えの wrapscan か indent に置き、
// 保存しない。当たらなければ空。
[[nodiscard]] std::optional<ExResult> window_option(std::string_view option,
                                                    const ExWindowState &window);
} // namespace nenenib::core::detail
