#include "BodyLayout.hpp"

#include "DevicePixels.hpp"
#include "GutterDigits.hpp"
#include "StatusBarLayout.hpp"
#include "TitleBarLayout.hpp"

#include <algorithm>

namespace nenenib::core
{
namespace
{
constexpr std::int32_t body_top_dips = 12;
constexpr std::int32_t gutter_width_dips = 56;
constexpr std::int32_t gutter_digit_dips = 10;
constexpr std::int32_t body_left_padding_dips = 8;
constexpr std::int32_t caret_width_dips = 2;
constexpr std::size_t single_tab = 1;
} // namespace

BodyLayout body_layout(std::int32_t width, std::int32_t height, std::uint32_t dpi,
                       FontSize font_size) noexcept
{
    return body_layout_in(body_band(width, height, dpi), dpi, font_size, gutter_base_digits);
}

LayoutRect body_band(std::int32_t width, std::int32_t height, std::uint32_t dpi) noexcept
{
    const auto title = title_bar_layout(TitleBarInput{width, dpi, single_tab, 0, 0, std::nullopt});
    const auto status = status_bar_layout(width, height, dpi);
    const std::int32_t top = std::min(title.band.bottom, status.band.top);
    return LayoutRect{0, top, width, status.band.top};
}

BodyLayout body_layout_in(LayoutRect band, std::uint32_t dpi, FontSize font_size,
                          std::uint8_t digits) noexcept
{
    const std::int32_t width = width_of(band);
    const std::int32_t first = band.top + to_pixels(body_top_dips, dpi);
    const auto line_dips = static_cast<std::int32_t>(font_size_dips(font_size) * 1.6F + 0.5F);
    // 5 桁までは今までの 56 DIP（5 桁以下の見た目を変えない・#1936・#2248）。
    const std::int32_t wider = std::max<std::int32_t>(digits - gutter_base_digits, 0);
    const auto gutter_dips = static_cast<std::int32_t>(
        static_cast<float>(gutter_width_dips + wider * gutter_digit_dips) *
            font_size_ratio(font_size) +
        0.5F);
    const std::int32_t line_height = std::max(to_pixels(line_dips, dpi), 1);
    const std::int32_t gutter = std::clamp(to_pixels(gutter_dips, dpi), 0, std::max(width, 0));
    const auto padding_dips = static_cast<std::int32_t>(
        static_cast<float>(body_left_padding_dips) * font_size_ratio(font_size) + 0.5F);
    const auto content_left =
        std::min(band.left + gutter + to_pixels(padding_dips, dpi), band.right);
    const std::int32_t rows = std::max((band.bottom - first) / line_height, 0);
    return BodyLayout{.band = band,
                      .gutter = LayoutRect{band.left, first, band.left + gutter, band.bottom},
                      .content = LayoutRect{content_left, first, band.right, band.bottom},
                      .line_height = line_height,
                      .caret_width = to_pixels(caret_width_dips, dpi),
                      .visible_lines = static_cast<std::size_t>(rows)};
}

LayoutRect body_line_rect(const BodyLayout &layout, std::size_t index) noexcept
{
    const std::int32_t top =
        layout.content.top + layout.line_height * static_cast<std::int32_t>(index);
    return LayoutRect{layout.band.left, top, layout.band.right, top + layout.line_height};
}
} // namespace nenenib::core
