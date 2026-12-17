#include "CompletionPainter.hpp"

#include "CompletionFace.hpp"
#include "CompletionKinds.hpp"
#include "CompletionNote.hpp"
#include "DevicePixels.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "PaletteRowKey.hpp"
#include "Utf16.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::ui::win32
{
namespace
{
constexpr float full_channel = 255.0F;
// 面と同じ角丸（Ctrl+P の面 10 DIP・選んだ行 6 DIP）と、選んだ行の地の左右の内側。
constexpr float panel_radius_dips = 10.0F;
constexpr float row_radius_dips = 6.0F;
constexpr std::int32_t row_inset_dips = 4;

[[nodiscard]] D2D1_COLOR_F to_color(core::RgbColor color) noexcept
{
    return D2D1::ColorF(static_cast<float>(color.red) / full_channel,
                        static_cast<float>(color.green) / full_channel,
                        static_cast<float>(color.blue) / full_channel, 1.0F);
}

[[nodiscard]] D2D1_RECT_F to_rect(const core::LayoutRect &area) noexcept
{
    return D2D1::RectF(static_cast<float>(area.left), static_cast<float>(area.top),
                       static_cast<float>(area.right), static_cast<float>(area.bottom));
}

// 補足（右寄せ）の文字組み（#2267）。入り切らなければ後ろを文字単位の「…」で切り、頭を残す（右
// 寄せの字組みを左の縁で切って字の欠片を出さない）。欄の幅が「…」に満たなければ作らない（描か
// ない）。
[[nodiscard]] bool trailing_trimmed(IDWriteFactory &dwrite, IDWriteTextFormat &format,
                                    IDWriteTextLayout &layout, const core::LayoutRect &area)
{
    Microsoft::WRL::ComPtr<IDWriteInlineObject> sign;
    DWRITE_INLINE_OBJECT_METRICS metrics{};
    const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    return SUCCEEDED(layout.SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING)) &&
           SUCCEEDED(layout.SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)) &&
           SUCCEEDED(dwrite.CreateEllipsisTrimmingSign(&format, sign.GetAddressOf())) &&
           SUCCEEDED(layout.SetTrimming(&trimming, sign.Get())) &&
           SUCCEEDED(sign->GetMetrics(&metrics)) &&
           metrics.width <= static_cast<float>(core::width_of(area));
}

// 名前の中のバイト位置 → UTF-16 の位置（DirectWrite の範囲）。読めない名前は値なし。
[[nodiscard]] std::optional<UINT32> utf16_at(std::string_view text, core::Offset at)
{
    const auto length = core::utf16_length(text.substr(0, std::min(at.value, text.size())));
    return length.has_value() ? std::optional{static_cast<UINT32>(length.value())} : std::nullopt;
}

[[nodiscard]] std::optional<DWRITE_TEXT_RANGE> utf16_range(std::string_view text,
                                                           const core::OffsetRange &range)
{
    const auto begin = utf16_at(text, range.begin);
    const auto end = utf16_at(text, range.end);
    return begin.has_value() && end.has_value() && end.value() > begin.value()
               ? std::optional{DWRITE_TEXT_RANGE{begin.value(), end.value() - begin.value()}}
               : std::nullopt;
}

template <typename Value> void append_bytes(std::string &out, Value value)
{
    const auto bytes = std::bit_cast<std::array<char, sizeof(Value)>>(value);
    out.append(bytes.data(), bytes.size());
}

// 2 つ目の保持（marks_）の鍵の文字列の頭の印。当たった字を太字にした名前と、説明の欄の折り返す文。
constexpr char marked_tag = 'm';
constexpr char wrapped_tag = 'w';

// 文字組みの高さ（物理画素・切り上げ）。無ければ 0。
[[nodiscard]] std::int32_t height_of_text(IDWriteTextLayout *layout)
{
    DWRITE_TEXT_METRICS metrics{};
    if (layout == nullptr || FAILED(layout->GetMetrics(&metrics)))
    {
        return 0;
    }
    return static_cast<std::int32_t>(std::ceil(metrics.height));
}
} // namespace

CompletionPainter::CompletionPainter(ID2D1RenderTarget &target, ID2D1SolidColorBrush &brush,
                                     const ContextMenuText &text,
                                     CompletionLayouts &layouts) noexcept
    : target_(target), brush_(brush), text_(text), layouts_(layouts.rows()), marks_(layouts.marks())
{
}

float CompletionPainter::scaled(float dips) const noexcept
{
    return dips * static_cast<float>(text_.dpi) / static_cast<float>(core::reference_dpi);
}

void CompletionPainter::fill_panel(const core::LayoutRect &area, const core::Palette &palette)
{
    const auto panel =
        D2D1::RoundedRect(to_rect(area), scaled(panel_radius_dips), scaled(panel_radius_dips));
    brush_.SetColor(to_color(palette.panel));
    target_.FillRoundedRectangle(panel, &brush_);
    brush_.SetColor(to_color(palette.panel_border));
    target_.DrawRoundedRectangle(panel, &brush_, scaled(1.0F));
}

