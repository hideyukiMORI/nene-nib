#include "StartScreenPainter.hpp"

#include "AppIdentity.hpp"
#include "DevicePixels.hpp"
#include "DisplayText.hpp"
#include "EditorOperation.hpp"
#include "KeycapPainter.hpp"
#include "OperationTexts.hpp"
#include "PaletteRowKey.hpp"
#include "SaveState.hpp"
#include "StartEntryKind.hpp"
#include "TabTitle.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "Utf16.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace nenenib::ui::win32
{
namespace
{
constexpr float full_channel = 255.0F;
// 題は製品名で訳さない（decisions の追加の決め・名前は core::app_name の 1 か所・D90）。
// 見出しと「はじめる」の行の文は表示言語の表から引く（採用案の文
// docs/design/2026-10-28-start-screen-look.md・ADR 0123 の追補 2026-11-13・#1019）。
constexpr std::string_view selected_mark = "▸";
constexpr std::string_view ellipsis = "…";
// 場所の全文の幅を測る欄の幅（物理画素）。測る文字組みは省略の印を外すので、この幅を超える
// 全文も尻まで並び、幅と当たりは全文のもの（レビュー M2）。
constexpr std::int32_t measured_width = 8192;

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

// 欄 area の左から width と間 gap を空けた残り（名前の後ろの場所・補足の欄）。
[[nodiscard]] core::LayoutRect after(const core::LayoutRect &area, float width,
                                     std::int32_t gap) noexcept
{
    const auto left = area.left + static_cast<std::int32_t>(std::ceil(width)) + gap;
    return core::LayoutRect{std::min(left, area.right), area.top, area.right, area.bottom};
}

// 文字組みの 1 行目の baseline の、文字組みの上端からの高さ（物理画素・段落の縦の寄せを含む）。
// 測れなければ 0。
[[nodiscard]] float baseline_of(IDWriteTextLayout &layout) noexcept
{
    DWRITE_TEXT_METRICS metrics{};
    DWRITE_LINE_METRICS line{};
    UINT32 count = 0;
    if (FAILED(layout.GetMetrics(&metrics)) || FAILED(layout.GetLineMetrics(&line, 1, &count)) ||
        count != 1)
    {
        return 0.0F;
    }
    return metrics.top + line.baseline;
}

// 1 行の文字組みの幅（後ろの空白を含む・切り上げた物理画素）。測れなければ 0。
[[nodiscard]] std::int32_t whole_width(IDWriteTextLayout *layout) noexcept
{
    DWRITE_TEXT_METRICS metrics{};
    return layout != nullptr && SUCCEEDED(layout->GetMetrics(&metrics))
               ? static_cast<std::int32_t>(std::ceil(metrics.widthIncludingTrailingWhitespace))
               : 0;
}

// UTF-8 の先頭のバイトが表すコードポイントのバイト数。
[[nodiscard]] std::size_t utf8_length(unsigned char lead) noexcept
{
    if (lead < 0x80U)
    {
        return 1;
    }
    if (lead < 0xE0U)
    {
        return 2;
    }
    return lead < 0xF0U ? 3 : 4;
}

// UTF-8 の text で、UTF-16 の先頭 units 単位を越えた最初のコードポイントの境界のバイト位置。
[[nodiscard]] std::size_t byte_after_units(std::string_view text, std::size_t units) noexcept
{
    std::size_t byte = 0;
    std::size_t counted = 0;
    while (byte < text.size() && counted < units)
    {
        const auto length = utf8_length(static_cast<unsigned char>(text.at(byte)));
        byte = std::min(byte + length, text.size());
        // 4 バイトのコードポイントは UTF-16 で 2 単位（サロゲートの対）。
        counted += length == 4 ? 2U : 1U;
    }
    return byte;
}
} // namespace

StartScreenPainter::StartScreenPainter(ID2D1RenderTarget &target, ID2D1SolidColorBrush &brush,
                                       const StartScreenText &text,
                                       PaletteRowLayouts &layouts) noexcept
    : target_(target), brush_(brush), text_(text), layouts_(layouts)
{
}

void StartScreenPainter::paint(const application::StartScreenView &view,
                               const core::StartScreenLayout &layout, const core::Palette &palette,
                               const core::LayoutRect &clip)
{
    if (core::width_of(clip) <= 0 || core::height_of(clip) <= 0)
    {
        return;
    }
    target_.PushAxisAlignedClip(to_rect(clip), D2D1_ANTIALIAS_MODE_ALIASED);
    const auto title_width =
        write(core::app_name, {text_.title, PaletteTextRole::plain}, layout.title, palette.muted);
    paint_credit(layout, static_cast<std::int32_t>(std::ceil(title_width)), palette.muted);
    paint_headings(layout, palette);
    for (std::size_t index = 0; index < layout.rows.size() && index < view.entries.size(); ++index)
    {
        paint_row(view.entries.at(index), layout.rows.at(index), view.selected == index, palette);
    }
    paint_keys(view, layout, palette);
    target_.PopAxisAlignedClip();
}

void StartScreenPainter::paint_credit(const core::StartScreenLayout &layout,
                                      std::int32_t title_width, core::RgbColor color)
{
    // 版は題の右に 12 DIP 空けて見出しと同じ小さい書式で、署名は鍵の案内の下に同じ書式で。どれも
    // 1 行のまま測り、どこまで描くか（落とす順は署名 → 版）は core::start_credit の 1 本が決める。
    const auto version_area = core::start_version_area(layout.title, title_width, text_.dpi);
    const auto version = single_line(core::app_version(), version_area);
    const std::string copyright = core::app_copyright_line();
    const auto &lines = layout.signature;
    const auto signed_line = [&](std::string_view text, std::size_t at)
    {
        return lines.has_value() ? single_line(text, lines.value().at(at))
                                 : PaletteRowLayouts::TextLayout{};
    };
    const auto first = signed_line(copyright, 0);
    const auto second = signed_line(core::app_homepage, 1);
    const core::StartCreditWidths widths{title_width, whole_width(version.Get()),
                                         whole_width(first.Get()), whole_width(second.Get())};
    switch (core::start_credit(layout, text_.dpi, widths))
    {
    case core::StartCredit::none:
        return;
    case core::StartCredit::version:
        paint_version(layout.title, version_area, *version.Get(), color);
        return;
    case core::StartCredit::version_and_signature:
        paint_version(layout.title, version_area, *version.Get(), color);
        // start_credit は配置が署名の 2 行を置いたときだけこの値を返す。
        if (lines.has_value())
        {
            draw_at(*first.Get(), lines.value().at(0), 0.0F, color);
            draw_at(*second.Get(), lines.value().at(1), 0.0F, color);
        }
        return;
    }
}

void StartScreenPainter::paint_version(const core::LayoutRect &title, const core::LayoutRect &area,
                                       IDWriteTextLayout &version, core::RgbColor color)
{
    // 題の baseline に揃える（題の文字組みは題を書いたときの保持から引く）。
    const auto named = obtained(core::app_name, {text_.title, PaletteTextRole::plain}, title);
    const float lowered = named ? baseline_of(*named.Get()) - baseline_of(version) : 0.0F;
    draw_at(version, area, lowered, color);
}

void StartScreenPainter::draw_at(IDWriteTextLayout &layout, const core::LayoutRect &area,
                                 float lowered, core::RgbColor color)
{
    brush_.SetColor(to_color(color));
    target_.DrawTextLayout(
        D2D1::Point2F(static_cast<float>(area.left), static_cast<float>(area.top) + lowered),
        &layout, &brush_, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

PaletteRowLayouts::TextLayout StartScreenPainter::single_line(std::string_view text,
                                                              const core::LayoutRect &area)
{
    // 見出しの書式で折り返さない文字組み（幅は欄に依らず全文の幅・描くときは欄で切る）。
    return layouts_.obtain(
        PaletteRowKey{text_.heading, PaletteTextRole::plain, text, area, text_.dpi},
        [&]
        {
            auto layout = made(text, {text_.heading, PaletteTextRole::plain}, area);
            return layout && SUCCEEDED(layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP))
                       ? layout
                       : nullptr;
        });
}

void StartScreenPainter::fill(const core::LayoutRect &area, core::RgbColor color)
{
    brush_.SetColor(to_color(color));
    target_.FillRectangle(to_rect(area), &brush_);
}

PaletteRowLayouts::TextLayout StartScreenPainter::obtained(std::string_view text, TextStyle style,
                                                           const core::LayoutRect &area)
{
    return layouts_.obtain(PaletteRowKey{style.first, style.second, text, area, text_.dpi},
                           [&] { return made(text, style, area); });
}

float StartScreenPainter::write(std::string_view text, TextStyle style,
                                const core::LayoutRect &area, core::RgbColor color)
{
    const auto shown = obtained(text, style, area);
    DWRITE_TEXT_METRICS metrics{};
    if (!shown || FAILED(shown->GetMetrics(&metrics)))
    {
        return static_cast<float>(core::width_of(area));
    }
    brush_.SetColor(to_color(color));
    target_.DrawTextLayout(
        D2D1::Point2F(static_cast<float>(area.left), static_cast<float>(area.top)), shown.Get(),
        &brush_, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    return metrics.widthIncludingTrailingWhitespace;
}

std::int32_t StartScreenPainter::keycap_width(std::string_view key, const core::LayoutRect &area)
{
    const auto shown = obtained(key, {text_.key, PaletteTextRole::plain}, area);
    const float scale = static_cast<float>(text_.dpi) / static_cast<float>(core::reference_dpi);
    DWRITE_TEXT_METRICS metrics{};
    if (!shown || FAILED(shown->GetMetrics(&metrics)))
    {
        return 0;
    }
    return static_cast<std::int32_t>(
        std::ceil(metrics.width + (text_.keycap.padding * scale * 2.0F)));
}

void StartScreenPainter::keycap(std::string_view key, const core::LayoutRect &area, bool from_left)
{
    const auto shown = obtained(key, {text_.key, PaletteTextRole::plain}, area);
    const float scale = static_cast<float>(text_.dpi) / static_cast<float>(core::reference_dpi);
    auto note = area;
    if (from_left)
    {
        // 枠の幅（字の幅と左右の余白）だけの欄にして、枠の左端を欄の左端に揃える。
        const auto box = keycap_width(key, area);
        note.right = box > 0 ? std::min(area.left + box, area.right) : area.right;
    }
    paint_keycap(KeycapCanvas{target_, brush_, scale}, shown.Get(), note, text_.keycap);
}

void StartScreenPainter::paint_headings(const core::StartScreenLayout &layout,
                                        const core::Palette &palette)
{
    const TextStyle heading{text_.heading, PaletteTextRole::plain};
    if (layout.recent_heading.has_value())
    {
        write(core::ui_text(core::UiMessage::start_recent_files, text_.language), heading,
              layout.recent_heading.value(), palette.muted);
    }
    if (layout.bookmark_heading.has_value())
    {
        write(core::ui_text(core::UiMessage::label_bookmarks, text_.language), heading,
              layout.bookmark_heading.value(), palette.muted);
    }
    if (layout.empty_note.has_value())
    {
        write(core::ui_text(core::UiMessage::start_no_history, text_.language),
              {text_.heading, PaletteTextRole::trimmed}, layout.empty_note.value(), palette.muted);
    }
    write(core::ui_text(core::UiMessage::start_get_started, text_.language), heading,
          layout.start_heading, palette.muted);
    write(core::ui_text(core::UiMessage::start_shortcuts, text_.language), heading,
          layout.key_heading, palette.muted);
}

void StartScreenPainter::paint_row(const core::StartEntry &entry, const core::StartRowLayout &row,
                                   bool selected, const core::Palette &palette)
{
    if (selected)
    {
        fill(row.line, palette.current_line);
        write(selected_mark, {text_.item, PaletteTextRole::plain}, row.mark, palette.muted);
    }
    switch (entry.kind)
    {
    case core::StartEntryKind::recent:
    case core::StartEntryKind::bookmark:
        if (entry.path.has_value())
        {
            paint_path(entry.path.value(), row.label, palette);
        }
        return;
    case core::StartEntryKind::new_file:
        paint_named(core::ui_text(core::UiMessage::start_new_file, text_.language),
                    core::ui_text(core::UiMessage::start_new_file_detail, text_.language),
                    keyed(text_.new_key, row.label), palette);
        return;
    case core::StartEntryKind::open_file:
        // 名前は操作の表から（鍵と同じ正本・ADR 0078）。
        paint_named(core::ui_text(core::operation_text(core::EditorOperation::open_file).name,
                                  text_.language),
                    {}, keyed(text_.open_key, row.label), palette);
        return;
    case core::StartEntryKind::open_folder:
        paint_named(core::ui_text(core::UiMessage::start_open_folder, text_.language),
                    core::ui_text(core::UiMessage::start_open_folder_detail, text_.language),
                    keyed(text_.folder_key, row.label), palette);
        return;
    }
}

core::LayoutRect StartScreenPainter::keyed(std::string_view key, const core::LayoutRect &label)
{
    if (key.empty())
    {
        return label;
    }
    keycap(key, label, false);
    const auto gap = core::to_pixels(core::start_detail_gap_dips, text_.dpi);
    auto area = label;
    area.right = std::max(area.left, label.right - keycap_width(key, label) - gap);
    return area;
}

void StartScreenPainter::paint_named(std::string_view name, std::string_view detail,
                                     const core::LayoutRect &area, const core::Palette &palette)
{
    const auto width = write(name, {text_.item, PaletteTextRole::trimmed}, area, palette.text);
    if (detail.empty())
    {
        return;
    }
    const auto rest = after(area, width, core::to_pixels(core::start_detail_gap_dips, text_.dpi));
    if (core::width_of(rest) > 0)
    {
        write(detail, {text_.item, PaletteTextRole::trimmed}, rest, palette.muted);
    }
}

void StartScreenPainter::paint_path(const core::FilePath &path, const core::LayoutRect &area,
                                    const core::Palette &palette)
{
    // 名前と場所は Ctrl+P の面と同じ作り方（ADR 0057 の決定 7）。名前は切らず、名前だけで入り切ら
    // ないときだけ名前の末尾を「…」で切る（場所は出さない）。
    const auto name = core::tab_title_for(path, core::SaveState::saved);
    const auto width =
        write(name.text(), {text_.item, PaletteTextRole::trimmed}, area, palette.text);
    const auto folder = core::tab_folder_for(path);
    const auto rest = after(area, width, core::to_pixels(core::start_detail_gap_dips, text_.dpi));
    if (!folder.has_value() || core::width_of(rest) <= 0)
    {
        return;
    }
    const auto shown = head_trimmed(folder.value().text(), rest);
    write(shown, {text_.item, PaletteTextRole::plain}, rest, palette.muted);
}

PaletteRowLayouts::TextLayout StartScreenPainter::measured(std::string_view text)
{
    // 行の字の書式は書式そのものに文字単位の省略の印を持つので、測る文字組みだけ外す。鍵の欄は
    // 広い欄で、描く文字組み（行の欄の大きさ）とは別の保持になる。
    const core::LayoutRect wide{0, 0, measured_width, measured_width};
    return layouts_.obtain(PaletteRowKey{text_.item, PaletteTextRole::plain, text, wide, text_.dpi},
                           [&]
                           {
                               auto layout = made(text, {text_.item, PaletteTextRole::plain}, wide);
                               const DWRITE_TRIMMING none{DWRITE_TRIMMING_GRANULARITY_NONE, 0, 0};
                               return layout && SUCCEEDED(layout->SetTrimming(&none, nullptr))
                                          ? layout
                                          : nullptr;
                           });
}

std::string StartScreenPainter::head_trimmed(std::string_view text, const core::LayoutRect &area)
{
    // 全文の幅を測り、入らなければ「…」の幅を残して頭側を落とす位置を、同じ文字組みの当たり
    // （HitTestPoint）で引く。どちらの文字組みも保持から引く。
    const auto full = measured(text);
    DWRITE_TEXT_METRICS whole{};
    const auto room = static_cast<float>(core::width_of(area));
    if (!full || FAILED(full->GetMetrics(&whole)) || whole.width <= room)
    {
        return std::string(text);
    }
    const auto mark = measured(ellipsis);
    DWRITE_TEXT_METRICS sign{};
    if (!mark || FAILED(mark->GetMetrics(&sign)))
    {
        return std::string(text);
    }
    BOOL trailing = FALSE;
    BOOL inside = FALSE;
    DWRITE_HIT_TEST_METRICS hit{};
    const float cut = whole.width - (room - sign.width);
    if (FAILED(full->HitTestPoint(cut, whole.height / 2.0F, &trailing, &inside, &hit)))
    {
        return std::string(ellipsis);
    }
    // 当たった字は欠けるので、その字の次の境界から残す。
    const std::size_t units = hit.textPosition + hit.length;
    return std::string(ellipsis) + std::string(text.substr(byte_after_units(text, units)));
}

void StartScreenPainter::paint_keys(const application::StartScreenView &view,
                                    const core::StartScreenLayout &layout,
                                    const core::Palette &palette)
{
    for (std::size_t index = 0; index < layout.keys.size(); ++index)
    {
        const auto &row = layout.keys.at(index);
        const auto &entry = view.keys.at(index);
        keycap(entry.key, row.key, true);
        write(entry.body_name, {text_.key_label, PaletteTextRole::trimmed}, row.label,
              palette.muted);
    }
}

PaletteRowLayouts::TextLayout StartScreenPainter::made(std::string_view text, TextStyle style,
                                                       const core::LayoutRect &area)
{
    const auto [format, role] = style;
    const std::wstring wide = core::to_utf16(text).value_or(std::wstring{});
    PaletteRowLayouts::TextLayout layout;
    if (text_.dwrite == nullptr || format == nullptr ||
        FAILED(text_.dwrite->CreateTextLayout(wide.c_str(), static_cast<UINT32>(wide.size()),
                                              format, static_cast<float>(core::width_of(area)),
                                              static_cast<float>(core::height_of(area)),
                                              layout.GetAddressOf())))
    {
        return nullptr;
    }
    switch (role)
    {
    case PaletteTextRole::plain:
    case PaletteTextRole::trailing:
    case PaletteTextRole::folded:
    case PaletteTextRole::words:
    case PaletteTextRole::characters:
        return layout;
    case PaletteTextRole::trimmed:
        break;
    }
    // 折り返さず幅で切る（文字単位の省略記号「…」・タブの題名と同じ規則）。
    Microsoft::WRL::ComPtr<IDWriteInlineObject> sign;
    const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    if (FAILED(layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)) ||
        FAILED(text_.dwrite->CreateEllipsisTrimmingSign(layout.Get(), sign.GetAddressOf())) ||
        FAILED(layout->SetTrimming(&trimming, sign.Get())))
    {
        return nullptr;
    }
    return layout;
}
} // namespace nenenib::ui::win32
