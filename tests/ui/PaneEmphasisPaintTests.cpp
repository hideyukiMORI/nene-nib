// 分割したときの操作中の枠の印の描く側（ADR 0148 の 2026-12-10 の追補・#2233）。2 つの枠の地・
// 行番号・字（字の代わりに本文の色の箱）をメモリの bitmap に描き、renderer と同じ順（受け身の枠の
// 中身 → 幕 → 境 → 線）で PaneEmphasisPainter を通して、受け身の枠の字と行番号が幕で暗くなる・
// 操作中の枠の上端が accent・プレビューの枠は変わらない・1 枠は 1 画素も変わらない・
// 焦点が面へ移ると線が消えることを画素で確かめる（窓・device・鍵は使わない）。
// frame から焦点を読む detail::body_focused は、EditorFrame を試験の中で組めない（DisplayText に
// 既定の値が無い）ので、ここでは見ない。
#include "BodyLayout.hpp"
#include "Direct2DRendererDetail.hpp"
#include "EditorSettings.hpp"
#include "GutterDigits.hpp"
#include "LayoutRect.hpp"
#include "Palette.hpp"
#include "PaneEmphasis.hpp"
#include "PaneEmphasisCanvas.hpp"
#include "PaneEmphasisPainter.hpp"
#include "PaneEmphasisRequest.hpp"
#include "PaneLayouts.hpp"
#include "PaneSide.hpp"
#include "SoftwareTarget.hpp"
#include "SplitLayout.hpp"
#include "WindowChecks.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <utility>

