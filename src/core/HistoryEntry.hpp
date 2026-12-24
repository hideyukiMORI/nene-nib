#pragma once

#include <string>

namespace nenenib::core
{
// 入力行の履歴の 1 件（#725）。separator は打った検索の行の区切り（`/` か `?`）で、ほかの行と Ex の
// 番地の検索は NUL（Vim の履歴が字の後ろに置く 1 バイト・#2469）。
struct HistoryEntry
{
    std::string text;
    char separator;
};
} // namespace nenenib::core
