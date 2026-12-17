#pragma once

#include "BodyLayout.hpp"
#include "FontSize.hpp"
#include "LayoutRect.hpp"
#include "PaneLayouts.hpp"
#include "StatusBarLayout.hpp"
#include "TitleBarLayout.hpp"

#include <cstdint>

namespace nenenib::core
{
// Zen の本文の桁の数（ADR 0208 の決定 4）。
inline constexpr std::int32_t zen_columns = 80;
// 窓が狭いときの本文の左右の余白（DIP・左右とも同じ）。
inline constexpr std::int32_t zen_side_margin_dips = 24;

// Zen の本文の枠（ADR 0208 の決定 4）。縦は普通の本文の帯（body_band と同じ）、横は 80 桁 × advance
// （切り上げ）＋ キャレットの幅で、窓が狭ければ窓の幅 − 左右の余白。左右の余白は同じ（奇数の画素の
// 1 つは右）。行番号の欄は幅 0 で、本文の左の余白も置かない。行の高さ・本文の上の余白・見えて
// いる行数は body_layout_in と同じ式。advance は今の字体の 1 桁の幅（物理画素・ui が測る）で、
// 0 以下なら 0.6 em の見積もり。client は窓の client 領域（左上が原点）。
[[nodiscard]] BodyLayout zen_body(LayoutRect client, std::uint32_t dpi, FontSize font_size,
                                  float advance) noexcept;

// Zen の枠の配置。2 枠に割っていても zen_body の 1 枠（second と divider は値なし）で、
// active_pane_layout は側を問わずこの枠を返す（操作中の枠だけを見せる・決定 4）。
[[nodiscard]] PaneLayouts zen_pane_layouts(LayoutRect client, std::uint32_t dpi,
                                           FontSize font_size, float advance) noexcept;

// 帯の矩形だけを残し、タブ・「＋」・「∨」・窓の操作を帯の右端の幅 0 にした配置（タブの数 0）。
// title_bar_target は帯の中を caption と答えるので、上端は窓を掴める所として残る（決定 4）。
[[nodiscard]] TitleBarLayout zen_title_bar(const TitleBarLayout &title) noexcept;

// 下の 1 行の配置。帯は body と同じ左右・status と同じ上下で、トグル・右の項目・件数・表示形式の
// 印は幅 0（status_bar_hit はどこも none）。command_layout は入力行をこの 1 行の左右に置く。
[[nodiscard]] StatusBarLayout zen_status_bar(const StatusBarLayout &status, const BodyLayout &body,
                                             std::uint32_t dpi) noexcept;
} // namespace nenenib::core
