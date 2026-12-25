// Vim のモードの鍵の問いの面（ADR 0210・#2476）の鍵・マウスの写しと、描画の箱。窓・device・時計を
// 使わない。箱の検査は、3 言語 × DPI 96 / 144 / 192 × 普通の窓と狭い窓で、面の全部の字を
// DirectWrite で組み直し、painter
// の箱に幅も高さも収まる（字が切れない）ことを見る。字の組みは字体に依るので、 Segoe UI と Consolas
// が無い機械では測らない（QLT-013）。
#include "AnswerVimKeys.hpp"
#include "Appearance.hpp"
#include "BuiltinThemes.hpp"
#include "CloseVimKeys.hpp"
#include "DevicePixels.hpp"
#include "DirectWriteFactory.hpp"
#include "DisplayLanguage.hpp"
#include "EditorIntent.hpp"
#include "FocusVimKeysAnswer.hpp"
#include "LayoutRect.hpp"
#include "PaletteRowLayouts.hpp"
#include "ScrollVimKeys.hpp"
#include "SettingsPanelFormats.hpp"
#include "SettingsPanelText.hpp"
#include "SoftwareTarget.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "Utf16.hpp"
#include "VimKeyRows.hpp"
#include "VimKeysChoice.hpp"
#include "VimKeysInput.hpp"
#include "VimKeysLayout.hpp"
#include "VimKeysPainter.hpp"
#include "VimKeysPanel.hpp"
#include "VimKeysPart.hpp"
#include "VimKeysQuestion.hpp"
#include "WindowChecks.hpp"

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace nenenib::tests::ui
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using core::VimKeysChoice;
using core::VimKeysPart;
using nenenib::ui::win32::PaletteRowLayouts;
using nenenib::ui::win32::SettingsPanelFormats;
using nenenib::ui::win32::SettingsPanelText;
using nenenib::ui::win32::vim_keys_intent;
using nenenib::ui::win32::vim_keys_release_intent;
using nenenib::ui::win32::VimKeysPainter;
using Intent = std::optional<app::EditorIntent>;

// 送れる配置（送りの鍵の写しだけを見るので、読む欄だけ埋める）。
[[nodiscard]] core::VimKeysLayout scrolling_layout()
{
    core::VimKeysLayout layout{};
    layout.clip = core::LayoutRect{0, 0, 400, 100};
    layout.scroll_limit = 300;
    layout.dpi = 96;
    return layout;
}

[[nodiscard]] std::optional<VimKeysChoice> answered(const Intent &intent)
{
    const auto *answer =
        intent.has_value() ? std::get_if<app::AnswerVimKeys>(&intent.value()) : nullptr;
    return answer == nullptr ? std::nullopt : std::optional{answer->answer};
}

[[nodiscard]] std::optional<VimKeysChoice> focused(const Intent &intent)
{
    const auto *focus =
        intent.has_value() ? std::get_if<app::FocusVimKeysAnswer>(&intent.value()) : nullptr;
    return focus == nullptr ? std::nullopt : std::optional{focus->answer};
}

[[nodiscard]] std::optional<std::int32_t> scrolled(const Intent &intent)
{
    const auto *scroll =
        intent.has_value() ? std::get_if<app::ScrollVimKeys>(&intent.value()) : nullptr;
    return scroll == nullptr ? std::nullopt : std::optional{scroll->top};
}

[[nodiscard]] bool closes(const Intent &intent)
{
    return intent.has_value() && std::holds_alternative<app::CloseVimKeys>(intent.value());
}

void verify_answer_keys()
{
    const auto layout = std::optional{scrolling_layout()};
    for (const auto choice : {VimKeysChoice::vim, VimKeysChoice::windows})
    {
        const app::VimKeysQuestion question{choice, false, 0};
        const auto other =
            choice == VimKeysChoice::vim ? VimKeysChoice::windows : VimKeysChoice::vim;
        const auto pressed = [&](WPARAM key)
        { return vim_keys_intent({key, false, false, false}, question, layout); };
        expect(answered(pressed(VK_RETURN)) == choice, "Enter answers with the focused button");
        expect(!vim_keys_intent({VK_RETURN, false, false, true}, question, layout).has_value(),
               "a held Enter does not answer");
        expect(focused(pressed(VK_TAB)) == other &&
                   focused(pressed(VK_LEFT)) == VimKeysChoice::vim &&
                   focused(pressed(VK_RIGHT)) == VimKeysChoice::windows,
               "Tab and the arrows move the focus");
        expect(closes(pressed(VK_ESCAPE)), "Esc closes");
    }
}

