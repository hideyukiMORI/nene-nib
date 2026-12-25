#pragma once

#include "AutosaveId.hpp"

#include <vector>

namespace nenenib::ui::win32
{
// 描画を失った後の確認（ADR 0133 の決定 3）で聞いたタブの答えの集まり。kept は、捨てたことにしない
// タブがあった（退避を消さない・ADR 0133 の追補 #1282）。discarded は「保存しない」と答えたタブで、
// ほかのタブを退避に残すときもこのタブは残さない（ADR 0137 の 2026-12-25 の追補）。
struct LostTabs
{
    bool kept = false;
    std::vector<application::AutosaveId> discarded = {};
};
} // namespace nenenib::ui::win32
