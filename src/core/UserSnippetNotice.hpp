#pragma once

#include "UserSnippetProblem.hpp"

#include <cstddef>
#include <string>

namespace nenenib::core
{
// スニペットのフォルダを読んだときの知らせ 1 つ（ADR 0205 の決定 5）。file はファイルの名前
// （フォルダの道は持たない）、count は skipped_items の飛ばした項目の数（ほかは 0）。公開
// aggregate（CPP-003）。
struct UserSnippetNotice
{
    UserSnippetProblem problem;
    std::string file;
    std::size_t count;
};
} // namespace nenenib::core
