#pragma once

#include "EditorSettings.hpp"
#include "ExWindowState.hpp"
#include "NibrcIssue.hpp"

#include <cstddef>
#include <vector>

namespace nenenib::core
{
// `.nibrc` を上から順に重ねた結果（ADR 0206 の決定 5・#2326）。settings は保存する設定、window は
// 設定に載らない窓の記憶（hlsearch など）。誤りの行は重ねない。issues は行の順で、上限
// nibrc_issue_limit を超えた問題は dropped に数だけ数える。
struct NibrcOverlay
{
    EditorSettings settings;
    ExWindowState window;
    std::vector<NibrcIssue> issues;
    std::size_t dropped = 0;
};
} // namespace nenenib::core
