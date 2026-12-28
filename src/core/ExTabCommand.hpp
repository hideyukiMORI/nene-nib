#pragma once

#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// タブとバッファの Ex（ADR 0057 の決定 4 と #2191 の追補）。`:tabn[ext]` `:tabp[revious]`
// `:tabN[ext]` `:tabnew` `:tabe[dit]` `:tabc[lose]` `:tabs` `:tabfir[st]` `:tabr[ewind]`
// `:tabl[ast]` `:tabo[nly]` `:tabm[ove]` と、タブに写すバッファの `:bn[ext]` `:bp[revious]`
// `:bN[ext]` `:bf[irst]` `:br[ewind]` `:bl[ast]` `:bd[elete]` `:ene[w]`。名前が当たらなければ値なし
// （ほかの命令として扱う）。範囲は evaluate_ex が先に外す（範囲の付いた形は unsupported_argument、
// 範囲を取らない命令は ex_address_kind の表で no_range_allowed）。答えは ExResult.tab。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
tab_command(std::string_view text);
} // namespace nenenib::core
