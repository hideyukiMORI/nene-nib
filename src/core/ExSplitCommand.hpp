#pragma once

#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// 枠を分ける・閉じる Ex（ADR 0148 の #2191 の追補）。`:sp[lit] [file]` `:vs[plit] [file]` `:new
// [file]`
// `:vne[w] [file]` `:clo[se][!]`。名前が当たらなければ値なし（ほかの命令として扱う）。範囲の形
// （Vim では高さ・幅）は evaluate_ex が unsupported_argument にする。答えは ExResult.window と
// ExResult.window_path。`:on[ly]` は ExResult.cpp の window_command のまま。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
split_command(std::string_view text);
} // namespace nenenib::core
