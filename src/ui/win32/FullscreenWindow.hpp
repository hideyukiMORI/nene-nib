#pragma once

#include "WindowPlacement.hpp"

#include <windows.h>

#include <optional>

namespace nenenib::ui::win32
{
// 全画面表示（#2234・ADR 0199 の 2026-12-10 の追補）。状態は最大化と同じく OS の窓の状態なので ui
// の窓が持ち、application の状態に入れない。全画面の矩形は窓の居るモニターの rcMonitor そのもの、
// やめるときの戻り先は core の fullscreen_return（起動と同じ window_fit の規則）の 1
// 本が決め、ここは Win32 を呼ぶだけ。窓を前に出さない（SWP_NOACTIVATE・SWP_NOZORDER）。
//
// 入るときは枠の style の WS_CAPTION と WS_THICKFRAME だけを外し（影・Snap・縁でつかむ伸縮を
// 消す）、最大化の印（WS_MAXIMIZE）は触らない。戻るときは外した 2 つを足し戻し、最大化の印を入る
// 前の値に揃えて、入る前の窓の矩形へ SetWindowPos で戻す。最大化から入ったなら最大化のまま戻る。
// 入る前の置き方が今の画面に置けない（モニターが外れた・解像度が下がった）ときだけ置き直し、最大化
// の置き直しは ShowWindow（SW_MAXIMIZE）を使う（使う人の操作の後で、窓はもう前にある）。
//
// 窓の手続きが読む判定（縁・client の寄せ・帯の押し・□・閉じるときの置き方）もここに置き、
// EditorWindow は 1 行で呼ぶ（試験は見せない窓でこの型を通して縛る）。
class FullscreenWindow
{
  public:
    [[nodiscard]] bool active() const noexcept;
    // 入る（全画面でなければ）か戻る（全画面なら）。
    void toggle(HWND window);
    // 戻る（全画面でなければ何もしない）。帯のダブルクリック・□・窓のメニューの「元に戻す」と
    // 「最大化」も、この 1 本で全画面をやめる。
    void leave(HWND window);
    // 全画面の間に、窓の居るモニターの矩形とずれていたら合わせ直す（ほかのモニターへ移された・
    // 画面の構成が変わった・最小化から戻った）。動かしたときだけ真。最小化の間と全画面でない間は
    // 何もしない。合わせ直しの中から届いた呼び出しは動かさない（入れ子は 1 段で止まる）。
    bool refit(HWND window) noexcept;
    // WM_DPICHANGED の勧めの矩形の代わり。全画面の間は勧めの矩形の載るモニターの全部、
    // そうでなければ勧めのまま。
    [[nodiscard]] RECT dpi_bounds(const RECT &suggested) const noexcept;
    // 窓のメニュー（WM_SYSCOMMAND）を全画面の間に飲み込むか。移動と大きさの変更は捨て、最小化して
    // いない窓の「最大化」と「元に戻す」は全画面をやめる（最小化の間の 2 つは既定の処理へ渡し、
    // 全画面のまま戻る・最大化の印が変わっても、やめるときに入る前の値へ揃える）。
    bool take_command(HWND window, WPARAM command);
    // 縁でつかませないか（WM_NCHITTEST）。最大化と全画面の間は縁が無い。
    [[nodiscard]] bool borderless(HWND window) const noexcept;
    // client を縁の分だけ内へ寄せるか（WM_NCCALCSIZE）。最大化の間だけで、全画面の間は寄せない。
    [[nodiscard]] bool insets_client(HWND window) const noexcept;
    // 帯の非クライアントの押し（WM_NCLBUTTONDOWN / DBLCLK・hit test
    // の値）を全画面の間に飲み込むか。
    // 帯の空き（HTCAPTION）は既定の処理へ渡さず（動かす輪と最大化の切り替えを始めない）、
    // ダブルクリックは全画面をやめる。
    bool take_caption(HWND window, UINT message, WPARAM hit);
    // □ を離したときに全画面をやめたか（全画面でなければ何もせず偽）。
    bool take_maximize_button(HWND window);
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
    // 入る前の置き方（window_placement_of・閉じるときの記録・戻り先の判定・最大化だったか）。
    // 全画面の間は必ず値がある（読めなければ入らない）。
    std::optional<core::WindowPlacement> placement_;
};
} // namespace nenenib::ui::win32
