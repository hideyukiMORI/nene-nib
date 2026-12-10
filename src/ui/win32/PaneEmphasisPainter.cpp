#include "PaneEmphasisPainter.hpp"

#include "Direct2DRendererDetail.hpp"
#include "RgbaColor.hpp"

#include <cstdint>
#include <limits>

namespace nenenib::ui::win32
{
namespace
{
constexpr auto opaque = std::numeric_limits<std::uint8_t>::max();

[[nodiscard]] bool drawable(const PaneEmphasisCanvas &canvas,
                            const core::PaneLayouts &panes) noexcept
{
    return canvas.target != nullptr && canvas.brush != nullptr && panes.second.has_value();
}

void fill(const PaneEmphasisCanvas &canvas, const core::LayoutRect &area, core::RgbaColor color)
{
    canvas.brush->SetColor(detail::to_color(color));
    canvas.target->FillRectangle(detail::to_rect(area), canvas.brush);
}
} // namespace

void PaneEmphasisPainter::veil(const PaneEmphasisCanvas &canvas, const core::PaneEmphasis &emphasis,
                               const core::PaneLayouts &panes)
{
    if (!emphasis.veil.has_value() || emphasis.veil_alpha == 0 || !drawable(canvas, panes))
    {
        return;
    }
    // active_pane_layout は側の枠の配置を引く 1 本（2 枠なら side の側そのもの）。
    const auto band = core::active_pane_layout(panes, emphasis.veil.value()).band;
    fill(canvas, band, core::RgbaColor{canvas.palette.background, emphasis.veil_alpha});
}

void PaneEmphasisPainter::line(const PaneEmphasisCanvas &canvas, const core::PaneEmphasis &emphasis,
                               const core::PaneLayouts &panes)
{
    if (!emphasis.line.has_value() || !drawable(canvas, panes))
    {
        return;
    }
    const auto band = core::active_pane_layout(panes, emphasis.line.value()).band;
    fill(canvas, core::pane_line_rect(band, canvas.dpi),
         core::RgbaColor{canvas.palette.accent, opaque});
}
} // namespace nenenib::ui::win32
