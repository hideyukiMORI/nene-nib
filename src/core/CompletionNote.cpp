#include "CompletionNote.hpp"

#include "DevicePixels.hpp"

#include <algorithm>

namespace nenenib::core
{
namespace
{
[[nodiscard]] std::int32_t least_height(std::uint32_t dpi) noexcept
{
    return (to_pixels(completion_note_padding_y_dips, dpi) * 2) +
           to_pixels(completion_note_line_dips, dpi);
}

// 面の右の置き場。高さは面と最小の高さの大きい方で、面の上の辺（面がキャレットの上なら下の辺）
// から bounds の中まで。
[[nodiscard]] std::optional<CompletionNoteLayout> beside(const CompletionFaceLayout &face,
                                                         const LayoutRect &bounds) noexcept
{
    const auto dpi = face.dpi;
    const auto left = face.panel.right + to_pixels(completion_note_gap_dips, dpi);
    const auto width = std::min(to_pixels(completion_note_width_dips, dpi), bounds.right - left);
    if (width < to_pixels(completion_note_least_width_dips, dpi))
    {
        return std::nullopt;
    }
    const auto height = std::max(height_of(face.panel), least_height(dpi));
    const LayoutRect area = face.above
                                ? LayoutRect{left, std::max(bounds.top, face.panel.bottom - height),
                                             left + width, face.panel.bottom}
                                : LayoutRect{left, face.panel.top, left + width,
                                             std::min(bounds.bottom, face.panel.top + height)};
    if (height_of(area) < least_height(dpi))
    {
        return std::nullopt;
    }
    return CompletionNoteLayout{area, true, face.above, dpi};
}

// 面のキャレットと反対の側の置き場。
[[nodiscard]] std::optional<CompletionNoteLayout> beyond(const CompletionFaceLayout &face,
                                                         const LayoutRect &bounds) noexcept
{
    const auto dpi = face.dpi;
    const auto gap = to_pixels(completion_note_gap_dips, dpi);
    const auto width = std::min(to_pixels(completion_note_width_dips, dpi), width_of(bounds));
    if (width < to_pixels(completion_note_least_width_dips, dpi))
    {
        return std::nullopt;
    }
    const auto left = std::clamp(face.panel.left, bounds.left, bounds.right - width);
    const auto wanted = std::max(height_of(face.panel), least_height(dpi));
    const LayoutRect area =
        face.above ? LayoutRect{left, std::max(bounds.top, face.panel.top - gap - wanted),
                                left + width, face.panel.top - gap}
                   : LayoutRect{left, face.panel.bottom + gap, left + width,
                                std::min(bounds.bottom, face.panel.bottom + gap + wanted)};
    if (height_of(area) < least_height(dpi))
    {
        return std::nullopt;
    }
    return CompletionNoteLayout{area, false, face.above, dpi};
}
} // namespace

std::optional<CompletionNoteLayout> completion_note_layout(const CompletionFaceLayout &face,
                                                           const LayoutRect &bounds) noexcept
{
    const auto right = beside(face, bounds);
    return right.has_value() ? right : beyond(face, bounds);
}

LayoutRect completion_note_panel(const CompletionNoteLayout &layout, std::int32_t content) noexcept
{
    const auto wanted = content + (to_pixels(completion_note_padding_y_dips, layout.dpi) * 2);
    const auto height = std::clamp(
        wanted, std::min(least_height(layout.dpi), height_of(layout.area)), height_of(layout.area));
    const auto &area = layout.area;
    return layout.upward ? LayoutRect{area.left, area.bottom - height, area.right, area.bottom}
                         : LayoutRect{area.left, area.top, area.right, area.top + height};
}

LayoutRect completion_note_inner(const LayoutRect &panel, std::uint32_t dpi) noexcept
{
    const auto x = to_pixels(completion_note_padding_x_dips, dpi);
    const auto y = to_pixels(completion_note_padding_y_dips, dpi);
    return LayoutRect{panel.left + x, panel.top + y, std::max(panel.left + x, panel.right - x),
                      std::max(panel.top + y, panel.bottom - y)};
}
} // namespace nenenib::core
