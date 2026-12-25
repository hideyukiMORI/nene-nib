// Vim のモードの鍵の問いの面の配置と表の字（ADR 0210・#2476）。
#include "VimKeysPanel.hpp"

#include "DevicePixels.hpp"
#include "UiTexts.hpp"
#include "VimKeyRows.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>

namespace nenenib::core
{
namespace
{
constexpr std::int32_t card_width_dips = 624;
// 帯がこれより狭ければ左右の余白を詰める（最小の窓は 360 DIP）。
constexpr std::int32_t narrow_below_dips = 480;
constexpr std::int32_t margin_dips = 16;
constexpr std::int32_t narrow_margin_dips = 6;
// 右の余白は × の置き場を兼ねるので、狭くても詰めない（字と × が重ならない）。
constexpr std::int32_t side_dips = 36;
constexpr std::int32_t narrow_side_dips = 12;
constexpr std::int32_t top_dips = 20;
constexpr std::int32_t bottom_dips = 16;
constexpr std::int32_t short_edge_dips = 8;
constexpr std::int32_t close_dips = 28;
constexpr std::int32_t close_inset_dips = 4;
constexpr std::int32_t text_gap_dips = 8;
constexpr std::int32_t table_gap_dips = 14;
constexpr std::int32_t column_gap_dips = 16;
constexpr std::int32_t narrow_column_gap_dips = 10;
constexpr std::int32_t button_height_dips = 30;
constexpr std::int32_t button_padding_dips = 16;
constexpr std::int32_t button_gap_dips = 10;
constexpr std::int32_t scroll_line_dips = 24;

[[nodiscard]] bool is_narrow(const LayoutRect &area, std::uint32_t dpi) noexcept
{
    return to_dips(width_of(area), dpi) < narrow_below_dips;
}

[[nodiscard]] std::int32_t card_width(const LayoutRect &area, std::uint32_t dpi) noexcept
{
    const auto margin = to_pixels(is_narrow(area, dpi) ? narrow_margin_dips : margin_dips, dpi);
    return std::max(0, std::min(to_pixels(card_width_dips, dpi), width_of(area) - (margin * 2)));
}

// ボタンの箱の幅と、横に並ぶか。
[[nodiscard]] std::array<std::int32_t, 2>
button_widths(const VimKeysLayoutRequest &request) noexcept
{
    const auto padding = to_pixels(button_padding_dips, request.dpi) * 2;
    return {std::min(request.buttons[0] + padding, request.columns.text),
            std::min(request.buttons[1] + padding, request.columns.text)};
}

// ボタンの帯（下の余白の上）。buttons を置いて、帯の上端を返す。
std::int32_t place_buttons(VimKeysLayout &layout, const VimKeysLayoutRequest &request,
                           const LayoutRect &inner) noexcept
{
    const auto dpi = request.dpi;
    const auto height = to_pixels(button_height_dips, dpi);
    const auto gap = to_pixels(button_gap_dips, dpi);
    const auto widths = button_widths(request);
    if (widths[0] + gap + widths[1] <= width_of(inner))
    {
        const auto top = inner.bottom - height;
        const auto split = inner.right - widths[1];
        layout.buttons[1] = LayoutRect{split, top, inner.right, inner.bottom};
        layout.buttons[0] = LayoutRect{split - gap - widths[0], top, split - gap, inner.bottom};
        return top;
    }
    const auto lower = inner.bottom - height;
    const auto upper = lower - gap - height;
    layout.buttons[1] = LayoutRect{inner.left, lower, inner.right, inner.bottom};
    layout.buttons[0] = LayoutRect{inner.left, upper, inner.right, upper + height};
    return upper;
}

[[nodiscard]] std::int32_t button_band(const VimKeysLayoutRequest &request) noexcept
{
    const auto widths = button_widths(request);
    const auto gap = to_pixels(button_gap_dips, request.dpi);
    const auto height = to_pixels(button_height_dips, request.dpi);
    return widths[0] + gap + widths[1] <= request.columns.text ? height : (height * 2) + gap;
}

// 字の全部の高さ（送りの無い形）。
[[nodiscard]] std::int32_t content_height(const VimKeysLayoutRequest &request) noexcept
{
    const auto &heights = request.heights;
    const auto text = to_pixels(text_gap_dips, request.dpi);
    const auto table = to_pixels(table_gap_dips, request.dpi);
    const auto padding = to_pixels(vim_keys_row_padding_dips, request.dpi) * 2;
    auto total = heights.title + text + heights.description + table + heights.header + padding;
    for (const auto row : heights.rows)
    {
        total += row + padding;
    }
    return total + table + heights.lost + text + heights.escape;
}

// 送った所から順に積む。
void place_content(VimKeysLayout &layout, const VimKeysLayoutRequest &request) noexcept
{
    const auto &heights = request.heights;
    const auto dpi = request.dpi;
    const auto left = layout.clip.left;
    const auto right = layout.clip.right;
    auto top = layout.clip.top - layout.scroll;
    const auto placed = [&top, left, right](std::int32_t height, std::int32_t after)
    {
        const LayoutRect box{left, top, right, top + height};
        top += height + after;
        return box;
    };
    const auto padding = to_pixels(vim_keys_row_padding_dips, dpi) * 2;
    layout.title = placed(heights.title, to_pixels(text_gap_dips, dpi));
    layout.description = placed(heights.description, to_pixels(table_gap_dips, dpi));
    layout.header = placed(heights.header + padding, 0);
    for (std::size_t index = 0; index < layout.rows.size(); ++index)
    {
        layout.rows.at(index) = placed(heights.rows.at(index) + padding, 0);
    }
    top += to_pixels(table_gap_dips, dpi);
    layout.lost = placed(heights.lost, to_pixels(text_gap_dips, dpi));
    layout.escape = placed(heights.escape, 0);
}
} // namespace

VimKeysColumns vim_keys_columns(const LayoutRect &area, std::uint32_t dpi,
                                std::int32_t key_width) noexcept
{
    const bool narrow = is_narrow(area, dpi);
    const auto sides =
        to_pixels(narrow ? narrow_side_dips : side_dips, dpi) + to_pixels(side_dips, dpi);
    const auto text = std::max(0, card_width(area, dpi) - sides);
    const auto gap = to_pixels(narrow ? narrow_column_gap_dips : column_gap_dips, dpi);
    const auto key = std::min(key_width, text / 3);
    return VimKeysColumns{text, key, std::max(0, (text - key - (gap * 2)) / 2), gap};
}

VimKeysLayout vim_keys_layout(const VimKeysLayoutRequest &request) noexcept
{
    const auto dpi = request.dpi;
    const auto &area = request.area;
    const auto content = content_height(request);
    const auto fixed = button_band(request) + to_pixels(table_gap_dips, dpi);
    const auto room = std::max(0, height_of(area));
    const auto edges = to_pixels(top_dips, dpi) + to_pixels(bottom_dips, dpi);
    // 収まらない窓では、上下の余白を先に詰めて字に回す。
    const bool fits = content + fixed + edges <= room;
    const auto above = to_pixels(fits ? top_dips : short_edge_dips, dpi);
    const auto below = to_pixels(fits ? bottom_dips : short_edge_dips, dpi);
    const auto height = std::min(room, content + fixed + above + below);
    const auto width = card_width(area, dpi);
    VimKeysLayout layout{};
    layout.dpi = dpi;
    layout.columns = request.columns;
    layout.veil = area;
    const auto left = area.left + ((width_of(area) - width) / 2);
    const auto top = area.top + ((room - height) / 2);
    layout.card = LayoutRect{left, top, left + width, top + height};
    const auto inset = to_pixels(close_inset_dips, dpi);
    const auto close = to_pixels(close_dips, dpi);
    layout.close = LayoutRect{layout.card.right - inset - close, top + inset,
                              layout.card.right - inset, top + inset + close};
    const auto right = layout.card.right - to_pixels(side_dips, dpi);
    const LayoutRect inner{right - request.columns.text, top + above, right,
                           layout.card.bottom - below};
    const auto band = place_buttons(layout, request, inner);
    const auto gap = to_pixels(fits ? table_gap_dips : short_edge_dips, dpi);
    layout.clip = LayoutRect{inner.left, inner.top, inner.right, std::max(inner.top, band - gap)};
    layout.scroll_limit = std::max(0, content - height_of(layout.clip));
    layout.scroll = std::clamp(request.scroll, 0, layout.scroll_limit);
    place_content(layout, request);
    return layout;
}

LayoutRect vim_keys_cell(const VimKeysLayout &layout, const LayoutRect &row,
                         std::size_t column) noexcept
{
    const auto &columns = layout.columns;
    const auto padding = to_pixels(vim_keys_row_padding_dips, layout.dpi);
    const auto place = static_cast<std::int32_t>(column);
    const auto left = place == 0 ? row.left
                                 : row.left + columns.key + columns.gap +
                                       ((place - 1) * (columns.meaning + columns.gap));
    const auto width = place == 0 ? columns.key : columns.meaning;
    return LayoutRect{left, row.top + padding, left + width, row.bottom - padding};
}

VimKeysPart vim_keys_hit(const VimKeysLayout &layout, std::int32_t x, std::int32_t y) noexcept
{
    if (contains(layout.close, x, y))
    {
        return VimKeysPart::close;
    }
    if (contains(layout.buttons[0], x, y))
    {
        return VimKeysPart::vim_button;
    }
    if (contains(layout.buttons[1], x, y))
    {
        return VimKeysPart::windows_button;
    }
    return contains(layout.card, x, y) ? VimKeysPart::card : VimKeysPart::outside;
}

std::int32_t vim_keys_scrolled(const VimKeysLayout &layout, std::int32_t from,
                               std::int32_t lines) noexcept
{
    const auto moved = from + (lines * to_pixels(scroll_line_dips, layout.dpi));
    return std::clamp(moved, 0, layout.scroll_limit);
}

std::int32_t vim_keys_paged(const VimKeysLayout &layout, std::int32_t from, bool down) noexcept
{
    const auto page = height_of(layout.clip);
    return std::clamp(down ? from + page : from - page, 0, layout.scroll_limit);
}

std::string vim_key_label(std::size_t row, DisplayLanguage language)
{
    const auto &binding = vim_key_rows.at(row).binding;
    if (binding.has_value())
    {
        return key_chord_label(binding.value().first);
    }
    // 鍵の表の外の 2 行は、最後が日本語入力、その前が Tab。
    return row + 1 == vim_key_rows.size()
               ? std::string(ui_text(UiMessage::vim_keys_ime, language))
               : key_chord_label(KeyChord{false, false, OperationKey::tab});
}
} // namespace nenenib::core
