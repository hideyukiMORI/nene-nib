#include "TextWarmup.hpp"

#include "DisplayLanguage.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "Utf16.hpp"

#include <dwrite_3.h>
#include <wrl/client.h>

#include <array>
#include <string>

namespace nenenib::ui::win32
{
namespace
{
using Factory = Microsoft::WRL::ComPtr<IDWriteFactory7>;

// 起動画面の大きさに近い値（字体の fallback と shaping を起こすだけなので厳密でなくてよい）。
constexpr float warm_size_dips = 12.0F;
constexpr float warm_width_dips = 1024.0F;
// 起動画面（引数の無い起動・設定の無い profile のベンチ）が最初の frame で書く文の一部。
// 表示言語は既定の日本語の列を読む（worker の仕事は controller より先に投げるため）。
constexpr std::array<core::UiMessage, 5> warm_messages{
    core::UiMessage::start_recent_files, core::UiMessage::start_get_started,
    core::UiMessage::start_shortcuts, core::UiMessage::start_new_file,
    core::UiMessage::start_new_file_detail};

// 名前の字体が在れば真。Direct2DRenderer::family と同じ問い。
bool has_family(IDWriteFactory7 &factory, const wchar_t *name)
{
    Microsoft::WRL::ComPtr<IDWriteFontCollection> collection;
    UINT32 index = 0;
    BOOL present = FALSE;
    return SUCCEEDED(factory.GetSystemFontCollection(collection.GetAddressOf(), FALSE)) &&
           SUCCEEDED(collection->FindFamilyName(name, &index, &present)) && present != FALSE;
}

// 書式を 1 つ作り、文ごとに文字組みを作って寸法を問う（ここで fallback の字体が読まれる）。
void warm_layouts(IDWriteFactory7 &factory, const wchar_t *face, DWRITE_FONT_WEIGHT weight)
{
    Microsoft::WRL::ComPtr<IDWriteTextFormat> format;
    if (FAILED(factory.CreateTextFormat(face, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                        DWRITE_FONT_STRETCH_NORMAL, warm_size_dips, L"",
                                        format.GetAddressOf())))
    {
        return;
    }
    for (const core::UiMessage message : warm_messages)
    {
        const std::wstring wide =
            core::to_utf16(core::ui_text(message, core::DisplayLanguage::japanese))
                .value_or(std::wstring{});
        Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
        if (SUCCEEDED(factory.CreateTextLayout(wide.c_str(), static_cast<UINT32>(wide.size()),
                                               format.Get(), warm_width_dips, warm_size_dips * 2.0F,
                                               layout.GetAddressOf())))
        {
            DWRITE_TEXT_METRICS metrics{};
            static_cast<void>(layout->GetMetrics(&metrics));
        }
    }
}
} // namespace

void warm_text_stack(bool stop_requested)
{
    if (stop_requested)
    {
        return;
    }
    Microsoft::WRL::ComPtr<IUnknown> unknown;
    Factory factory;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory7),
                                   unknown.GetAddressOf())) ||
        FAILED(unknown.As(&factory)))
    {
        return;
    }
    // UI の字体は Direct2DRenderer::create_text_formats と同じ順に落ちる（ADR 0008 の決定 6）。
    const wchar_t *interface_face = has_family(*factory.Get(), L"Segoe UI Variable Text")
                                        ? L"Segoe UI Variable Text"
                                        : L"Segoe UI";
    static_cast<void>(has_family(*factory.Get(), L"Cascadia Code"));
    warm_layouts(*factory.Get(), interface_face, DWRITE_FONT_WEIGHT_NORMAL);
    warm_layouts(*factory.Get(), interface_face, DWRITE_FONT_WEIGHT_SEMI_BOLD);
}
} // namespace nenenib::ui::win32
