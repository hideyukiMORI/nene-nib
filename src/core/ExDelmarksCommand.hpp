#pragma once

#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// `:delm[arks] {字・範囲}` と `:delmarks!`（#1932・ADR 0197 の決定 5・Vim 9.1 の ex_delmarks）。
// 名前が当たらなければ値なし（ほかの命令として扱う）。引数が無ければ E471、`!` と引数の両方は
// E474。字は左から読み、a〜z・`.`・`^` は消す要求に置き、Nib が持たないマーク（A〜Z・0〜9・`"`
// `[` `]`）は Vim が受けるので何もせずに受ける。範囲の両端の種類が違う・逆・端が無い・ほかの字は
// E475 で止まり、そこまでの字は消す（ExDelmarksRequest::refused）。前の選択の `<` `>` は Nib が端を
// 片方ずつ持たないので、命令の全体を unsupported_argument で断る。答えは ExResult.delmarks。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
delmarks_command(std::string_view text);
} // namespace nenenib::core
