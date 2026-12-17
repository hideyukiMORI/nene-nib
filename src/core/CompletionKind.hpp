#pragma once

#include <cstdint>

namespace nenenib::core
{
// 補完の候補の種類（#2337・D176 の (1)・ADR 0200 の 2026-12-17 の #2337 の追補）。面の行の頭に
// 短い単語（completion_kind_word）と構文の色（completion_kind_color）で出す。LSP の
// `CompletionItemKind`（1〜25）は completion_kind_of_lsp が 8 つに畳み、本文の語は word、
// 自分で登録するスニペットは snippet。
enum class CompletionKind : std::uint8_t
{
    function,
    type,
    variable,
    constant,
    module,
    keyword,
    word,
    snippet
};
} // namespace nenenib::core
