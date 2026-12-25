#pragma once

#include "ClipboardKeys.hpp"
#include "EditMode.hpp"
#include "KeyChord.hpp"
#include "KeyVimSpecial.hpp"
#include "OperationBindings.hpp"
#include "OperationKey.hpp"
#include "VimKeysChoice.hpp"
#include "VimMode.hpp"
#include "VimSpecialKey.hpp"
#include "VimSpecialKeys.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace nenenib::ui::win32
{
// 窓を作らずに試せるよう、Vim のモードの Ctrl の鍵の表と引く関数をここに置く（nib_window_tests の
// `--vim-keys-question`）。keys は今の鍵に効く答え（EditorController::vim_keys_in_effect）。

// Ctrl+W は Vim の窓の命令の入口（ADR 0148 の決定 7）。INSERT でも engine へ流し、engine
// が語を消す（#1040）。Ctrl+O はジャンプの戻り（#1037・D71）で、INSERT では engine が無視する。
inline constexpr std::array<KeyVimSpecial, 6> vim_control_specials{
    {{'D', core::VimSpecialKey::control_d},
     {'U', core::VimSpecialKey::control_u},
     {'F', core::VimSpecialKey::control_f},
     {'B', core::VimSpecialKey::control_b},
     {'W', core::VimSpecialKey::control_w},
     {'O', core::VimSpecialKey::control_o}}};
// NORMAL と VISUAL だけの鍵。Ctrl+Q は Ctrl+V と同じ矩形の選択（Vim の別名・ADR 0210 の決定 3・
// どちらの答えでも同じ）。
inline constexpr std::array<KeyVimSpecial, 6> vim_command_specials{
    {{'V', core::VimSpecialKey::control_v},
     {'Q', core::VimSpecialKey::control_v},
     {'A', core::VimSpecialKey::control_a},
     {'X', core::VimSpecialKey::control_x},
     {'E', core::VimSpecialKey::control_e},
     {'Y', core::VimSpecialKey::control_y}}};

// 重なる鍵を Windows の側に合わせた答えで、Vim の Ctrl の表が譲る鍵か（ADR 0210 の決定 1）。譲った
// 鍵は通常モードと同じ共通の表（操作の表か Ctrl+A / X / V の行）へ落ちる。効くかは core の表の
// windows_operation_for が決める。plain は Ctrl だけと押したか（Shift と Alt は無い）。
[[nodiscard]] inline bool windows_takes_key(WPARAM key, bool plain,
                                            core::VimKeysChoice keys) noexcept
{
    constexpr std::array<std::pair<WPARAM, core::OperationKey>, 4> shared_keys{{
        {'X', core::OperationKey::x},
        {'V', core::OperationKey::v},
        {'A', core::OperationKey::a},
        {'Y', core::OperationKey::y},
    }};
    const auto found =
        std::ranges::find(shared_keys, key, &std::pair<WPARAM, core::OperationKey>::first);
    return plain && found != shared_keys.end() &&
           core::windows_operation_for(core::KeyChord{true, false, found->second}, keys)
               .has_value();
}

// Vim モードで Ctrl と一緒に押された鍵（ADR 0019 / ADR 0035 の決定 9）。表に無い鍵と、
// INSERT の Ctrl+V（OS の貼付）・Ctrl+Q・Ctrl+A・Ctrl+X・Ctrl+E・Ctrl+Y と、Windows の側に譲る鍵は
// 空を返し、呼ぶ側の通常モードの表へ落ちる（Ctrl+Q は通常モードの表に無いので何も起きない）。
// NORMAL と VISUAL では、Ctrl+V と Ctrl+Q が矩形の選択、Ctrl+A / Ctrl+X が数の増減（ADR 0015 の
// 決定 14）、Ctrl+E / Ctrl+Y が窓を 1 行ずつ送る（ADR 0019 の追補 #1232・通常モードの Ctrl+Y の
// やり直しは変えない）。
[[nodiscard]] inline std::optional<core::VimSpecialKey>
vim_control_key(WPARAM key, bool plain, core::VimMode vim, core::VimKeysChoice keys) noexcept
{
    const auto shared = std::ranges::find(vim_control_specials, key, &KeyVimSpecial::key);
    if (shared != vim_control_specials.end())
    {
        return shared->special;
    }
    // Ctrl+V を矩形の鍵として送るのは、OS の貼り付けをしないモード（INSERT は OS の貼付に譲る）。
    if (takes_os_clipboard_keys(core::EditMode::vim, vim) || windows_takes_key(key, plain, keys))
    {
        return std::nullopt;
    }
    const auto command = std::ranges::find(vim_command_specials, key, &KeyVimSpecial::key);
    return command == vim_command_specials.end() ? std::nullopt : std::optional{command->special};
}

// Ctrl だけと押した Vim の INSERT の補完の鍵（vim_completion_key）。Windows の側に譲る Ctrl+Y は
// 空で、操作の表（やり直す）へ落ちる。
[[nodiscard]] inline std::optional<core::VimSpecialKey>
vim_completion_control_key(WPARAM key, core::VimKeysChoice keys, bool inserting,
                           bool face_shown) noexcept
{
    return windows_takes_key(key, true, keys)
               ? std::nullopt
               : vim_completion_key(key, true, inserting, face_shown);
}
} // namespace nenenib::ui::win32
