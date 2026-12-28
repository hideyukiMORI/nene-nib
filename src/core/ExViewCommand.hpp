#pragma once

#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// 状態を見るだけの Ex（#2193 の段 2・ADR 0197 の 2026-12-16 の追補）。`:reg[isters] {名前…}`
// `:di[splay] {名前…}`・`:ju[mps]`・`:changes`・`:mes[sages]` と `:mes[sages] clear`・
// `:f[ile]`・`:as[cii]`・`:pw[d]`。名前が当たらなければ値なし（ほかの命令として扱う）。`!` は
// E477、`:reg` `:di` のほかの命令の引数は E488（`:f {名前}`
// の改名は作らない）。範囲を取らない命令は 呼び出し元が ex_address_kind の表で E481 にする。答えは
// ExResult.view。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
view_command(std::string_view text);
} // namespace nenenib::core
