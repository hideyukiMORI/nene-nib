#pragma once

#include "CompletionKind.hpp"
#include "RgbColor.hpp"
#include "SyntaxPalette.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// 補完の候補の種類の表（#2337・D176 の (1)・ADR 0200 の 2026-12-17 の #2337 の追補）。

// LSP の `CompletionItemKind`（1〜25）→ 8 つの種類。知らない番号と種類なし（値なし）は word。
[[nodiscard]] CompletionKind completion_kind_of_lsp(std::optional<std::uint64_t> kind);

// 8 つの種類の全部（renderer が行の頭の欄の幅をいちばん広い短い単語で測る）。
inline constexpr std::array<CompletionKind, 8> completion_kinds{
    CompletionKind::function, CompletionKind::type,   CompletionKind::variable,
    CompletionKind::constant, CompletionKind::module, CompletionKind::keyword,
    CompletionKind::word,     CompletionKind::snippet};

// 面の行の頭の短い単語（`fn` `type` `var` `const` `mod` `key` `word` `snip`）。訳さない印なので
// どの表示言語でも同じ（UiMessage に入れない・CNF-016 が許す ASCII）。
[[nodiscard]] std::string_view completion_kind_word(CompletionKind kind) noexcept;

// 短い単語の色。テーマの本文の構文の色から引き、新しい色のトークンを足さない（ADR 0008 の決定 8）。
[[nodiscard]] RgbColor completion_kind_color(const SyntaxPalette &palette,
                                             CompletionKind kind) noexcept;
} // namespace nenenib::core
