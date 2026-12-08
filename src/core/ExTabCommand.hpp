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
// 範囲を取らない命令は ex_tab_takes_no_range が no_range_allowed にする）。答えは ExResult.tab。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
tab_command(std::string_view text);

// 命令 text の名前（先頭の英字の列）が Vim で範囲を取らないタブ・バッファの命令か（`:tabfirst`
// `:tablast` `:bfirst` `:blast` `:enew` とその別名・Vim の E481）。
[[nodiscard]] bool ex_tab_takes_no_range(std::string_view text) noexcept;
} // namespace nenenib::core
