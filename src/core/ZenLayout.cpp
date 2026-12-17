#include "ZenLayout.hpp"

#include "CommandLayout.hpp"
#include "DevicePixels.hpp"
#include "GutterDigits.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

namespace nenenib::core
{
namespace
{
// 測れないときの 1 桁の見積もり（2 枠の最小の桁と同じ 0.6 em・ADR 0148 の 2026-11-22 の追補）。
constexpr float estimated_column_em = 0.6F;

// 80 桁の幅（物理画素・切り上げ）。libm を呼ばない（ARC-003）。
[[nodiscard]] std::int32_t columns_width(std::uint32_t dpi, FontSize font_size,
                                         float advance) noexcept
{
    const float column = advance > 0.0F
                             ? advance
                             : font_size_dips(font_size) * estimated_column_em *
                                   static_cast<float>(dpi) / static_cast<float>(reference_dpi);
    const float raw = column * static_cast<float>(zen_columns);
    const auto whole = static_cast<std::int32_t>(raw);
    return static_cast<float>(whole) < raw ? whole + 1 : whole;
}

// 下の 1 行の帯の上端（bottom は窓の client の下端）。
[[nodiscard]] std::int32_t line_top(std::int32_t bottom, std::uint32_t dpi) noexcept
{
    return bottom - to_pixels(zen_line_lift_dips + zen_line_height_dips, dpi);
}

// 本文の上端。12% の空きを 48〜160 DIP に収め、本文が 5 行入らなければ floor まで詰める。
[[nodiscard]] std::int32_t body_top(LayoutRect client, std::int32_t floor, std::int32_t bottom,
                                    std::uint32_t dpi, std::int32_t line_height) noexcept
{
    const std::int32_t wanted = client.top + std::clamp((height_of(client) * zen_top_percent) / 100,
                                                        to_pixels(zen_top_least_dips, dpi),
                                                        to_pixels(zen_top_most_dips, dpi));
    const std::int32_t room = std::max(bottom - (zen_least_rows * line_height), floor);
    return std::min(wanted, room);
}

// 帯の右端の幅 0 の矩形。
[[nodiscard]] LayoutRect collapsed_at(std::int32_t x, const LayoutRect &band) noexcept
{
    return LayoutRect{x, band.top, x, band.bottom};
}
} // namespace

BodyLayout zen_body(LayoutRect client, std::uint32_t dpi, FontSize font_size,
                    float advance) noexcept
{
    // 行の高さとキャレットの幅は普通の 1 枠（欄の桁は読まない）と同じ式から借りる。上へ詰める
    // 限りは帯の下（帯は描かないが窓を掴める所として残る・決定 4）。
    const LayoutRect band = body_band(width_of(client), height_of(client), dpi);
    const BodyLayout whole = body_layout_in(band, dpi, font_size, gutter_base_digits);
    const std::int32_t width = width_of(client);
    const std::int32_t available = std::max(width - (2 * to_pixels(zen_side_margin_dips, dpi)), 0);
    const std::int32_t text =
        std::min(columns_width(dpi, font_size, advance) + whole.caret_width, available);
    const std::int32_t left = client.left + ((width - text) / 2);
    const std::int32_t floor = client.top + band.top;
    const std::int32_t bottom =
        std::max(line_top(client.bottom, dpi) - to_pixels(zen_line_gap_dips, dpi), floor);
    const std::int32_t top = body_top(client, floor, bottom, dpi, whole.line_height);
    const std::int32_t rows = (bottom - top) / whole.line_height;
    return BodyLayout{.band = LayoutRect{left, top, left + text, bottom},
                      .gutter = LayoutRect{left, top, left, bottom},
                      .content = LayoutRect{left, top, left + text, bottom},
                      .line_height = whole.line_height,
                      .caret_width = whole.caret_width,
                      .visible_lines = static_cast<std::size_t>(std::max(rows, 0))};
}

PaneLayouts zen_pane_layouts(LayoutRect client, std::uint32_t dpi, FontSize font_size,
                             float advance) noexcept
{
    return PaneLayouts{zen_body(client, dpi, font_size, advance), std::nullopt, std::nullopt};
}

TitleBarLayout zen_title_bar(const TitleBarLayout &title) noexcept
{
    TitleBarLayout zen = title;
    const auto edge = collapsed_at(title.band.right, title.band);
    zen.tabs = edge;
    zen.viewport = edge;
    zen.tab_list = edge;
    zen.add_tab = edge;
    zen.minimize = edge;
    zen.maximize = edge;
    zen.close = edge;
    zen.scroll = 0;
    zen.overflowing = false;
    zen.tab_count = 0;
    zen.active = 0;
    zen.hovered = std::nullopt;
    return zen;
}

StatusBarLayout zen_status_bar(const StatusBarLayout &status, const BodyLayout &body,
                               std::uint32_t dpi) noexcept
{
    StatusBarLayout zen = status;
    const std::int32_t top = line_top(status.band.bottom, dpi);
    zen.band = LayoutRect{body.band.left, top, body.band.right,
                          top + to_pixels(zen_line_height_dips, dpi)};
    const auto start = collapsed_at(zen.band.left, zen.band);
    zen.toggle = start;
    zen.toggle_ordinary = start;
    zen.toggle_vim = start;
    zen.mode = start;
    // 項目は入力欄の右の間だけ帯の右に置く（command_layout が入力欄を帯の右端まで広げる）。
    const auto end = collapsed_at(zen.band.right + to_pixels(command_input_gap_dip, dpi), zen.band);
    zen.items.fill(end);
    zen.diagnostics = end;
    zen.display = end;
    return zen;
}
} // namespace nenenib::core
