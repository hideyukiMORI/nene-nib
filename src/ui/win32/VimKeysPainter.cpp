// Vim のモードの鍵の問いの面の描画（ADR 0210 の決定 6・#2476）。
#include "VimKeysPainter.hpp"

#include "DevicePixels.hpp"
#include "PaletteRowKey.hpp"
#include "PaletteTextRole.hpp"
#include "UiTexts.hpp"
#include "Utf16.hpp"
#include "VimKeyRows.hpp"
#include "VimKeysColumns.hpp"
#include "VimKeysHeights.hpp"
#include "VimKeysLayoutRequest.hpp"
#include "VimKeysPanel.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace nenenib::ui::win32
{
namespace
{
constexpr float full_channel = 255.0F;
// 幕の濃さ（採用案の絵と同じ・title_bar の色）。
constexpr float veil_alpha = 0.55F;
constexpr std::int32_t unlimited_width = 4096;
constexpr std::int32_t unlimited_height = 4096;
constexpr float radius_dips = 6.0F;
constexpr float glyph_half_dips = 4.5F;
constexpr float glyph_stroke_dips = 1.25F;
constexpr std::int32_t scroll_width_dips = 4;
constexpr std::int32_t scroll_right_dips = 8;
constexpr std::int32_t scroll_smallest_dips = 12;

[[nodiscard]] D2D1_COLOR_F to_color(core::RgbColor color, float alpha = 1.0F) noexcept
{
    return D2D1::ColorF(static_cast<float>(color.red) / full_channel,
                        static_cast<float>(color.green) / full_channel,
                        static_cast<float>(color.blue) / full_channel, alpha);
}

[[nodiscard]] D2D1_RECT_F to_rect(const core::LayoutRect &area) noexcept
{
    return D2D1::RectF(static_cast<float>(area.left), static_cast<float>(area.top),
                       static_cast<float>(area.right), static_cast<float>(area.bottom));
}

[[nodiscard]] core::UiMessage escape_message(const application::VimKeysQuestion &question) noexcept
{
    return question.from_settings ? core::UiMessage::vim_keys_escape_keeps
                                  : core::UiMessage::vim_keys_escape_asks;
}

constexpr std::array<core::UiMessage, 3> header_messages{core::UiMessage::vim_keys_column_key,
                                                         core::UiMessage::vim_keys_column_vim,
                                                         core::UiMessage::vim_keys_column_windows};
} // namespace

VimKeysPainter::VimKeysPainter(ID2D1RenderTarget &target, ID2D1SolidColorBrush &brush,
                               const SettingsPanelText &text, PaletteRowLayouts &layouts) noexcept
    : target_(target), brush_(brush), text_(text), layouts_(layouts)
{
}

float VimKeysPainter::scaled(float dips) const noexcept
{
    return dips * static_cast<float>(text_.dpi) / static_cast<float>(core::reference_dpi);
}

std::string_view VimKeysPainter::said(core::UiMessage message) const noexcept
{
    return core::ui_text(message, text_.language);
}

core::VimKeysLayout VimKeysPainter::arranged(const application::VimKeysQuestion &question,
                                             const core::LayoutRect &area) const
{
    auto key_width = width(said(core::UiMessage::vim_keys_column_key), text_.heading);
    for (std::size_t row = 0; row < core::vim_key_rows.size(); ++row)
    {
        key_width =
            std::max(key_width, width(core::vim_key_label(row, text_.language), text_.label));
    }
    const auto columns = core::vim_keys_columns(area, text_.dpi, key_width);
    core::VimKeysHeights heights{};
    heights.title = height(said(core::UiMessage::vim_keys_title), text_.title, columns.text);
    heights.description =
        height(said(core::UiMessage::vim_keys_description), text_.value, columns.text);
    heights.header = std::max({height(said(header_messages[0]), text_.heading, columns.key),
                               height(said(header_messages[1]), text_.heading, columns.meaning),
                               height(said(header_messages[2]), text_.heading, columns.meaning)});
    for (std::size_t row = 0; row < core::vim_key_rows.size(); ++row)
    {
        const auto &meaning = core::vim_key_rows.at(row);
        heights.rows.at(row) =
            std::max({height(core::vim_key_label(row, text_.language), text_.label, columns.key),
                      height(said(meaning.in_vim), text_.value, columns.meaning),
                      height(said(meaning.in_windows), text_.value, columns.meaning)});
    }
    heights.lost = height(said(core::UiMessage::vim_keys_lost), text_.note, columns.text);
    heights.escape = height(said(escape_message(question)), text_.note, columns.text);
    const std::array<std::int32_t, 2> buttons{
        width(said(core::UiMessage::settings_vim_keys_vim), text_.label),
        width(said(core::UiMessage::settings_vim_keys_windows), text_.label)};
    return core::vim_keys_layout(
        core::VimKeysLayoutRequest{area, text_.dpi, columns, heights, buttons, question.scroll});
}

void VimKeysPainter::paint(const application::VimKeysQuestion &question,
                           const core::VimKeysLayout &layout, const core::Palette &palette)
{
    palette_ = palette;
    brush_.SetColor(to_color(palette_.title_bar, veil_alpha));
    target_.FillRectangle(to_rect(layout.veil), &brush_);
    fill_rounded(layout.card, palette_.panel);
    outline(layout.card, palette_.panel_border);
    target_.PushAxisAlignedClip(to_rect(layout.clip), D2D1_ANTIALIAS_MODE_ALIASED);
    write(said(core::UiMessage::vim_keys_title), text_.title, layout.title, palette_.text);
    write(said(core::UiMessage::vim_keys_description), text_.value, layout.description,
          palette_.muted);
    paint_table(question, layout);
    write(said(core::UiMessage::vim_keys_lost), text_.note, layout.lost, palette_.muted);
    write(said(escape_message(question)), text_.note, layout.escape, palette_.muted);
    target_.PopAxisAlignedClip();
    paint_scroll(layout);
    paint_close(layout.close);
    paint_buttons(question, layout);
}

// 焦点のボタンの側の列を明るく見せる（どちらを選ぶと何になるかを目で追える）。
void VimKeysPainter::paint_table(const application::VimKeysQuestion &question,
                                 const core::VimKeysLayout &layout)
{
    const bool windows = core::follows_windows_keys(question.focused);
    const auto vim_ink = windows ? palette_.muted : palette_.text;
    const auto windows_ink = windows ? palette_.text : palette_.muted;
    const std::array<core::RgbColor, 3> inks{palette_.muted, vim_ink, windows_ink};
    const auto line = core::to_pixels(1, text_.dpi);
    for (std::size_t column = 0; column < header_messages.size(); ++column)
    {
        write(said(header_messages.at(column)), text_.heading,
              core::vim_keys_cell(layout, layout.header, column), inks.at(column));
    }
    for (std::size_t row = 0; row < layout.rows.size(); ++row)
    {
        const auto &box = layout.rows.at(row);
        const auto &meaning = core::vim_key_rows.at(row);
        fill(core::LayoutRect{box.left, box.top, box.right, box.top + line}, palette_.panel_border);
        write(core::vim_key_label(row, text_.language), text_.label,
              core::vim_keys_cell(layout, box, 0), palette_.text);
        write(said(meaning.in_vim), text_.value, core::vim_keys_cell(layout, box, 1), vim_ink);
        write(said(meaning.in_windows), text_.value, core::vim_keys_cell(layout, box, 2),
              windows_ink);
    }
    const auto &last = layout.rows.back();
    fill(core::LayoutRect{last.left, last.bottom, last.right, last.bottom + line},
         palette_.panel_border);
}

void VimKeysPainter::paint_buttons(const application::VimKeysQuestion &question,
                                   const core::VimKeysLayout &layout)
{
    const bool windows = core::follows_windows_keys(question.focused);
    paint_button(said(core::UiMessage::settings_vim_keys_vim), layout.buttons[0], !windows);
    paint_button(said(core::UiMessage::settings_vim_keys_windows), layout.buttons[1], windows);
}

void VimKeysPainter::paint_button(std::string_view label, const core::LayoutRect &box, bool focused)
{
    if (focused)
    {
        fill_rounded(box, palette_.accent);
    }
    outline(box, focused ? palette_.text : palette_.panel_border);
    const auto across = std::max(0, core::width_of(box) - width(label, text_.label));
    const auto down =
        std::max(0, core::height_of(box) - height(label, text_.label, unlimited_width));
    write(label, text_.label,
          core::LayoutRect{box.left + (across / 2), box.top + (down / 2), box.right, box.bottom},
          focused ? palette_.on_accent : palette_.text);
}

void VimKeysPainter::paint_close(const core::LayoutRect &box)
{
    const float x = static_cast<float>(box.left + box.right) / 2.0F;
    const float y = static_cast<float>(box.top + box.bottom) / 2.0F;
    const float half = scaled(glyph_half_dips);
    brush_.SetColor(to_color(palette_.muted));
    target_.DrawLine(D2D1::Point2F(x - half, y - half), D2D1::Point2F(x + half, y + half), &brush_,
                     scaled(glyph_stroke_dips));
    target_.DrawLine(D2D1::Point2F(x - half, y + half), D2D1::Point2F(x + half, y - half), &brush_,
                     scaled(glyph_stroke_dips));
}

void VimKeysPainter::paint_scroll(const core::VimKeysLayout &layout)
{
    // × の下から描く（× と重ならない）。
    const auto first = std::max(layout.clip.top, layout.close.bottom);
    const auto track = layout.clip.bottom - first;
    if (layout.scroll_limit <= 0 || track <= 0)
    {
        return;
    }
    const auto content = track + layout.scroll_limit;
    const auto thumb = std::min(
        track, std::max(core::to_pixels(scroll_smallest_dips, text_.dpi), track * track / content));
    const auto top = first + ((track - thumb) * layout.scroll / layout.scroll_limit);
    const auto right = layout.card.right - core::to_pixels(scroll_right_dips, text_.dpi);
    fill(core::LayoutRect{right - core::to_pixels(scroll_width_dips, text_.dpi), top, right,
                          top + thumb},
         palette_.muted);
}

PaletteRowLayouts::TextLayout
VimKeysPainter::composed(std::string_view text, IDWriteTextFormat *format, std::int32_t limit) const
{
    return layouts_.obtain(
        PaletteRowKey{format, PaletteTextRole::plain, text,
                      core::LayoutRect{0, 0, limit, unlimited_height}, text_.dpi},
        [&]() -> PaletteRowLayouts::TextLayout
        {
            const std::wstring wide = core::to_utf16(text).value_or(std::wstring{});
            PaletteRowLayouts::TextLayout made;
            if (text_.dwrite == nullptr || format == nullptr ||
                FAILED(text_.dwrite->CreateTextLayout(
                    wide.c_str(), static_cast<UINT32>(wide.size()), format,
                    static_cast<float>(limit), static_cast<float>(unlimited_height),
                    made.GetAddressOf())) ||
                FAILED(made->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR)) ||
                FAILED(made->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP)))
            {
                return nullptr;
            }
            return made;
        });
}

