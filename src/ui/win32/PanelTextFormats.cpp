#include "PanelTextFormats.hpp"

#include "DevicePixels.hpp"
#include "Milestone.hpp"
#include "UiLocale.hpp"
#include "UiTextSizes.hpp"
#include "Utf16.hpp"

#include <array>
#include <string>
#include <utility>

namespace nenenib::ui::win32
{
namespace
{
using TextFormat = Microsoft::WRL::ComPtr<IDWriteTextFormat>;

void centred_one_line(IDWriteTextFormat &format)
{
    format.SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    format.SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
}

[[nodiscard]] const wchar_t *interface_face(IDWriteFactory7 &factory)
{
    return present_family(factory, L"Segoe UI Variable Text", L"Segoe UI");
}

// 全文検索の当たりの行の上の段（本文の字体）と下の段・進み具合（UI の字体・ADR 0167 の決定 5）。
[[nodiscard]] bool made_project_search(TextFormatBox &box, std::uint32_t dpi,
                                       const wchar_t *body_face)
{
    auto &factory = *box.factory.Get();
    const wchar_t *face = interface_face(factory);
    if (FAILED(made_text_format(box, dpi, {body_face, hit_line_dips, DWRITE_FONT_WEIGHT_NORMAL},
                                box.hit_line)) ||
        FAILED(made_text_format(box, dpi, {face, hit_place_dips, DWRITE_FONT_WEIGHT_NORMAL},
                                box.hit_place)) ||
        FAILED(made_text_format(box, dpi, {face, palette_progress_dips, DWRITE_FONT_WEIGHT_NORMAL},
                                box.palette_progress)))
    {
        return false;
    }
    const std::array<TextFormat, 3> every{box.hit_line, box.hit_place, box.palette_progress};
    for (const auto &format : every)
    {
        centred_one_line(*format.Get());
    }
    box.palette_progress->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
    return SUCCEEDED(trimmed_by_character(factory, box.hit_line.Get())) &&
           SUCCEEDED(trimmed_by_character(factory, box.hit_place.Get()));
}

// プレビュー欄の本文・行番号（本文の字体）と見出しの名前とほかの文（UI の字体・ADR 0189 の決定
// 5）。
[[nodiscard]] bool made_preview(TextFormatBox &box, std::uint32_t dpi, const wchar_t *body_face)
{
    auto &factory = *box.factory.Get();
    const wchar_t *face = interface_face(factory);
    if (FAILED(made_text_format(box, dpi, {body_face, preview_line_dips, DWRITE_FONT_WEIGHT_NORMAL},
                                box.preview_line)) ||
        FAILED(made_text_format(box, dpi, {body_face, preview_line_dips, DWRITE_FONT_WEIGHT_NORMAL},
                                box.preview_number)) ||
        FAILED(made_text_format(box, dpi,
                                {face, preview_heading_dips, DWRITE_FONT_WEIGHT_SEMI_BOLD},
                                box.preview_name)) ||
        FAILED(made_text_format(box, dpi, {face, preview_heading_dips, DWRITE_FONT_WEIGHT_NORMAL},
                                box.preview_note)))
    {
        return false;
    }
    const std::array<TextFormat, 4> every{box.preview_line, box.preview_number, box.preview_name,
                                          box.preview_note};
    for (const auto &format : every)
    {
        centred_one_line(*format.Get());
    }
    box.preview_number->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
    return SUCCEEDED(trimmed_by_character(factory, box.preview_name.Get())) &&
           SUCCEEDED(trimmed_by_character(factory, box.preview_note.Get()));
}

// タブ・hover・引数の情報の札の文（#1789）。UI の字体・12 DIP・折り返さない・左寄せ。
[[nodiscard]] bool made_tips(TextFormatBox &box, std::uint32_t dpi)
{
    return SUCCEEDED(made_text_format(
               box, dpi,
               {interface_face(*box.factory.Get()), ui_text_dips, DWRITE_FONT_WEIGHT_NORMAL},
               box.tab_tip)) &&
           SUCCEEDED(box.tab_tip->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
}

// Zen の下の 1 行（案内の注と同じ字体と大きさ・中央寄せ・文字単位の省略記号・#2358）。
[[nodiscard]] bool made_zen(TextFormatBox &box, std::uint32_t dpi)
{
    auto &factory = *box.factory.Get();
    if (FAILED(made_text_format(
            box, dpi, {interface_face(factory), guide_note_dips, DWRITE_FONT_WEIGHT_NORMAL},
            box.zen_line)))
    {
        return false;
    }
    centred_one_line(*box.zen_line.Get());
    box.zen_line->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    return SUCCEEDED(trimmed_by_character(factory, box.zen_line.Get()));
}

// エクスプローラーの面のルート名とアクティブな文書の行（semibold・ADR 0162・#1390）。
[[nodiscard]] bool made_tree(TextFormatBox &box, std::uint32_t dpi)
{
    auto &factory = *box.factory.Get();
    if (FAILED(made_text_format(
            box, dpi, {interface_face(factory), tab_text_dips, DWRITE_FONT_WEIGHT_SEMI_BOLD},
            box.explorer_strong)))
    {
        return false;
    }
    centred_one_line(*box.explorer_strong.Get());
    return SUCCEEDED(trimmed_by_character(factory, box.explorer_strong.Get()));
}

[[nodiscard]] bool made_panel(TextFormatBox &box, PanelFormat panel, std::uint32_t dpi)
{
    // 本文の字体は箱の鍵（create_body_formats が書いた値）。無い字体は Consolas に落ちる。
    const std::wstring requested =
        core::to_utf16(box.font_family.text()).value_or(std::wstring{L"Consolas"});
    switch (panel)
    {
    case PanelFormat::project_search:
        return made_project_search(
            box, dpi, present_family(*box.factory.Get(), requested.c_str(), L"Consolas"));
    case PanelFormat::preview:
        return made_preview(box, dpi,
                            present_family(*box.factory.Get(), requested.c_str(), L"Consolas"));
    case PanelFormat::tips:
        return made_tips(box, dpi);
    case PanelFormat::zen:
        return made_zen(box, dpi);
    case PanelFormat::tree:
        return made_tree(box, dpi);
    }
    std::unreachable();
}
} // namespace

const wchar_t *present_family(IDWriteFactory7 &factory, const wchar_t *preferred,
                              const wchar_t *fallback)
{
    Microsoft::WRL::ComPtr<IDWriteFontCollection> collection;
    if (FAILED(factory.GetSystemFontCollection(collection.GetAddressOf(), FALSE)))
    {
        return fallback;
    }
    UINT32 index = 0;
    BOOL present = FALSE;
    if (FAILED(collection->FindFamilyName(preferred, &index, &present)))
    {
        return fallback;
    }
    return present != FALSE ? preferred : fallback;
}

HRESULT made_text_format(const TextFormatBox &box, std::uint32_t dpi,
                         const TextFormatRequest &request,
                         Microsoft::WRL::ComPtr<IDWriteTextFormat> &format)
{
    const float size =
        request.size_dips * static_cast<float>(dpi) / static_cast<float>(core::reference_dpi);
    return box.factory->CreateTextFormat(
        request.face, nullptr, request.weight, request.style, DWRITE_FONT_STRETCH_NORMAL, size,
        ui_locale_name(box.language), format.ReleaseAndGetAddressOf());
}

HRESULT trimmed_by_character(IDWriteFactory7 &factory, IDWriteTextFormat *format)
{
    Microsoft::WRL::ComPtr<IDWriteInlineObject> ellipsis;
    const HRESULT made = factory.CreateEllipsisTrimmingSign(format, ellipsis.GetAddressOf());
    if (FAILED(made))
    {
        return made;
    }
    const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    return format->SetTrimming(&trimming, ellipsis.Get());
}

PanelsDrawn panels_drawn(const application::EditorFrame &frame)
{
    PanelsDrawn drawn{};
    if (frame.command_palette.has_value())
    {
        const auto &palette = frame.command_palette.value();
        drawn.at(panel_slot(PanelFormat::project_search)) =
            palette.project.has_value() || !palette.hit_rows.empty();
        drawn.at(panel_slot(PanelFormat::preview)) = palette.placement != core::FinderPreview::off;
    }
    drawn.at(panel_slot(PanelFormat::tips)) =
        frame.tab_tip.has_value() || frame.hover.has_value() || frame.signature.has_value();
    drawn.at(panel_slot(PanelFormat::zen)) = frame.zen == core::ZenMode::on;
    drawn.at(panel_slot(PanelFormat::tree)) = frame.explorer.has_value();
    return drawn;
}

bool panel_formats_made(const TextFormatBox &box, PanelFormat panel) noexcept
{
    switch (panel)
    {
    case PanelFormat::project_search:
        return box.hit_line != nullptr;
    case PanelFormat::preview:
        return box.preview_line != nullptr;
    case PanelFormat::tips:
        return box.tab_tip != nullptr;
    case PanelFormat::zen:
        return box.zen_line != nullptr;
    case PanelFormat::tree:
        return box.explorer_strong != nullptr;
    }
    std::unreachable();
}

void forget_panel_formats(TextFormatBox &box, PanelFormat panel) noexcept
{
    switch (panel)
    {
    case PanelFormat::project_search:
        box.hit_line.Reset();
        box.hit_place.Reset();
        box.palette_progress.Reset();
        return;
    case PanelFormat::preview:
        box.preview_line.Reset();
        box.preview_number.Reset();
        box.preview_name.Reset();
        box.preview_note.Reset();
        return;
    case PanelFormat::tips:
        box.tab_tip.Reset();
        return;
    case PanelFormat::zen:
        box.zen_line.Reset();
        return;
    case PanelFormat::tree:
        box.explorer_strong.Reset();
        return;
    }
    std::unreachable();
}

bool panel_formats_drawable(TextFormatBox &box, PanelFormat panel) noexcept
{
    if (panel_formats_made(box, panel))
    {
        return true;
    }
    ++box.missed_panels;
    return false;
}

bool panel_formats_ready(TextFormatBox &box, const PanelsDrawn &drawn, std::uint32_t dpi,
                         application::TimingPort &timing)
{
    for (const auto panel : every_panel_format)
    {
        if (!drawn.at(panel_slot(panel)) || panel_formats_made(box, panel))
        {
            continue;
        }
        timing.mark(core::Milestone::panel_formats_started);
        if (box.factory == nullptr || !made_panel(box, panel, dpi))
        {
            forget_panel_formats(box, panel);
            return false;
        }
        timing.mark(panel_milestone(panel));
    }
    return true;
}
} // namespace nenenib::ui::win32
