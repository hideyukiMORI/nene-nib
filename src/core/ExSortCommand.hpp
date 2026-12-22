#pragma once

#include "ExFailure.hpp"
#include "ExLinesRequest.hpp"

#include <expected>
#include <string_view>

namespace nenenib::core
{
// 命令の字面が `:sor[t]` か（#2435・`:so` は `:source`）。`:sort` はパターンの中の `|` と `"` を
// 文字として読む（Vim の EX_NOTRLCOM で、`|` を読むのは ex_sort）ので、evaluate_ex の区切りの
// 検査がこれを読む。
[[nodiscard]] bool is_sort_command(std::string_view text) noexcept;

// `:sort` の名前の後ろ（`!` から）の字面（Vim の ex_sort の引数の読み）。範囲は呼ぶ側が置く。
// 旗の外の英字・2 つ目のパターン・閉じないパターン（Vim の E475 と E654）と、数の種類の 2 つ以上
// （E474）は失敗にせず ExSortOptions.invalid を立てる（Vim は読む前に u_save し、1 行の範囲では
// 読まずに返るので、断るのは範囲を解いた engine）。`l`（ロケールの照合・Nib
// は既定ロケールを持たない・ARC-007）・
// `|` の後ろの命令・区切りが `\` か ASCII の外のパターンは unsupported_argument。`"` から後ろは
// 注釈。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> sort_argument(std::string_view text);
} // namespace nenenib::core
