#pragma once

#include "LayoutRect.hpp"
#include "TitleBarInput.hpp"
#include "TitleBarTarget.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace nenenib::core
{
// 自前タイトルバーの寸法（docs/design/2026-09-15-look.md 第 2 節と docs/design/2026-09-29-tabs.md
// 第 2〜3 節）を物理画素で表した値。OS を知らない純関数が作り、窓手続きと描画はこれを写すだけ
// （ADR 0008 の決定 5・ADR 0056 の決定 8）。
// tabs はタブの並びの全体（送り量ぶん左へずれ、viewport の外へはみ出し得る）、viewport は
// タブを描いてよい領域（タブの領域）。あふれていなければ 2 つは同じ矩形で、tab_list は幅 0。
struct TitleBarLayout
{
    LayoutRect band;
    LayoutRect tabs;
    LayoutRect viewport;
    LayoutRect tab_list;
    LayoutRect add_tab;
    LayoutRect minimize;
    LayoutRect maximize;
    LayoutRect close;
    std::int32_t tab_width;
    std::int32_t tab_gap;
    std::int32_t corner_radius;
    std::int32_t underline;
    std::int32_t glyph;
    // × の領域の一辺と、タブの右端からの距離（物理画素）。
    std::int32_t tab_close_size;
    std::int32_t tab_close_inset;
    // 題名の左の余白と、× が無いときの右の余白（物理画素）。
    std::int32_t tab_padding;
    // ×・「∨」・「＋」にマウスを載せたときの面の角丸（物理画素）。
    std::int32_t button_radius;
    // 収めた後の送り量（物理画素）。あふれていなければ 0。
    std::int32_t scroll;
    bool overflowing;
    std::size_t tab_count;
    std::size_t active;
    std::optional<TitleBarTarget> hovered;
};

[[nodiscard]] TitleBarLayout title_bar_layout(const TitleBarInput &input) noexcept;

// 帯の位置 index のタブの矩形。送り量を引いた位置で、viewport の外へはみ出した分も含む
// （描く側が viewport で切り抜く）。
[[nodiscard]] LayoutRect tab_rect(const TitleBarLayout &layout, std::size_t index) noexcept;

// タブが少しでも viewport に掛かるか。
[[nodiscard]] bool tab_visible(const TitleBarLayout &layout, std::size_t index) noexcept;

// × の領域（24 × 24 DIP・タブの右端から 6・縦は中央）。アクティブなタブと、マウスを載せている
// タブにだけある（D21）。
[[nodiscard]] std::optional<LayoutRect> tab_close_rect(const TitleBarLayout &layout,
                                                       std::size_t index) noexcept;

// 点に当たる要素。窓の操作 →「＋」→「∨」→ タブの領域の中ならその点のタブの × → タブ →
// それ以外は caption。viewport の外へはみ出したタブの部分とタブの間は当たらない（決定 9）。
[[nodiscard]] TitleBarTarget title_bar_target(const TitleBarLayout &layout, std::int32_t x,
                                              std::int32_t y) noexcept;

// マウスが載っているタブか（そのタブの本体か × の上）。非アクティブなタブの面を tab_hover にする。
[[nodiscard]] bool tab_hovered(const TitleBarLayout &layout, std::size_t index) noexcept;

// マウスを載せたときに見た目が変わる要素（タブ・×・「＋」・「∨」）だけを残す。caption と
// 窓の操作と帯の外は値なし（ui が PointTitleBar に写す値・ADR 0056 の決定 9）。
[[nodiscard]] std::optional<TitleBarTarget> title_bar_hover(const TitleBarTarget &target) noexcept;

// 押した要素と離した要素が同じ（hit も tab も）ときだけ離した要素を返す。違えば・押した値が
// 無ければ値なし。×・「＋」・中ボタンで閉じる流れは、押して帯が送られた後に同じ点へ来た別の
// 要素では動かない（ADR 0056 の決定 9）。
[[nodiscard]] std::optional<TitleBarTarget>
title_bar_released(const std::optional<TitleBarTarget> &pressed,
                   const TitleBarTarget &released) noexcept;

// ドラッグで掴んだタブ（帯の位置 dragged）を、点の横位置 x で落とす帯の位置（ADR 0056 の
// 2026-12-22 の追補の決定 2・#2437）。x が右隣のタブの中央を越えるたびに 1 つ右、左隣の中央を
// 越えるたびに 1 つ左（ブラウザと同じ）。タブの幅は全部同じなので、入れ替えた後の同じ x は
// 戻りの判定を越えない（振れない）。あふれた帯では x を見えているタブの領域に収めてから比べる
// （見えていないタブの中央は越えない）。範囲の外の dragged はそのまま返す。
[[nodiscard]] std::size_t tab_drag_destination(const TitleBarLayout &layout, std::size_t dragged,
                                               std::int32_t x) noexcept;

// あふれた帯で、点の横位置 x がタブの領域の左の外なら -1、右の外なら +1、ほかと、あふれていない
// 帯は 0（ドラッグの間に帯を送る向き・追補の決定 3）。
[[nodiscard]] int tab_drag_edge(const TitleBarLayout &layout, std::int32_t x) noexcept;

// 窓の最小の大きさ（幅 360 × 高さ 200 DIP・ADR 0056 の決定 8）を物理画素の矩形 {0, 0, 幅, 高さ}
// で返す。ui は WM_GETMINMAXINFO の ptMinTrackSize に写すだけ。
[[nodiscard]] LayoutRect minimum_window(std::uint32_t dpi) noexcept;

// タイトルバーの帯の高さ（40 DIP）の物理画素。窓の位置の判定（window_fit）がつかめる帯に使う。
[[nodiscard]] std::int32_t title_bar_band_height(std::uint32_t dpi) noexcept;

// アクティブなタブの全体がタブの領域に入る最小の動きで直した送り量（DIP）。あふれていなければ
// 0。application は 96 DPI の入力で呼ぶ（その DPI では物理画素と DIP が一致する）。
[[nodiscard]] std::int32_t tabs_scrolled_into_view(const TitleBarInput &input) noexcept;

// ホイールで動かした送り量（DIP）。1 刻みはタブ 1 本ぶん（122 DIP）。手前（負の刻み）で右の
// タブが見える向き・奥で左へ戻る向きに動き、端で止まる。
[[nodiscard]] std::int32_t tabs_scrolled_by(const TitleBarInput &input, int notches) noexcept;
} // namespace nenenib::core
