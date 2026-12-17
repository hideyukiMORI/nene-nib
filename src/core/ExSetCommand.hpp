#pragma once

#include "EditorSettings.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"
#include "ExWindowState.hpp"
#include "VimSearchHighlight.hpp"

#include <array>
#include <expected>
#include <string_view>
#include <vector>

namespace nenenib::core::detail
{
// `:set` の評価（#2336 で ExResult.cpp から分けた・振る舞いは同じ）。

// 言語の option の名前（ADR 0154 の決定 4）。完全な形と Vim の短い形の 2 つで、補完の候補も同じ表。
inline constexpr std::array<std::string_view, 2> ex_language_options{"filetype", "ft"};

// `:set` の引数の 1 行（命令の名前を除いた残り）。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
ex_set_command(std::string_view argument, const EditorSettings &settings,
               const ExWindowState &window);

// `:set` の引数の区切り（空白と Tab・`\ ` は区切らない）。
[[nodiscard]] std::vector<std::string_view> ex_set_arguments(std::string_view text);

// 検索の強調の 3 値の答え（`:nohlsearch` と `:set hlsearch` が共用する）。
[[nodiscard]] ExResult ex_highlight_result(VimSearchHighlight highlight);
} // namespace nenenib::core::detail
