#pragma once

#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"
#include "ExWindowState.hpp"
#include "VimIndent.hpp"

#include <expected>
#include <optional>
#include <string>
#include <string_view>

// `:set` の option のうち、答えの settings の欄に載せないもの（保存しない窓の記憶の
// 'wrapscan'・#1561 と、答えの indent の欄で返して controller が settings.v8 に保存する字下げの
// 'shiftwidth' 'expandtab' 'shiftround' 'smartindent' 'softtabstop'・#2088・ADR 0196）。読むのは
// ExResult.cpp の
// `:set` の読みだけ。
namespace nenenib::core::detail
{
// 長い名前の今の読みの形へ写した後の 1 つの引数（`wrapscan` `nowrapscan`・`shiftwidth=N`・
// `expandtab` `noexpandtab`・`shiftround` `noshiftround`）。値は答えの wrapscan か indent に置き、
// 保存しない。当たらなければ空。
[[nodiscard]] std::optional<ExResult> window_option(std::string_view option,
                                                    const ExWindowState &window);
// 'tabstop' の長い名前（数の表・決め直しの表・断りの値が読む）。
inline constexpr std::string_view tab_stop_option_name = "tabstop";
// 命令の層で読む字下げの値（#2463）。`:setglobal` は設定の既定、ほかは今の文書に効く値。
[[nodiscard]] VimIndent ex_read_indent(const ExWindowState &window) noexcept;
// 数の option の値の形が断られた引数（failure）。'shiftwidth' を負・範囲の外の数にする形（`sw=-1`
// `sw-=100` `sw=2147483648`）は、Vim 9.1 と同じく E487 で断ったうえで sw を tabstop に戻す
// （check_num_option_bounds・#2088 のレビュー R3）。'tabstop' を 1〜9999 の外の数にする形は、同じく
// 断ったうえで 8 に戻す（#2463・Vim 9.1 の実測）。答えは戻した値と、止まった理由の
// failure。ほかの形は failure のまま。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
indent_width_refusal(std::string_view option, const ExWindowState &window,
                     ExEvaluationFailure failure);
// 'softtabstop' の値を変える書き方（`softtabstop=N` `+=` `-=` `^=` `&` `&vim` `&vi` `<`・#1991 の
// 段 B）を `softtabstop=<値>` へ写す。値は符号つき 32 ビットで、負も受ける（Vim 9.1 の実測・負は
// 'shiftwidth' に従う）ので、符号なしの数の表（ExResult.cpp の number_options）に載せない。範囲の
// 外と数でない値は invalid_argument。'softtabstop' の形でなければ空。
[[nodiscard]] std::optional<std::expected<std::string, ExEvaluationFailure>>
soft_tab_rewritten(std::string_view option, const ExWindowState &window);
// 長い名前へ写した 1 つの引数が 'restorewindow' の今の値を読む形か（`restorewindow!`
// `norestorewindow!` `invrestorewindow` `restorewindow?` `norestorewindow?` `restorewindow<`・
// ADR 0199 の 2026-12-06 の追補）。値を置くだけの `restorewindow` `norestorewindow` と既定値の
// `restorewindow&` は読まない。
[[nodiscard]] bool reads_restore_window(std::string_view option) noexcept;
} // namespace nenenib::core::detail
