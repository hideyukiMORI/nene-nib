#include "PaneEmphasis.hpp"

#include "DevicePixels.hpp"

#include <algorithm>
#include <utility>

namespace nenenib::core
{
namespace
{
[[nodiscard]] PaneSide opposite(PaneSide side) noexcept
{
    switch (side)
    {
    case PaneSide::first:
        return PaneSide::second;
    case PaneSide::second:
        return PaneSide::first;
    }
    std::unreachable();
}

[[nodiscard]] bool split(SplitLayout layout) noexcept
{
    switch (layout)
    {
    case SplitLayout::none:
        return false;
    case SplitLayout::vertical:
    case SplitLayout::horizontal:
        return true;
    }
    std::unreachable();
}
} // namespace

PaneEmphasis pane_emphasis(const PaneEmphasisRequest &request) noexcept
{
    if (!split(request.layout) || request.full_preview)
    {
        return PaneEmphasis{};
    }
    PaneEmphasis emphasis{};
    if (request.body_focused)
    {
        emphasis.line = request.active;
    }
    if (!request.other_preview)
    {
        emphasis.veil = opposite(request.active);
        emphasis.veil_alpha = pane_veil_alpha;
    }
    return emphasis;
}

LayoutRect pane_line_rect(const LayoutRect &band, std::uint32_t dpi) noexcept
{
    const auto thickness = std::max(to_pixels(pane_line_dips, dpi), 1);
    return LayoutRect{band.left, band.top, band.right, std::min(band.top + thickness, band.bottom)};
}
} // namespace nenenib::core