void CompletionPainter::paint(const application::CompletionView &view,
                              const core::CompletionFaceLayout &layout,
                              const core::Palette &palette, const core::SyntaxPalette &body)
{
    fill_panel(layout.panel, palette);
    const auto inset = core::to_pixels(row_inset_dips, text_.dpi);
    const std::size_t count = std::min(layout.rows, view.rows.size() - layout.first);
    for (std::size_t index = 0; index < count; ++index)
    {
        const std::size_t shown = layout.first + index;
        if (view.selected == shown)
        {
            const auto row = core::completion_face_row(layout, index);
            const core::LayoutRect chosen{row.left + inset, row.top, row.right - inset, row.bottom};
            brush_.SetColor(to_color(palette.current_line));
            target_.FillRoundedRectangle(D2D1::RoundedRect(to_rect(chosen), scaled(row_radius_dips),
                                                           scaled(row_radius_dips)),
                                         &brush_);
            frame(chosen, palette.text);
        }
        paint_row(view.rows.at(shown), layout, index, Colors{palette, body});
    }
}

void CompletionPainter::frame(const core::LayoutRect &area, core::RgbColor color)
{
    const float half = scaled(1.0F) / 2.0F;
    auto box = to_rect(area);
    box.left += half;
    box.top += half;
    box.right -= half;
    box.bottom -= half;
    brush_.SetColor(to_color(color));
    target_.DrawRoundedRectangle(
        D2D1::RoundedRect(box, scaled(row_radius_dips), scaled(row_radius_dips)), &brush_,
        scaled(1.0F));
}

void CompletionPainter::paint_row(const application::CompletionRowView &row,
                                  const core::CompletionFaceLayout &layout, std::size_t index,
                                  Colors colors)
{
    const core::Palette &palette = colors.first;
    const core::SyntaxPalette &body = colors.second;
    write(core::completion_kind_word(row.kind), TextStyle{text_.key, PaletteTextRole::plain},
          core::completion_face_mark(layout, index), core::completion_kind_color(body, row.kind));
    write_label(row, core::completion_face_label(layout, index), palette);
    if (layout.detailed && !row.detail.empty())
    {
        write(row.detail, TextStyle{text_.key, PaletteTextRole::trailing},
              core::completion_face_detail(layout, index), palette.muted);
    }
}

// 名前。当たった字があれば、太字にした文字組み（保持の鍵に範囲を畳む）を text で描き、当たった字の
// 所だけを切り抜いて accent で描き重ねる（色ごとの筆を文字組みに焼かない・保持を色に依らせない）。
void CompletionPainter::write_label(const application::CompletionRowView &row,
                                    const core::LayoutRect &area, const core::Palette &palette)
{
    if (row.hits.empty())
    {
        write(row.label, TextStyle{text_.name, PaletteTextRole::plain}, area, palette.text);
        return;
    }
    marked_key_.assign(1, marked_tag);
    append_bytes(marked_key_, row.label.size());
    marked_key_.append(row.label);
    for (const core::OffsetRange &hit : row.hits)
    {
        append_bytes(marked_key_, hit.begin.value);
        append_bytes(marked_key_, hit.end.value);
    }
    const auto layout = marks_.obtain(
        PaletteRowKey{text_.name, PaletteTextRole::plain, marked_key_, area, text_.dpi},
        [&] { return marked(row, area); });
    if (layout == nullptr)
    {
        return;
    }
    draw(*layout.Get(), area, palette.text);
    for (const core::OffsetRange &hit : row.hits)
    {
        const auto range = utf16_range(row.label, hit);
        if (range.has_value())
        {
            accent(*layout.Get(), range.value(), area, palette.accent);
        }
    }
}

// 文字組みの range の字の所だけを切り抜いて color で描き重ねる。
void CompletionPainter::accent(IDWriteTextLayout &layout, DWRITE_TEXT_RANGE range,
                               const core::LayoutRect &area, core::RgbColor color)
{
    std::array<DWRITE_HIT_TEST_METRICS, 4> metrics{};
    UINT32 count = 0;
    if (FAILED(layout.HitTestTextRange(range.startPosition, range.length,
                                       static_cast<float>(area.left), static_cast<float>(area.top),
                                       metrics.data(), static_cast<UINT32>(metrics.size()),
                                       &count)))
    {
        return;
    }
    for (std::size_t part = 0; part < std::min<std::size_t>(count, metrics.size()); ++part)
    {
        const auto &box = metrics.at(part);
        target_.PushAxisAlignedClip(D2D1::RectF(box.left, static_cast<float>(area.top),
                                                box.left + box.width,
                                                static_cast<float>(area.bottom)),
                                    D2D1_ANTIALIAS_MODE_ALIASED);
        draw(layout, area, color);
        target_.PopAxisAlignedClip();
    }
}

