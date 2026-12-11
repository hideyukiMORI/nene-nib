#pragma once

#include <string_view>

namespace nenenib::core
{
// スニペットを入れる形（lsp_snippet_placed）。indent は 2 行目からの各行の頭に足す字（挿す位置の
// 行の字下げ）、newline は文書の改行、tab_step は行頭の `\t` を写す字下げの 1 段（Tab で字下げなら
// "\t"・空白なら shiftwidth の数の空白・#2264 のレビュー n1）。公開 aggregate（CPP-003）。
struct SnippetPlacement
{
    std::string_view indent;
    std::string_view newline;
    std::string_view tab_step;
};
} // namespace nenenib::core
