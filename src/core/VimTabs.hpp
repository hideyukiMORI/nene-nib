#pragma once

#include <cstddef>
#include <optional>

namespace nenenib::core
{
// engine が借用するタブの今の値（ADR 0057 の決定 2）。active は帯の上の今の位置（0 始まり）、
// count は本数。controller が鍵ごとに今の値で作り、engine は `gt` `gT` の行き先と失敗を
// tab_destination で決めるのに読むだけ。状態の欄には置かない。recent は最近使った順（TabRecency）の
// 1 つ前のタブの帯の位置（Ctrl+Tab を 1 回押して離したときの行き先・`Ctrl-^` と `g<Tab>` が読む・
// #2191）で、controller が tab_recency_walked で求めて置く。値なしと active
// と同じ位置は行き先が無い。
struct VimTabs
{
    std::size_t active;
    std::size_t count;
    std::optional<std::size_t> recent = std::nullopt;
};
} // namespace nenenib::core
