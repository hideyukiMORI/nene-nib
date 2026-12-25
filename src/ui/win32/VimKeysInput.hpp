#pragma once

#include "EditorIntent.hpp"
#include "SettingsKeyPress.hpp"
#include "VimKeysLayout.hpp"
#include "VimKeysPart.hpp"
#include "VimKeysQuestion.hpp"

#include <windows.h>

#include <optional>

namespace nenenib::ui::win32
{
// 鍵の問いの面が開いている間の WM_KEYDOWN の写し（ADR 0210 の決定 5）。値なしは飲むだけの鍵。窓を
// 作らずに試す（nib_window_tests の `--vim-keys-question`）。
// - Enter は焦点のボタン（長押しの反復は飲む＝モードの切り替えの鍵の続きで答えが決まらない）。
//   Tab / Shift+Tab と ← → は焦点を移す。Esc は答えずに閉じる。
// - ↑ ↓・PageUp / PageDown・Home / End は、表が帯に収まらないときの送り。
// - 字の鍵・Space・Ctrl を押した鍵は何もしない（字の鍵で答えが決まらない）。
// layout は最後に描いた配置（描く前なら送りの鍵は何もしない）。
[[nodiscard]] std::optional<application::EditorIntent>
vim_keys_intent(const SettingsKeyPress &press, const application::VimKeysQuestion &question,
                const std::optional<core::VimKeysLayout> &layout);

// 押した部品と離した部品が同じときだけ動かす（×とボタン・帯の上のマウスと同じ決まり）。
[[nodiscard]] std::optional<application::EditorIntent>
vim_keys_release_intent(core::VimKeysPart pressed, core::VimKeysPart released);
} // namespace nenenib::ui::win32
