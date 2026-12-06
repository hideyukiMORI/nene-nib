// ゴーストテキストの画素（ADR 0200 の決定 3・11・#2137）。本物の DirectWrite の layout とメモリの
// bitmap（SoftwareTarget）で、BodyTextPainter::draw_ghost が行の layout のキャレット（行末）の x
// から保持しない字組みを重ね、右端より右と行末より左に墨を置かないこと、BodyTextLayouts::unretained
// の字組みが欄より長くても折り返さないことを確かめる。窓・device は作らない。字体に結果が依るので
// 環境依存（QLT-013）。
#include "BodyTextLayouts.hpp"
#include "BodyTextPainter.hpp"
#include "SoftwareTarget.hpp"
#include "TextLayoutPoint.hpp"
#include "WindowChecks.hpp"

#include "CaretAffinity.hpp"
#include "EditorSettings.hpp"
#include "LayoutRect.hpp"
#include "RenderFailure.hpp"
#include "TextLayoutRequest.hpp"
#include "TextViewGeometry.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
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
                               ghost, right);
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
    const auto ghost = layouts.unretained(application::TextLayoutRequest{
        "defghijklmnopqrstuvwxyz0123456789", settings,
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
}
} // namespace nenenib::tests::ui
