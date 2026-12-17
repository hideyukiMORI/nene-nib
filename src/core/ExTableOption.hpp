#pragma once

#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace nenenib::core::detail
{
// 今までの `:set` の読みが知らなかった引数を名前の表 vim_option_table で読む（#2336・ADR 0207 の
// 決定 3・4）。表の fixed・inert・reserved・refused の行の名前（`no` `inv` の後ろも）なら答えか
// 失敗、ほか（表に無い名前と active の行）は値なし（呼び手が unknown_option のまま断る）。
// 書き方（`?` `!` `&` `<` `=` `:` `+=` `-=` `^=`・`no` `inv`）と値の型の検査は行の型から 1 本で
// 決め、inert は Vim の既定の値を答えて値を覚えない。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
ex_table_option(std::string_view argument);
} // namespace nenenib::core::detail