void verify_other_keys()
{
    const auto layout = std::optional{scrolling_layout()};
    const app::VimKeysQuestion question{VimKeysChoice::vim, false, 150};
    for (const WPARAM key : {WPARAM{'W'}, WPARAM{'V'}, WPARAM{VK_SPACE}, WPARAM{VK_F1}})
    {
        expect(!vim_keys_intent({key, false, false, false}, question, layout).has_value(),
               "a letter, Space and F1 do nothing");
    }
    expect(!vim_keys_intent({VK_RETURN, true, false, false}, question, layout).has_value() &&
               !vim_keys_intent({'W', true, false, false}, question, layout).has_value(),
           "a key with Ctrl does nothing");
    const auto pressed = [&](WPARAM key)
    { return scrolled(vim_keys_intent({key, false, false, false}, question, layout)); };
    expect(pressed(VK_UP).value_or(150) < 150 && pressed(VK_DOWN).value_or(150) > 150 &&
               pressed(VK_PRIOR).value_or(150) < 150 && pressed(VK_NEXT).value_or(150) > 150 &&
               pressed(VK_HOME) == 0 && pressed(VK_END) == 300,
           "the vertical keys scroll the table");
    expect(!vim_keys_intent({VK_DOWN, false, false, false}, question, std::nullopt).has_value(),
           "nothing scrolls before the first paint");
    const app::VimKeysQuestion top{VimKeysChoice::vim, false, 0};
    expect(!vim_keys_intent({VK_UP, false, false, false}, top, layout).has_value(),
           "the top does not scroll up");
}

void verify_release()
{
    for (const auto pressed : {VimKeysPart::outside, VimKeysPart::card, VimKeysPart::close,
                               VimKeysPart::vim_button, VimKeysPart::windows_button})
    {
        for (const auto released : {VimKeysPart::outside, VimKeysPart::card, VimKeysPart::close,
                                    VimKeysPart::vim_button, VimKeysPart::windows_button})
        {
            const auto intent = vim_keys_release_intent(pressed, released);
            const bool same = pressed == released;
            expect(closes(intent) == (same && pressed == VimKeysPart::close) &&
                       (answered(intent) == VimKeysChoice::vim) ==
                           (same && pressed == VimKeysPart::vim_button) &&
                       (answered(intent) == VimKeysChoice::windows) ==
                           (same && pressed == VimKeysPart::windows_button),
                   "only a press and a release on the same part act");
        }
    }
}

// 字 text を幅の決まった箱に組み直して、箱に収まるか。
[[nodiscard]] bool fits(const SettingsPanelText &text, std::string_view said,
                        IDWriteTextFormat *format, const core::LayoutRect &box)
{
    const auto wide = core::to_utf16(said).value_or(std::wstring{});
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    DWRITE_TEXT_METRICS metrics{};
    const auto width = static_cast<float>(core::width_of(box));
    if (FAILED(text.dwrite->CreateTextLayout(wide.c_str(), static_cast<UINT32>(wide.size()), format,
                                             width, 4096.0F, layout.GetAddressOf())) ||
        FAILED(layout->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP)) ||
        FAILED(layout->GetMetrics(&metrics)))
    {
        return false;
    }
    return metrics.width <= width &&
           metrics.height <= static_cast<float>(core::height_of(box)) + 0.5F;
}

