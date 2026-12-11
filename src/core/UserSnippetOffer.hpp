#pragma once

#include "CompletionEntry.hpp"

#include <cstddef>

namespace nenenib::core
{
// 補完の面に並べる自分で登録するスニペットの候補 1 つ（ADR 0205 の決定 7）。entry は面の候補
// （label と filter は prefix・source は user_snippet）、snippet は読んだ列の中の位置（確定で本文を
// 変数の値つきで読み直すときに引く）。公開 aggregate（CPP-003）。
struct UserSnippetOffer
{
    CompletionEntry entry;
    std::size_t snippet;
};
} // namespace nenenib::core
