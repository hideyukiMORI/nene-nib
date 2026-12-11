#pragma once

#include "UserSnippetProblem.hpp"

#include <expected>
#include <string>

namespace nenenib::core
{
// adapter が読んだスニペットのファイル 1 つ（ADR 0205 の決定 3）。name はファイルの名前、bytes は
// 中身か読めなかった理由（unreadable・too_large）。公開 aggregate（CPP-003）。
struct UserSnippetSource
{
    std::string name;
    std::expected<std::string, UserSnippetProblem> bytes;
};
} // namespace nenenib::core