[[nodiscard]] core::VimKeysLayout arranged(SoftwareTarget &target, const SettingsPanelText &text,
                                           const app::VimKeysQuestion &question,
                                           const core::LayoutRect &area)
{
    core::VimKeysLayout layout{};
    PaletteRowLayouts layouts{VimKeysPainter::retained};
    static_cast<void>(target.painted(
        [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
        {
            VimKeysPainter painter(surface, *brush, text, layouts);
            layout = painter.arranged(question, area);
            painter.paint(question, layout, core::palette_for(core::Appearance::dark));
        }));
    return layout;
}

void verify_texts_fit(const SettingsPanelText &text, const app::VimKeysQuestion &question,
                      const core::VimKeysLayout &layout)
{
    const auto said = [&](core::UiMessage message)
    { return core::ui_text(message, text.language); };
    const auto escape = question.from_settings ? core::UiMessage::vim_keys_escape_keeps
                                               : core::UiMessage::vim_keys_escape_asks;
    expect(fits(text, said(core::UiMessage::vim_keys_title), text.title, layout.title) &&
               fits(text, said(core::UiMessage::vim_keys_description), text.value,
                    layout.description) &&
               fits(text, said(core::UiMessage::vim_keys_lost), text.note, layout.lost) &&
               fits(text, said(escape), text.note, layout.escape),
           "the title, the description and the notes are not cut");
    expect(
        fits(text, said(core::UiMessage::settings_vim_keys_vim), text.label, layout.buttons[0]) &&
            fits(text, said(core::UiMessage::settings_vim_keys_windows), text.label,
                 layout.buttons[1]),
        "the buttons are not cut");
    for (std::size_t row = 0; row < core::vim_key_rows.size(); ++row)
    {
        const auto &meaning = core::vim_key_rows.at(row);
        const auto cell = [&](std::size_t column)
        { return core::vim_keys_cell(layout, layout.rows.at(row), column); };
        expect(fits(text, core::vim_key_label(row, text.language), text.label, cell(0)) &&
                   fits(text, said(meaning.in_vim), text.value, cell(1)) &&
                   fits(text, said(meaning.in_windows), text.value, cell(2)),
               "every cell of the table shows its whole text");
    }
}

// 面を置ける帯（タイトルバー 40・ステータスバー 24 DIP を除く）。
[[nodiscard]] core::LayoutRect band_of(std::int32_t width, std::int32_t height, std::uint32_t dpi)
{
    return core::LayoutRect{0, core::to_pixels(40, dpi), core::to_pixels(width, dpi),
                            core::to_pixels(height - 24, dpi)};
}

void verify_boxes(SoftwareTarget &target, const SettingsPanelText &text)
{
    using Size = std::pair<std::int32_t, std::int32_t>;
    for (const auto &[width, height] : {Size{1280, 800}, Size{800, 600}, Size{360, 200}})
    {
        const auto area = band_of(width, height, text.dpi);
        for (const bool from_settings : {false, true})
        {
            const app::VimKeysQuestion question{VimKeysChoice::vim, from_settings, 0};
            const auto layout = arranged(target, text, question, area);
            verify_texts_fit(text, question, layout);
            expect(layout.card.left >= area.left && layout.card.right <= area.right &&
                       layout.card.top >= area.top && layout.card.bottom <= area.bottom &&
                       core::height_of(layout.clip) > 0,
                   "the card stays in the band");
            expect(width < 1280 || layout.scroll_limit == 0,
                   "a usual window shows the whole table without a scroll");
        }
    }
}

// 書式を作れない機械では測らない。
void verify_language(SoftwareTarget &target, IDWriteFactory &factory, std::uint32_t dpi,
                     const std::pair<core::DisplayLanguage, const wchar_t *> &said)
{
    SettingsPanelFormats formats;
    const float scale = static_cast<float>(dpi) / static_cast<float>(core::reference_dpi);
    if (!formats.made(factory, {L"Segoe UI", L"Consolas"}, scale, said.second))
    {
        unmeasured("the formats of the question could not be made");
        return;
    }
    verify_boxes(target, formats.text(&factory, dpi, said.first));
}

void verify_every_language(SoftwareTarget &target, IDWriteFactory &factory)
{
    for (const std::uint32_t dpi : {96U, 144U, 192U})
    {
        verify_language(target, factory, dpi, {core::DisplayLanguage::japanese, L"ja-jp"});
        verify_language(target, factory, dpi, {core::DisplayLanguage::english, L"en-us"});
        verify_language(target, factory, dpi,
                        {core::DisplayLanguage::simplified_chinese, L"zh-cn"});
    }
}
} // namespace

void verify_vim_keys_input()
{
    verify_answer_keys();
    verify_other_keys();
    verify_release();
}

void verify_vim_keys_paint()
{
    SoftwareTarget target;
    const auto factory = directwrite_factory();
    if (!target.ready() || factory == nullptr)
    {
        unmeasured("the question of the Vim keys needs WIC and DirectWrite");
        return;
    }
    if (!installed(*factory.Get(), L"Segoe UI") || !installed(*factory.Get(), L"Consolas"))
    {
        unmeasured("the question of the Vim keys needs Segoe UI and Consolas");
        return;
    }
    verify_every_language(target, *factory.Get());
}
} // namespace nenenib::tests::ui