core::LayoutRect CompletionPainter::paint_note(const application::CompletionNoteView &note,
                                               const core::CompletionNoteLayout &layout,
                                               const core::Palette &palette)
{
    const auto widest = core::completion_note_inner(layout.area, text_.dpi);
    const auto detail =
        note.detail.empty() ? PaletteRowLayouts::TextLayout{} : wrapped(note.detail, widest);
    const auto documentation = note.documentation.empty() ? PaletteRowLayouts::TextLayout{}
                                                          : wrapped(note.documentation, widest);
    const auto rule_gap = core::to_pixels(core::completion_note_rule_gap_dips, text_.dpi);
    const auto rule = core::to_pixels(1, text_.dpi);
    const auto detail_height = height_of_text(detail.Get());
    const auto split = detail != nullptr && documentation != nullptr ? (rule_gap * 2) + rule : 0;
    const auto panel = core::completion_note_panel(layout, detail_height + split +
                                                               height_of_text(documentation.Get()));
    fill_panel(panel, palette);
    const auto inner = core::completion_note_inner(panel, text_.dpi);
    target_.PushAxisAlignedClip(to_rect(inner), D2D1_ANTIALIAS_MODE_ALIASED);
    if (detail != nullptr)
    {
        draw(*detail.Get(), inner, palette.text);
    }
    if (split != 0)
    {
        const auto top = inner.top + detail_height + rule_gap;
        brush_.SetColor(to_color(palette.panel_border));
        target_.FillRectangle(to_rect(core::LayoutRect{inner.left, top, inner.right, top + rule}),
                              &brush_);
    }
    if (documentation != nullptr)
    {
        const auto top = inner.top + detail_height + split;
        draw(*documentation.Get(), core::LayoutRect{inner.left, top, inner.right, inner.bottom},
             palette.text);
    }
    target_.PopAxisAlignedClip();
    return panel;
}

void CompletionPainter::write(std::string_view text, TextStyle style, const core::LayoutRect &area,
                              core::RgbColor color)
{
    const auto layout =
        layouts_.obtain(PaletteRowKey{style.first, style.second, text, area, text_.dpi},
                        [&] { return made(text, style, area); });
    if (layout == nullptr)
    {
        return;
    }
    draw(*layout.Get(), area, color);
}

void CompletionPainter::draw(IDWriteTextLayout &layout, const core::LayoutRect &area,
                             core::RgbColor color)
{
    brush_.SetColor(to_color(color));
    target_.DrawTextLayout(
        D2D1::Point2F(static_cast<float>(area.left), static_cast<float>(area.top)), &layout,
        &brush_, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

// 当たった字を太字にした名前の文字組み。読めない範囲は太字にしない。
PaletteRowLayouts::TextLayout CompletionPainter::marked(const application::CompletionRowView &row,
                                                        const core::LayoutRect &area) const
{
    auto layout = made(row.label, TextStyle{text_.name, PaletteTextRole::plain}, area);
    if (layout == nullptr)
    {
        return nullptr;
    }
    for (const core::OffsetRange &hit : row.hits)
    {
        const auto range = utf16_range(row.label, hit);
        if (range.has_value() &&
            FAILED(layout->SetFontWeight(DWRITE_FONT_WEIGHT_BOLD, range.value())))
        {
            return nullptr;
        }
    }
    return layout;
}

// 説明の欄の折り返す文（欄の内側の幅で折り返し、上に寄せる）。保持の鍵は印の 1 バイトと文。
PaletteRowLayouts::TextLayout CompletionPainter::wrapped(std::string_view text,
                                                         const core::LayoutRect &area)
{
    marked_key_.assign(1, wrapped_tag);
    marked_key_.append(text);
    return marks_.obtain(
        PaletteRowKey{text_.name, PaletteTextRole::plain, marked_key_, area, text_.dpi},
        [&]
        {
            auto layout = made(text, TextStyle{text_.name, PaletteTextRole::plain}, area);
            return layout != nullptr &&
                           SUCCEEDED(layout->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP)) &&
                           SUCCEEDED(layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR))
                       ? layout
                       : nullptr;
        });
}

PaletteRowLayouts::TextLayout CompletionPainter::made(std::string_view text, TextStyle style,
                                                      const core::LayoutRect &area) const
{
    const std::wstring wide = core::to_utf16(text).value_or(std::wstring{});
    PaletteRowLayouts::TextLayout layout;
    if (text_.dwrite == nullptr || style.first == nullptr ||
        FAILED(text_.dwrite->CreateTextLayout(wide.c_str(), static_cast<UINT32>(wide.size()),
                                              style.first, static_cast<float>(core::width_of(area)),
                                              static_cast<float>(core::height_of(area)),
                                              layout.GetAddressOf())))
    {
        return nullptr;
    }
    switch (style.second)
    {
    case PaletteTextRole::plain:
    case PaletteTextRole::trimmed:
        return layout;
    case PaletteTextRole::trailing:
        return trailing_trimmed(*text_.dwrite, *style.first, *layout.Get(), area) ? layout
                                                                                  : nullptr;
    }
    std::unreachable();
}
} // namespace nenenib::ui::win32
