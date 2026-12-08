#pragma once

#include <windows.h>

namespace nenenib::ui::win32
{
// WM_CONTEXTMENU が鍵（Shift+F10・メニューキー）から来たか（lParam が -1・#1051）。マウスから来た分
// （帯の空きの右クリック）は画面の座標で、窓は開かずに既定の処理（窓のメニュー）へ渡す。窓を作らずに
// 試せるようここに置く（nib_window_tests の `--standard-keys`）。
[[nodiscard]] constexpr bool opened_from_keys(LPARAM data) noexcept
{
    return data == -1;
}

// WM_SYSCOMMAND を既定の処理へ渡さずに捨てるか（#1051・#2227）。鍵 1 つの離し（Alt 単独・F10 単独・
// Shift+F10 の F10）は既定の処理で SC_KEYMENU（lParam が
// 0）になり、窓を「メニューのモード」にする。 Nib
// にはメニューバーが無いので見た目は変わらず、次の鍵 1 つがそのモードを抜けるのに使われて消える
// （Alt の空打ちで IME を切り替える手つきの後、Vim の `:` が 2 回要った・#2227）。lParam が 0 の
// SC_KEYMENU はいつも捨てる。Alt+Space（lParam が空白・窓のメニュー）と Alt+文字（lParam が文字）は
// 既定の処理へ渡し、自前のメニューが開いている間だけ捨てる（開いたメニューの 1 回目の Esc を
// そのモードが食べる・#1051）。menu_open はメニューが開いているか。
[[nodiscard]] constexpr bool swallows_key_menu(WPARAM word, LPARAM data, bool menu_open) noexcept
{
    constexpr WPARAM command_mask = 0xFFF0;
    return (word & command_mask) == SC_KEYMENU && (menu_open || data == 0);
}
} // namespace nenenib::ui::win32
