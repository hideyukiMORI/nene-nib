#pragma once

#include <string_view>

namespace nenenib::core
{
// 引数なしで完結する命令の候補の 1 行（#2221）。この表の行は、面では打った字を前方一致で持つとき
// だけ候補になる。before_lists は一覧の命令（`files` など）より前に並べる行か。
struct ExCommandCandidate
{
    std::string_view name;
    bool before_lists;
};
} // namespace nenenib::core
