// #2370: 仮の renderer の画面の文字の書式の箱を本物の renderer へ渡す判定（handed_text_formats の
// 1 か所・ADR 0132 の 2026-12-19 の追補）。渡せば同じ factory と書式（同じポインタ）を
// そのまま使い、書式を作らない。作り終えていない箱・DPI か表示言語が違う箱は渡さない
// （受け手が作り直す）。本文の字体は箱が持ったまま渡り、受け手の set_font が frame の設定と
// 比べる。本物の DirectWrite の factory と書式を使う（窓・device は作らない・ADR 0077）。
#include "DirectWriteFactory.hpp"
#include "DisplayLanguage.hpp"
#include "FontSize.hpp"
#include "TextFormatBox.hpp"
#include "WindowChecks.hpp"

#include <dwrite_3.h>
#include <optional>
#include <wrl/client.h>

namespace nenenib::tests::ui
{
namespace
{
namespace win32 = nenenib::ui::win32;

// 仮の renderer が作り終えた箱の見立て（96 DPI・日本語・本文は既定の字体）。書式は 1 つだけ作る。
[[nodiscard]] std::optional<win32::TextFormatBox> made_box()
{
    const auto shared = directwrite_factory();
    win32::TextFormatBox box;
    if (!shared || FAILED(shared.As(&box.factory)) ||
        FAILED(box.factory->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                             DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                             12.0F, L"ja-jp", &box.status)))
    {
        return std::nullopt;
    }
    box.dpi = 96;
    box.language = core::DisplayLanguage::japanese;
    box.whole = true;
    return box;
}

void verify_same_formats_are_handed(const win32::TextFormatBox &box)
{
    const auto handed = win32::handed_text_formats(box, 96, core::DisplayLanguage::japanese);
    expect(handed.has_value(), "a whole box made for the same DPI and language is handed over");
    if (!handed.has_value())
    {
        return;
    }
    expect(handed.value().factory.Get() == box.factory.Get(),
           "the handed box keeps the same DirectWrite factory");
    expect(handed.value().status.Get() == box.status.Get(),
           "the handed box keeps the same text format (no format is made again)");
}

void verify_other_keys_are_remade(const win32::TextFormatBox &box)
{
    expect(
        !win32::handed_text_formats(std::nullopt, 96, core::DisplayLanguage::japanese).has_value(),
        "without a handed box the renderer makes its own formats");
    expect(!win32::handed_text_formats(box, 144, core::DisplayLanguage::japanese).has_value(),
           "a box made for another DPI is not handed (the sizes are baked into the formats)");
    expect(!win32::handed_text_formats(box, 96, core::DisplayLanguage::english).has_value(),
           "a box made for another display language is not handed (the locale is baked in)");
    auto broken = box;
    broken.whole = false;
    expect(!win32::handed_text_formats(broken, 96, core::DisplayLanguage::japanese).has_value(),
           "a box whose last remake stopped halfway is not handed");
}

void verify_body_font_travels(const win32::TextFormatBox &box)
{
    auto sized = box;
    const auto larger = core::FontSize::from_points(core::FontSize::default_points + 2.0F);
    if (!larger.has_value())
    {
        expect(false, "a font size two points above the default is valid");
        return;
    }
    sized.font_size = larger.value();
    const auto handed = win32::handed_text_formats(sized, 96, core::DisplayLanguage::japanese);
    expect(handed.has_value() && handed.value().font_size.points() == larger.value().points(),
           "the body font of the box travels with it (set_font compares it with the frame)");
}
} // namespace

void verify_text_format_handoff()
{
    const auto box = made_box();
    if (!box.has_value())
    {
        unmeasured("text format handoff (no DirectWrite factory or Segoe UI format)");
        return;
    }
    verify_same_formats_are_handed(box.value());
    verify_other_keys_are_remade(box.value());
    verify_body_font_travels(box.value());
    // 面の書式を最初に描くときに作る箱の口（#2370 の 2 本目）も同じ scope で回す。
    verify_panel_formats();
}
} // namespace nenenib::tests::ui
