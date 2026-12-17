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
// 失敗、表に無い名前は値なし（呼び手が unknown_option のまま断る）。active の行は今までの道が
// 読まなかった形だけが来て、Vim の値を置く形は効き目の無い物、ほかは unsupported_argument。
// 空の引数（`set` だけ）と `all` `all&` `termcap` は一覧で、まだ無い物として知らせて受ける。
// 書き方（`?` `!` `&` `<` `=` `:` `+=` `-=` `^=`・`no` `inv`）と値の型の検査は行の型から 1 本で
// 決め、inert は Vim の既定の値を答えて値を覚えない。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
ex_table_option(std::string_view argument);

// 受けたが効かない引数の知らせの印（`No effect in Nib: ` `Not supported yet: ` `Nib always has
// `）。 並べた行は種類ごとに印を 1 回だけ置いて名前を「, 」で並べる（#2336 のレビュー 7）。
[[nodiscard]] std::string_view ex_unapplied_prefix(VimOptionTreatment treatment) noexcept;
} // namespace nenenib::core::detail
