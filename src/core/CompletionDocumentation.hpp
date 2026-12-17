#pragma once

#include <string>

namespace nenenib::core
{
// LSP の補完の項目の `documentation`（#2337）。text は文字列か `MarkupContent` の value（hover と
// 同じ行とバイトの上限で切った形）、markdown は `MarkupContent` の kind が markdown のとき（記号を
// 落とすのは説明の欄を作るときの completion_note_text の 1 回）。無い・崩れた形は空。公開 aggregate
// （CPP-003）。
struct CompletionDocumentation
{
    std::string text;
    bool markdown;
};
} // namespace nenenib::core
