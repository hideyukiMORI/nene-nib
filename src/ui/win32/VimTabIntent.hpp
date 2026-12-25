#pragma once

#include "EditorIntent.hpp"
#include "IndentShiftKey.hpp"
#include "ShiftIndent.hpp"
#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimKeysChoice.hpp"
#include "VimMode.hpp"
#include "WindowsTab.hpp"

namespace nenenib::ui::win32
{
// Vim のモードの Tab / Shift+Tab が送る意図。穴埋めの途中（snippet）の Shift+Tab と、重なる鍵を
// Windows の側に合わせた NORMAL / VISUAL の Tab（ADR 0210 の決定 4）は字下げの意図、ほかは Tab の
// 文字を engine へ。窓を作らずに試す（nib_window_tests の `--vim-keys-question`）。
[[nodiscard]] inline application::EditorIntent
vim_tab_intent(bool shifted, bool snippet, core::VimMode mode, core::VimKeysChoice keys)
{
    if ((shifted && snippet) || core::windows_tab_shifts(mode, keys))
    {
        return application::ShiftIndent{tab_indent_shift(shifted)};
    }
    return application::VimKeyPress{core::VimKey{core::VimCharacter{U'\t'}}};
}
} // namespace nenenib::ui::win32