namespace nenenib::tests::ui
{
namespace
{
namespace win32 = nenenib::ui::win32;
using Pixels = SoftwareTarget::Pixels;

constexpr std::size_t channels = 4;
constexpr std::uint32_t dpi = 96;
constexpr auto width = static_cast<std::int32_t>(SoftwareTarget::width);
constexpr auto height = static_cast<std::int32_t>(SoftwareTarget::height);

[[nodiscard]] std::size_t index_of(std::int32_t x, std::int32_t y) noexcept
{
    return ((static_cast<std::size_t>(y) * SoftwareTarget::width) + static_cast<std::size_t>(x)) *
           channels;
}

// 画素が色に近いか（BGRA・各 ±3）。
[[nodiscard]] bool near_color(const Pixels &pixels, std::int32_t x, std::int32_t y,
                              core::RgbColor color)
{
    const auto at = index_of(x, y);
    return pixels.size() > at + 2 && std::abs(int{pixels.at(at)} - int{color.blue}) <= 3 &&
           std::abs(int{pixels.at(at + 1)} - int{color.green}) <= 3 &&
           std::abs(int{pixels.at(at + 2)} - int{color.red}) <= 3;
}

// below の上に veil を alpha（0〜255）で重ねた色（幕の期待値）。
[[nodiscard]] core::RgbColor blended(core::RgbColor below, core::RgbColor veil,
                                     std::uint8_t alpha) noexcept
{
    const auto mix = [alpha](std::uint8_t low, std::uint8_t high) noexcept
    {
        const int weight = alpha;
        return static_cast<std::uint8_t>(((low * (255 - weight)) + (high * weight) + 127) / 255);
    };
    return core::RgbColor{mix(below.red, veil.red), mix(below.green, veil.green),
                          mix(below.blue, veil.blue)};
}

[[nodiscard]] core::BodyLayout pane_in(core::LayoutRect band)
{
    return core::body_layout_in(band, dpi, core::default_editor_settings().font_size,
                                core::gutter_base_digits);
}

// 左右（vertical）か上下（horizontal）の 2 枠。境は 1 画素。none は 1 枠。
[[nodiscard]] core::PaneLayouts panes_of(core::SplitLayout layout)
{
    switch (layout)
    {
    case core::SplitLayout::none:
        return core::PaneLayouts{pane_in({0, 0, width, height}), std::nullopt, std::nullopt};
    case core::SplitLayout::vertical:
        return core::PaneLayouts{pane_in({0, 0, 640, height}), pane_in({641, 0, width, height}),
                                 core::LayoutRect{640, 0, 641, height}};
    case core::SplitLayout::horizontal:
        return core::PaneLayouts{pane_in({0, 0, width, 39}), pane_in({0, 40, width, height}),
                                 core::LayoutRect{0, 39, width, 40}};
    }
    std::unreachable();
}

// 枠の字（本文の色の箱）と行番号（gutter の色の箱）の置き場。帯の上端から 10 画素下。
[[nodiscard]] core::LayoutRect glyph_of(const core::BodyLayout &pane) noexcept
{
    return core::LayoutRect{pane.content.left + 20, pane.band.top + 10, pane.content.left + 30,
                            pane.band.top + 30};
}

[[nodiscard]] core::LayoutRect number_of(const core::BodyLayout &pane) noexcept
{
    return core::LayoutRect{pane.gutter.left + 4, pane.band.top + 10, pane.gutter.left + 10,
                            pane.band.top + 30};
}

void fill(ID2D1RenderTarget &target, ID2D1SolidColorBrush *brush, core::LayoutRect area,
          core::RgbColor color)
{
    brush->SetColor(win32::detail::to_color(color));
    target.FillRectangle(win32::detail::to_rect(area), brush);
}

void draw_pane(ID2D1RenderTarget &target, ID2D1SolidColorBrush *brush, const core::BodyLayout &pane,
               const core::Palette &palette)
{
    fill(target, brush, pane.band, palette.background);
    fill(target, brush, {pane.gutter.left, pane.band.top, pane.gutter.right, pane.band.bottom},
         palette.gutter_background);
    fill(target, brush, glyph_of(pane), palette.text);
    fill(target, brush, number_of(pane), palette.gutter);
}

// renderer と同じ順の 1 frame。emphasis が値なしなら印を描かない（直す前の絵）。
[[nodiscard]] Pixels painted(SoftwareTarget &target, const core::PaneLayouts &panes,
                             const std::optional<core::PaneEmphasis> &emphasis)
{
    const auto palette = core::palette_for(core::Appearance::dark);
    return target.painted(
        [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
        {
            draw_pane(context, brush, panes.first, palette);
            if (panes.second.has_value())
            {
                draw_pane(context, brush, panes.second.value(), palette);
            }
            const win32::PaneEmphasisCanvas canvas{&context, brush, palette, dpi};
            if (emphasis.has_value())
            {
                win32::PaneEmphasisPainter::veil(canvas, emphasis.value(), panes);
            }
            if (panes.divider.has_value())
            {
                fill(context, brush, panes.divider.value(), palette.panel_border);
            }
            if (emphasis.has_value())
            {
                win32::PaneEmphasisPainter::line(canvas, emphasis.value(), panes);
            }
        });
}

[[nodiscard]] core::PaneEmphasis emphasis_of(core::SplitLayout layout, core::PaneSide active,
                                             bool focused, bool preview = false)
{
    return core::pane_emphasis(core::PaneEmphasisRequest{layout, active, focused, preview, false});
}

[[nodiscard]] core::LayoutRect inside(const core::LayoutRect &area) noexcept
{
    return core::LayoutRect{area.left + 2, area.top + 2, area.right - 2, area.bottom - 2};
}

// 箱の中の点（左上から 2 画素内側）が色に近いか。
[[nodiscard]] bool box_near(const Pixels &pixels, const core::LayoutRect &area,
                            core::RgbColor color)
{
    const auto point = inside(area);
    return near_color(pixels, point.left, point.top, color);
}

void check_split(SoftwareTarget &target, core::SplitLayout layout)
{
    const auto palette = core::palette_for(core::Appearance::dark);
    const auto panes = panes_of(layout);
    const auto &first = panes.first;
    expect(panes.second.has_value() && panes.divider.has_value(), "the split has two panes");
    const auto second = panes.second.value_or(panes.first);
    const auto dimmed_text = blended(palette.text, palette.background, core::pane_veil_alpha);
    const auto dimmed_number = blended(palette.gutter, palette.background, core::pane_veil_alpha);

    const auto left_active =
        painted(target, panes, emphasis_of(layout, core::PaneSide::first, true));
    expect(box_near(left_active, glyph_of(first), palette.text) &&
               box_near(left_active, number_of(first), palette.gutter),
           "the active pane keeps its glyphs and line numbers");
    expect(box_near(left_active, glyph_of(second), dimmed_text) &&
               box_near(left_active, number_of(second), dimmed_number) &&
               !box_near(left_active, glyph_of(second), palette.text),
           "the passive pane's glyphs and line numbers are dimmed by a quarter of the background");
    const auto line = core::pane_line_rect(first.band, dpi);
    expect(near_color(left_active, first.content.left + 40, line.top, palette.accent) &&
               near_color(left_active, first.gutter.left + 1, line.bottom - 1, palette.accent) &&
               !near_color(left_active, first.content.left + 40, line.bottom, palette.accent),
           "the active pane has an accent line of two pixels on its top edge");
    expect(!near_color(left_active, second.content.left + 40, second.band.top, palette.accent),
           "the passive pane has no line");
    const auto divider = panes.divider.value_or(core::LayoutRect{});
    expect(near_color(left_active, (divider.left + divider.right) / 2,
                      (divider.top + divider.bottom) / 2, palette.panel_border),
           "the divider is painted after the veil and keeps its color");

    const auto right_active =
        painted(target, panes, emphasis_of(layout, core::PaneSide::second, true));
    expect(
        box_near(right_active, glyph_of(first), dimmed_text) &&
            box_near(right_active, glyph_of(second), palette.text) &&
            near_color(right_active, second.content.left + 40, second.band.top, palette.accent) &&
            !near_color(right_active, first.content.left + 40, first.band.top, palette.accent),
        "moving to the other pane moves the line and the veil");

    const auto unfocused =
        painted(target, panes, emphasis_of(layout, core::PaneSide::first, false));
    expect(!near_color(unfocused, first.content.left + 40, first.band.top, palette.accent) &&
               box_near(unfocused, glyph_of(second), dimmed_text),
           "a focused panel removes the line and keeps the veil");

    const auto preview =
        painted(target, panes, emphasis_of(layout, core::PaneSide::first, true, true));
    expect(box_near(preview, glyph_of(second), palette.text) &&
               box_near(preview, number_of(second), palette.gutter) &&
               near_color(preview, first.content.left + 40, first.band.top, palette.accent),
           "a preview pane is not veiled while the line stays on the active pane");
}

void check_single(SoftwareTarget &target)
{
    const auto panes = panes_of(core::SplitLayout::none);
    const auto before = painted(target, panes, std::nullopt);
    const auto after =
        painted(target, panes, emphasis_of(core::SplitLayout::none, core::PaneSide::first, true));
    expect(!before.empty() && before == after, "a single pane does not change a single pixel");
    // 1 枠の配置に、2 枠の値が誤って届いても何も描かない（second が無い）。
    const auto forced = painted(
        target, panes, emphasis_of(core::SplitLayout::vertical, core::PaneSide::first, true));
    expect(before == forced, "the painter draws nothing without a second pane");
}
} // namespace

void verify_pane_emphasis_paint()
{
    SoftwareTarget target;
    if (!target.ready())
    {
        unmeasured("the pane emphasis paint needs the software target");
        return;
    }
    check_split(target, core::SplitLayout::vertical);
    check_split(target, core::SplitLayout::horizontal);
    check_single(target);
}
} // namespace nenenib::tests::ui
