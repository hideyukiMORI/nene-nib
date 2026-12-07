#pragma once

#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"
#include "ExWindowState.hpp"

#include <expected>
#include <optional>
#include <string>
#include <string_view>

// `:set whichwrap`（短い名前 `ww`・#2213 の段 1）。値は設定に載せない窓の記憶（ADR 0196 の段 1 と
// 同じ置き場）で、読むのは ExResult.cpp の `:set` の読みだけ。形と誤りは Vim 9.1 の実測
// （`D:/NeNeNib/scripts/20261207/2213/p1.vim` `p2.vim`）に合わせる。
namespace nenenib::core::detail
{
// 'whichwrap' の値の書き方（Vim の stropt_get_newval）。operation は `=` `+` `-` `^`。value は
// `\` を外した後の値。`+=` `^=` はコンマで足し（`+=` は前の値の末尾のコンマを 1 つ畳む）、`-=` は
// コンマで区切った項目として一致した所を 1 つ消し、最後に重なった旗を消す（Vim の
// stropt_remove_dupflags・P_ONECOMMA の形）。字の検査はしない（呼び手が vim_which_wrap_illegal）。
[[nodiscard]] std::string which_wrap_text(std::string_view current, char operation,
                                          std::string_view value);
// 長い名前の今の読みの形へ写した後の 1 つの引数（`whichwrap` `whichwrap?` `whichwrap=…`
// `whichwrap+=…` `whichwrap-=…` `whichwrap^=…` `whichwrap&` `whichwrap&vim` `whichwrap&vi`
// `whichwrap<` と、Vim が断る `whichwrap!` `nowhichwrap` `invwhichwrap` など）。値は答えの
// whichwrap に置き、保存しない。'whichwrap' の形でなければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
which_wrap_option(std::string_view option, const ExWindowState &window);
} // namespace nenenib::core::detail
