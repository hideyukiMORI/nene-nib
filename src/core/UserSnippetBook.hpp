#pragma once

#include "UserSnippet.hpp"
#include "UserSnippetNotice.hpp"

#include <vector>

namespace nenenib::core
{
// スニペットのフォルダを読んだ結果（ADR 0205 の決定 3〜5）。snippets はファイルの名前の順・
// ファイルの中の項目の順、notices は飛ばした物の知らせ（起きた順）。公開 aggregate（CPP-003）。
struct UserSnippetBook
{
    std::vector<UserSnippet> snippets;
    std::vector<UserSnippetNotice> notices;
};
} // namespace nenenib::core