std::int32_t VimKeysPainter::width(std::string_view text, IDWriteTextFormat *format) const
{
    const auto shown = composed(text, format, unlimited_width);
    DWRITE_TEXT_METRICS metrics{};
    if (shown == nullptr || FAILED(shown->GetMetrics(&metrics)))
    {
        return 0;
    }
    return static_cast<std::int32_t>(std::ceil(metrics.widthIncludingTrailingWhitespace));
}

std::int32_t VimKeysPainter::height(std::string_view text, IDWriteTextFormat *format,
                                    std::int32_t limit) const
{
    const auto shown = composed(text, format, limit);
    DWRITE_TEXT_METRICS metrics{};
    if (shown == nullptr || FAILED(shown->GetMetrics(&metrics)))
    {
        return 0;
    }
    return static_cast<std::int32_t>(std::ceil(metrics.height));
}

// area の左上から、area の幅で折り返して描く（高さは同じ幅で測ってあるので切れない）。
void VimKeysPainter::write(std::string_view text, IDWriteTextFormat *format,
                           const core::LayoutRect &area, core::RgbColor color)
{
    const auto shown = composed(text, format, core::width_of(area));
    if (shown == nullptr)
    {
        return;
    }
    brush_.SetColor(to_color(color));
    target_.DrawTextLayout(
        D2D1::Point2F(static_cast<float>(area.left), static_cast<float>(area.top)), shown.Get(),
        &brush_);
}

void VimKeysPainter::fill(const core::LayoutRect &area, core::RgbColor color)
{
    brush_.SetColor(to_color(color));
    target_.FillRectangle(to_rect(area), &brush_);
}

void VimKeysPainter::fill_rounded(const core::LayoutRect &area, core::RgbColor color)
{
    brush_.SetColor(to_color(color));
    target_.FillRoundedRectangle(
        D2D1::RoundedRect(to_rect(area), scaled(radius_dips), scaled(radius_dips)), &brush_);
}

// 1 DIP の枠（線の中心を半分だけ内側に置き、矩形の中に収める）。
void VimKeysPainter::outline(const core::LayoutRect &area, core::RgbColor color)
{
    const float half = scaled(1.0F) / 2.0F;
    auto box = to_rect(area);
    box.left += half;
    box.top += half;
    box.right -= half;
    box.bottom -= half;
    brush_.SetColor(to_color(color));
    target_.DrawRoundedRectangle(D2D1::RoundedRect(box, scaled(radius_dips), scaled(radius_dips)),
                                 &brush_, scaled(1.0F));
}
} // namespace nenenib::ui::win32
