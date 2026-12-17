#include "CompletionLayouts.hpp"

#include "CompletionNote.hpp"
#include "DevicePixels.hpp"
#include "UiLocale.hpp"

namespace nenenib::ui::win32
{
namespace
{
// 説明の文の字の大きさ（DIP・#2337 の絵）。行の高さは core::completion_note_line_dips。
constexpr float prose_dips = 13.0F;
// 行の高さに対する基線の位置（一様な行送りの baseline・DirectWrite の既定の比に近い値）。
constexpr float baseline_ratio = 0.8F;

[[nodiscard]] float scaled(float dips, std::uint32_t dpi) noexcept
{
    return dips * static_cast<float>(dpi) / static_cast<float>(core::reference_dpi);
}

// UI の字体（Segoe UI Variable Text・無ければ Segoe UI・ADR 0008 の決定 6）。
[[nodiscard]] const wchar_t *interface_face(IDWriteFactory &dwrite)
{
    Microsoft::WRL::ComPtr<IDWriteFontCollection> collection;
    UINT32 index = 0;
    BOOL exists = FALSE;
    return SUCCEEDED(dwrite.GetSystemFontCollection(&collection)) &&
                   SUCCEEDED(
                       collection->FindFamilyName(L"Segoe UI Variable Text", &index, &exists)) &&
                   exists != FALSE
               ? L"Segoe UI Variable Text"
               : L"Segoe UI";
}
} // namespace

HRESULT CompletionLayouts::prepare(ID2D1RenderTarget &target, const core::Theme &theme,
                                   core::DisplayLanguage language)
{
    if (language != language_)
    {
        language_ = language;
        prose_.Reset();
        marks_.clear();
        note_.reset();
    }
    return brushes_.prepare(target, theme);
}

IDWriteTextFormat *CompletionLayouts::prose(IDWriteFactory &dwrite, std::uint32_t dpi)
{
    if (prose_ != nullptr && prose_dpi_ == dpi)
    {
        return prose_.Get();
    }
    prose_dpi_ = dpi;
    const float line = scaled(static_cast<float>(core::completion_note_line_dips), dpi);
    if (FAILED(dwrite.CreateTextFormat(interface_face(dwrite), nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                       DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                       scaled(prose_dips, dpi), ui_locale_name(language_),
                                       prose_.ReleaseAndGetAddressOf())) ||
        FAILED(prose_->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, line,
                                      line * baseline_ratio)) ||
        FAILED(prose_->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP)) ||
        FAILED(prose_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR)))
    {
        prose_.Reset();
        return nullptr;
    }
    return prose_.Get();
}

void CompletionLayouts::clear()
{
    rows_.clear();
    marks_.clear();
    prose_.Reset();
    kind_width_.reset();
    note_.reset();
}
} // namespace nenenib::ui::win32
