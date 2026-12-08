#pragma once

#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// `:e[dit]!`（引数なし・#2166・ADR 0202 の決定 5）。アクティブな文書をファイルから読み直す要求
// （ExDocumentVerb::reload）。変更を捨てるかは ui の操作「読み直す」が聞く。引数つきの `:e! file`・
// 範囲は今までどおり palette_command が unsupported_argument で断る。名前が当たらなければ値なし。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
reload_command(std::string_view text);
} // namespace nenenib::core
