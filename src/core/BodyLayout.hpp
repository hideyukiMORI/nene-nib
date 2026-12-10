#pragma once

#include "FontSize.hpp"
#include "LayoutRect.hpp"

#include <cstddef>
#include <cstdint>

namespace nenenib::core
{
// 本文の帯の寸法（docs/design/2026-09-15-look.md 第 2 節）を物理画素で表した値。
// 見えている行数もここが決める。窓（何行送るか）と描画（どこに描くか）が同じ数を使う（ARC-001）。
struct BodyLayout
{
    LayoutRect band;
    LayoutRect gutter;
    LayoutRect content;
    std::int32_t line_height;
    std::int32_t caret_width;
    std::size_t visible_lines;
};

// 行番号の欄は 6 桁（gutter_base_digits）の幅。欄と本文の左端を読む所は文書の桁を渡す
// pane_layouts（PaneSplit の gutters）か body_layout_in を引く（#1936）。これを引くのは帯・
// 行の高さ・見えている行数だけを読む所。
[[nodiscard]] BodyLayout body_layout(std::int32_t width, std::int32_t height, std::uint32_t dpi,
                                     FontSize font_size) noexcept;

// 本文の帯（タブの帯の下からステータスバーの上まで・幅は client の全幅）。字の大きさに依らない。
// body_layout とエクスプローラーの面の縦（ADR 0162 の決定 2）が共用する 1 本。
[[nodiscard]] LayoutRect body_band(std::int32_t width, std::int32_t height,
                                   std::uint32_t dpi) noexcept;

// 帯 band の中に行番号の欄・本文・見えている行数を置く。body_layout と枠の配置（pane_layouts・
// ADR 0148 の決定 1）が共用する 1 本で、帯の左端と幅は band のものを使う。欄の幅は 6 桁まで
// 56 DIP で、digits（gutter_digits）が 1 桁増えるごとに 10 DIP 広がる（字の大きさの倍率を掛ける・
// #1936）。10 DIP は既定の字体 Cascadia Code の 7 桁目の墨を欄に収める実測の値（tests/ui の
// GutterLayoutTests が 7・8 桁の先頭の桁の墨を縛る）。
[[nodiscard]] BodyLayout body_layout_in(LayoutRect band, std::uint32_t dpi, FontSize font_size,
                                        std::uint8_t digits) noexcept;

[[nodiscard]] LayoutRect body_line_rect(const BodyLayout &layout, std::size_t index) noexcept;
} // namespace nenenib::core
