// ゴーストテキストの画素（ADR 0200 の決定 3・11・#2137）。本物の DirectWrite の layout とメモリの
// bitmap（SoftwareTarget）で、BodyTextPainter::draw_ghost が行の layout のキャレット（行末）の x
// から保持しない字組みを重ね、右端より右と行末より左に墨を置かないこと、キャレットが欄の左の外でも
// 欄の左より左に描かないこと、字の色が ghost_text_color（palette の muted・決定 11）であること、
// BodyTextLayouts::unretained の字組みが欄より長くても折り返さないことを確かめる。窓・device は
// 作らない。字体に結果が依るので環境依存（QLT-013）。
#include "BodyTextLayouts.hpp"
#include "BodyTextPainter.hpp"
#include "SoftwareTarget.hpp"
#include "TextLayoutPoint.hpp"
#include "WindowChecks.hpp"

#include "Appearance.hpp"
#include "CaretAffinity.hpp"
#include "EditorSettings.hpp"
#include "LayoutRect.hpp"
#include "Palette.hpp"
#include "RenderFailure.hpp"
#include "RgbColor.hpp"
#include "TextLayoutRequest.hpp"
#include "TextViewGeometry.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace nenenib::tests::ui
{
namespace
{
namespace win32 = nenenib::ui::win32;
namespace core = nenenib::core;
using Pixels = SoftwareTarget::Pixels;

constexpr std::int32_t line_height = 20;
constexpr std::int32_t layout_width = 1200;
constexpr core::LayoutRect area{0, 0, layout_width, line_height};
constexpr std::size_t channels = 4;
// 本文の行「abc」の終わり（UTF-16 の 3 単位目）。
constexpr UINT32 line_end = 3;
// 右端は行末から 40 画素（ゴーストの字はそれより長い）。
constexpr std::int32_t right_margin = 40;
// 欄の左の外にキャレットを置く試しの欄の左（ゴーストの原点はその 30 画素左）。
constexpr std::int32_t content_left = 200;
constexpr std::int32_t shifted_origin = 170;
// 字の芯の画素と色の差の許し（BGR の各差の和・ほかの試験の 6 と同じ）。
constexpr int color_tolerance = 6;

// 列 x の縦のどこかが光るか。
[[nodiscard]] bool column_lit(const Pixels &pixels, std::int32_t x)
{
    if (x < 0 || x >= static_cast<std::int32_t>(SoftwareTarget::width))
    {
        return false;
    }
    for (std::int32_t y = 0; y < line_height; ++y)
    {
        const auto at =
            ((static_cast<std::size_t>(y) * SoftwareTarget::width) + static_cast<std::size_t>(x)) *
            channels;
        if (pixels.at(at) != 0 || pixels.at(at + 1) != 0 || pixels.at(at + 2) != 0)
        {
            return true;
        }
    }
    return false;
}

[[nodiscard]] bool any_lit(const Pixels &pixels, std::int32_t from, std::int32_t to)
{
    for (std::int32_t x = from; x < to; ++x)
    {
        if (column_lit(pixels, x))
        {
            return true;
        }
    }
    return false;
}

[[nodiscard]] D2D1_COLOR_F color_of(core::RgbColor color) noexcept
{
    return D2D1::ColorF(static_cast<float>(color.red) / 255.0F,
                        static_cast<float>(color.green) / 255.0F,
                        static_cast<float>(color.blue) / 255.0F);
}

// 画素の BGR と色の差の和。
[[nodiscard]] int distance_at(const Pixels &pixels, std::size_t at, core::RgbColor color)
{
    return std::abs(static_cast<int>(pixels.at(at)) - static_cast<int>(color.blue)) +
           std::abs(static_cast<int>(pixels.at(at + 1)) - static_cast<int>(color.green)) +
           std::abs(static_cast<int>(pixels.at(at + 2)) - static_cast<int>(color.red));
}

// 光る画素のうち color に近い画素があり、color より明るい画素（どの成分も color を許しより越える）
// が無いか（黒の上の字の縁は color を暗くした色・芯は color）。
[[nodiscard]] bool inked_with(const Pixels &pixels, core::RgbColor color)
{
    bool matched = false;
    for (std::size_t at = 0; at + 2 < pixels.size(); at += channels)
    {
        matched = matched || distance_at(pixels, at, color) <= color_tolerance;
        if (pixels.at(at) > color.blue + color_tolerance ||
            pixels.at(at + 1) > color.green + color_tolerance ||
            pixels.at(at + 2) > color.red + color_tolerance)
        {
            return false;
        }
    }
    return matched;
}

// 色（決定 11）: ghost_text_color は muted で、その色で描いた字の芯が muted・本文の text の色の
// 画素は無い。ダークとライトの両方。
void check_ghost_color(SoftwareTarget &target, win32::BodyTextLayouts &layouts,
                       IDWriteTextLayout *ghost)
{
    for (const auto appearance : {core::Appearance::dark, core::Appearance::light})
    {
        const core::Palette palette = core::palette_for(appearance);
        const core::RgbColor color = win32::ghost_text_color(palette);
        std::optional<win32::RenderFailure> failure;
        const Pixels pixels = target.painted(
            [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
            {
                brush->SetColor(color_of(color));
                win32::BodyTextPainter<ID2D1RenderTarget> painter(context, brush, layouts, failure);
                painter.draw_ghost(D2D1::Point2F(0.0F, 0.0F), ghost, area);
            });
        expect(color == palette.muted && color != palette.text, "the ghost color is muted");
        expect(!pixels.empty() && !failure.has_value() && inked_with(pixels, palette.muted),
               "the ghost text pixels are muted");
    }
}

// キャレットが欄の左の外（横に送った行）でも、欄の左より左（gutter）に墨を置かない。
void check_ghost_left(SoftwareTarget &target, win32::BodyTextLayouts &layouts,
                      IDWriteTextLayout *ghost)
{
    std::optional<win32::RenderFailure> failure;
    const Pixels pixels = target.painted(
        [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
        {
            win32::BodyTextPainter<ID2D1RenderTarget> painter(context, brush, layouts, failure);
            painter.draw_ghost(D2D1::Point2F(static_cast<float>(shifted_origin), 0.0F), ghost,
                               core::LayoutRect{content_left, 0, layout_width, line_height});
        });
    expect(!pixels.empty() && !failure.has_value() && any_lit(pixels, content_left, layout_width) &&
               !any_lit(pixels, 0, content_left),
           "the ghost text is cut at the left edge of the body");
}

void check_ghost(SoftwareTarget &target, win32::BodyTextLayouts &layouts, IDWriteTextLayout *line,
                 IDWriteTextLayout *ghost)
{
    const auto end = win32::text_layout_point(line, line_end, core::CaretAffinity::leading);
    if (!end)
    {
        unmeasured("the ghost text needs the position of the line end");
        return;
    }
    const auto caret = static_cast<std::int32_t>(std::floor(end.value().x));
    const std::int32_t right = caret + right_margin;
    std::optional<win32::RenderFailure> failure;
    bool drawn = false;
    const Pixels pixels = target.painted(
        [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
        {
            win32::BodyTextPainter<ID2D1RenderTarget> painter(context, brush, layouts, failure);
            painter.draw_ghost(D2D1::Point2F(static_cast<float>(area.left) + end.value().x,
                                             static_cast<float>(area.top) + end.value().y),
                               ghost, core::LayoutRect{area.left, area.top, right, area.bottom});
            drawn = true;
        });
    expect(!pixels.empty() && drawn && !failure.has_value(), "the ghost text is drawn");
    expect(any_lit(pixels, caret, right), "the ghost text inks the row after the line end");
    expect(!any_lit(pixels, 0, caret - 1),
           "the ghost text puts nothing before the line end (the line itself is not drawn here)");
    expect(!any_lit(pixels, right + 1, static_cast<std::int32_t>(SoftwareTarget::width)),
           "the ghost text is cut at the right edge of the body");
}
} // namespace

void verify_ghost_text_paint()
{
    SoftwareTarget target;
    if (!target.ready())
    {
        unmeasured("the ghost text needs the software target");
        return;
    }
    win32::BodyTextLayouts layouts;
    const auto settings = core::default_editor_settings();
    const auto line = layouts.get(application::TextLayoutRequest{
        "abc", settings, core::TextViewGeometry{layout_width, line_height, 96}});
    // 欄の幅（60 画素）より長いゴーストの字。折り返さず 1 行のまま。
    const auto ghost = layouts.unretained(
        application::TextLayoutRequest{"defghijklmnopqrstuvwxyz0123456789", settings,
                                       core::TextViewGeometry{60, line_height, 96}});
    if (!line.has_value() || !ghost.has_value())
    {
        unmeasured("the ghost text needs DirectWrite body layouts");
        return;
    }
    DWRITE_TEXT_METRICS metrics{};
    expect(SUCCEEDED(ghost.value()->GetMetrics(&metrics)) && metrics.lineCount == 1 &&
               metrics.width > 60.0F,
           "an unretained ghost layout does not wrap at the body width");
    check_ghost(target, layouts, line.value().Get(), ghost.value().Get());
    check_ghost_left(target, layouts, ghost.value().Get());
    check_ghost_color(target, layouts, ghost.value().Get());
}
} // namespace nenenib::tests::ui
