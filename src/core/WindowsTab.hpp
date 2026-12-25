#pragma once

#include "VimKeysChoice.hpp"
#include "VimMode.hpp"

#include <utility>

namespace nenenib::core
{
// 重なる鍵を Windows の側に合わせた Vim のモードの Tab / Shift+Tab が、行の字下げか（ADR 0210 の
// 決定 4）。NORMAL と VISUAL だけ真で、INSERT の Tab は今までどおり engine の字。ui（どの意図を
// 送るか）と controller（どの鍵の列を流すか）が同じ 1 本を読む。
[[nodiscard]] constexpr bool windows_tab_shifts(VimMode mode, VimKeysChoice keys) noexcept
{
    if (!follows_windows_keys(keys))
    {
        return false;
    }
    switch (mode)
    {
    case VimMode::insert:
        return false;
    case VimMode::normal:
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        return true;
    }
    std::unreachable();
}
} // namespace nenenib::core
