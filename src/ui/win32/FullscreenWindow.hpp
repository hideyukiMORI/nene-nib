#pragma once

#include "WindowPlacement.hpp"

#include <windows.h>

#include <optional>

namespace nenenib::ui::win32
{
// 全画面表示（#2234・ADR 0199 の 2026-12-10 の追補）。状態は最大化と同じく OS の窓の状態なので ui
// の窓が持ち、application の状態に入れない。矩形は core の fullscreen_bounds の 1 本が決め、ここは
// Win32 を呼ぶだけ。窓を前に出さない（SWP_NOACTIVATE・SWP_NOZORDER）。
//
// 入るときは枠の style の WS_CAPTION と WS_THICKFRAME だけを外し（影・Snap・縁でつかむ伸縮を
// 消す）、最大化の印（WS_MAXIMIZE）は触らない。戻るときは外した 2 つを足し戻し、入る前の窓の矩形へ
// SetWindowPos で戻す。最大化から入ったなら最大化の印が残っているので最大化のまま戻る。
// SetWindowPlacement と ShowWindow（SW_SHOWMAXIMIZED）は窓を前に出すので使わない。
class FullscreenWindow
{
  public:
    [[nodiscard]] bool active() const noexcept;
    // 入る（全画面でなければ）か戻る（全画面なら）。
    void toggle(HWND window);
    // 戻る（全画面でなければ何もしない）。帯のダブルクリック・□・窓のメニューの「元に戻す」と
    // 「最大化」も、この 1 本で全画面をやめる。
    void leave(HWND window) noexcept;
    // 全画面の間に、窓の居るモニターの矩形とずれていたら合わせ直す（ほかのモニターへ移された・
    // 画面の構成が変わった・最小化から戻った）。動かしたときだけ真。最小化の間と全画面でない間は
    // 何もしない。合わせ直しの中から届いた呼び出しは動かさない（入れ子は 1 段で止まる）。
    bool refit(HWND window) noexcept;
    // WM_DPICHANGED の勧めの矩形の代わり。全画面の間は勧めの矩形の載るモニターの全部、
    // そうでなければ勧めのまま。
    [[nodiscard]] RECT dpi_bounds(const RECT &suggested) const noexcept;
    // 窓のメニュー（WM_SYSCOMMAND）を全画面の間に飲み込むか。移動と大きさの変更は捨て、最小化して
    // いない窓の「最大化」と「元に戻す」は全画面をやめる（最小化から戻す「元に戻す」は既定の処理へ
    // 渡し、全画面のまま戻る）。
    bool take_command(HWND window, WPARAM command) noexcept;
    // 閉じるときに記録する置き方（ADR 0199 の決定 7）。全画面の間は入る前の置き方で、モニター全体の
    // 矩形を記録しない。
    [[nodiscard]] std::optional<core::WindowPlacement> placement_of(HWND window) const;

  private:
    void enter(HWND window);

    bool active_ = false;
    // 合わせ直しの SetWindowPos の間だけ立つ。
    bool refitting_ = false;
    // 入る前の窓の矩形（画面座標・最大化なら最大化の矩形）と、外した style の印。
    RECT bounds_{};
    LONG_PTR removed_style_ = 0;
    // 入る前の置き方（window_placement_of・閉じるときの記録）。
    std::optional<core::WindowPlacement> placement_;
};
} // namespace nenenib::ui::win32
