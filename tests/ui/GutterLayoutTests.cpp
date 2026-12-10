#include "BodyLayout.hpp"
#include "DirectWriteFactory.hpp"
#include "FontSize.hpp"
#include "GutterMetrics.hpp"
#include "GutterTextLayouts.hpp"
#include "SoftwareTarget.hpp"
#include "WindowChecks.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

namespace nenenib::tests::ui
{
namespace
{
using Format = Microsoft::WRL::ComPtr<IDWriteTextFormat>;
using Layout = Microsoft::WRL::ComPtr<IDWriteTextLayout>;
using nenenib::core::GutterAlignment;
using nenenib::ui::win32::GutterTextLayouts;
constexpr auto trailing = GutterAlignment::trailing;
constexpr core::LayoutRect area{7, 9, 136, 57};

Layout make_layout(IDWriteFactory2 &factory, IDWriteTextFormat *format, std::wstring_view text,
                   const core::LayoutRect &bounds)
{
    Layout layout;
    const auto made =
        factory.CreateTextLayout(text.data(), static_cast<UINT32>(text.size()), format,
                                 static_cast<float>(core::width_of(bounds)),
                                 static_cast<float>(core::height_of(bounds)), &layout);
    expect(SUCCEEDED(made), "the contract layout is created");
    return layout;
}

bool has_layout(GutterTextLayouts &cache, std::string_view text, const core::LayoutRect &bounds,
                const Layout &expected)
{
    const auto found = cache.lookup(text, bounds, trailing);
    return found.has_value() && found.value().Get() == expected.Get();
}

void verify_keys(const Layout &first, const Layout &second)
{
    GutterTextLayouts cache;
    cache.begin();
    expect(!cache.lookup("1", area, trailing).has_value(), "an absent key is optional absence");
    cache.retain("1", area, trailing, nullptr);
    expect(!cache.lookup("1", area, trailing).has_value(),
           "a failed or null creation is not retained");
    std::string number = "1";
    cache.retain(number, area, trailing, first);
    number = "different";
    expect(has_layout(cache, "1", area, first), "the key owns the whole text");
    cache.retain("1", area, trailing, second);
    expect(has_layout(cache, "1", area, first), "same-frame duplicate keeps the original resource");
    expect(!cache.lookup("2", area, trailing).has_value(), "different text misses");
    expect(!cache.lookup("1", {7, 9, 137, 57}, trailing).has_value(), "different width misses");
    expect(!cache.lookup("1", {7, 9, 136, 58}, trailing).has_value(), "different height misses");
    expect(!cache.lookup("1", area, GutterAlignment::leading).has_value(),
           "different alignment misses (#1041)");
    expect(has_layout(cache, "1", {40, 20, 169, 68}, first),
           "origin is not a key and color is not stored");
    cache.retain("2", area, trailing, second);
    cache.end();
    cache.begin();
    expect(has_layout(cache, "1", area, first), "previous frame moves to current");
    cache.end();
    expect(!cache.lookup("2", area, trailing).has_value(),
           "unused previous-frame resources are discarded");
    cache.begin();
    cache.retain("2", area, trailing, second);
    cache.clear();
    expect(!cache.lookup("1", area, trailing).has_value() &&
               !cache.lookup("2", area, trailing).has_value(),
           "font or DPI invalidation clears both columns");
    cache.retain("1", area, trailing, second);
    expect(has_layout(cache, "1", area, second),
           "a failed creation or invalidation can be retried");
}

void verify_trimmed_pixels(IDWriteFactory2 &factory, IDWriteTextFormat *format,
                           SoftwareTarget &target)
{
    // タブの題名は書式に文字単位の省略記号を焼く（#924）。保持した layout も同じ画素。
    Microsoft::WRL::ComPtr<IDWriteInlineObject> ellipsis;
    expect(SUCCEEDED(factory.CreateEllipsisTrimmingSign(format, ellipsis.GetAddressOf())),
           "the tab title ellipsis is created");
    const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    expect(SUCCEEDED(format->SetTrimming(&trimming, ellipsis.Get())),
           "the tab title format trims by character");
    constexpr std::array<std::wstring_view, 3> titles{
        L"untitled", L"● 日本語.txt", L"とても長いファイルの名前が欄からはみ出して省略される.md"};
    for (const auto text : titles)
    {
        const auto layout = make_layout(factory, format, text, area);
        if (!layout)
        {
            return;
        }
        const auto expected = target.text_w(text, format, area);
        expect(!expected.empty() && expected == target.plain_layout(layout.Get(), area),
               "the trimmed tab title layout matches DrawTextW byte for byte");
    }
}

// relativenumber のキャレットの行（#1041）: 右寄せの書式で作った layout を左寄せに直すと、
// 左寄せの書式の DrawTextW と同じ画素で、右寄せの画素とは違う。
void verify_leading_number(IDWriteFactory2 &factory, IDWriteTextFormat *format,
                           SoftwareTarget &target)
{
    constexpr std::wstring_view number = L"12";
    const auto trailing_pixels = target.text_w(number, format, area);
    const auto layout = make_layout(factory, format, number, area);
    if (!layout)
    {
        return;
    }
    expect(SUCCEEDED(layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING)),
           "the caret line number is aligned to the left on its own layout");
    expect(SUCCEEDED(format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING)),
           "the comparison format is left aligned");
    const auto expected = target.text_w(number, format, area);
    expect(SUCCEEDED(format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING)),
           "the gutter format returns to the one trailing alignment");
    const auto drawn = target.plain_layout(layout.Get(), area);
    expect(!expected.empty() && expected == drawn,
           "a left-aligned gutter number matches DrawTextW byte for byte");
    expect(drawn != trailing_pixels, "the left-aligned number differs from the right-aligned one");
}

void verify_pixels(IDWriteFactory2 &factory, IDWriteTextFormat *format)
{
    SoftwareTarget target;
    if (!target.ready())
    {
        unmeasured("gutter/title pixels: software target unavailable");
        return;
    }
    constexpr std::array<std::wstring_view, 4> numbers{L"1", L"99", L"123456", L"99999999999999"};
    expect(SUCCEEDED(format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING)),
           "gutter uses the one trailing alignment");
    for (const auto text : numbers)
    {
        const auto layout = make_layout(factory, format, text, area);
        if (!layout)
        {
            return;
        }
        const auto expected = target.text_w(text, format, area);
        expect(!expected.empty() && expected == target.plain_layout(layout.Get(), area),
               "right-aligned gutter layouts match DrawTextW byte for byte");
    }
    verify_leading_number(factory, format, target);
    expect(SUCCEEDED(format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING)),
           "palette title uses leading alignment");
    constexpr std::array<std::wstring_view, 4> titles{
        L"設定", L"á café 日本😀", L"العربية אבג 123",
        L"長い名前が欄からはみ出しても同じ位置に描く"};
    for (const auto text : titles)
    {
        const auto layout = make_layout(factory, format, text, area);
        if (!layout)
        {
            return;
        }
        DWRITE_TEXT_METRICS metrics{};
        expect(SUCCEEDED(layout->GetMetrics(&metrics)), "the drawn title supplies its own metrics");
        const auto expected = target.text_w(text, format, area);
        expect(!expected.empty() && expected == target.plain_layout(layout.Get(), area),
               "the measured palette title matches DrawTextW byte for byte");
    }
    verify_trimmed_pixels(factory, format, target);
}

// 先頭の桁を 0〜9 にした digits 桁の番号の墨が、枠 room の左へいちばん出る量（DIP・負は内側）。
[[nodiscard]] std::optional<float> leading_ink(IDWriteFactory2 &factory, IDWriteTextFormat *format,
                                               std::uint8_t digits, const core::LayoutRect &room)
{
    float widest = -1000.0F;
    for (wchar_t lead = L'0'; lead <= L'9'; ++lead)
    {
        std::wstring number(digits, L'0');
        number.front() = lead;
        const auto layout = make_layout(factory, format, number, room);
        DWRITE_OVERHANG_METRICS overhang{};
        if (!layout || FAILED(layout->GetOverhangMetrics(&overhang)))
        {
            return std::nullopt;
        }
        widest = std::max(widest, overhang.left);
    }
    return widest;
}

// 欄の幅の見積もり（7 桁から 1 桁ごとに 10 DIP 足す・#1936）が、製品と同じ書式（欄の 12 DIP ×
// 字の倍率・右寄せ・折り返さない・縦の中央・右の余白の内側の枠）で、7 桁・8 桁の番号の先頭の桁の
// 墨を欄の内側に収める。6 桁は今の幅のまま（Cascadia Code は 6 桁で 1.75 DIP 出る・変えない）なので
// 縛らず、墨が枠の左へいちばん出る値を 1 行書く（実測の記録）。
void verify_digit_ink(IDWriteFactory2 &factory, const wchar_t *family, core::FontSize size)
{
    Format format;
    const auto made = factory.CreateTextFormat(
        family, nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        nenenib::ui::win32::gutter_text_dips * core::font_size_ratio(size), L"", &format);
    expect(SUCCEEDED(made) && SUCCEEDED(format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING)) &&
               SUCCEEDED(format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)) &&
               SUCCEEDED(format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER)),
           "the gutter digit format is created like the renderer's");
    constexpr core::LayoutRect band{0, 0, 1000, 400};
    for (const std::uint8_t digits : {std::uint8_t{6}, std::uint8_t{7}, std::uint8_t{8}})
    {
        const auto body = core::body_layout_in(band, 96, size, digits);
        const core::LayoutRect room{
            body.gutter.left, 0, body.gutter.right - nenenib::ui::win32::gutter_padding(size, 96),
            body.line_height};
        const auto ink = leading_ink(factory, format.Get(), digits, room);
        expect(ink.has_value(), "the gutter digits supply their ink");
        std::printf(
            "  gutter ink of %ls %.1f pt, %u digits in %d DIP: %.2f DIP left of the gutter\n",
            family, static_cast<double>(size.points()), static_cast<unsigned>(digits),
            core::width_of(room), static_cast<double>(ink.value_or(0.0F)));
        expect(digits < 7 || ink.value_or(1.0F) <= 0.0F,
               "the leading digit's ink of seven- and eight-digit numbers stays in the gutter");
    }
}

// 既定の字体（Cascadia Code）と、無いときの代わり（Consolas・renderer の family の代わり）の両方。
// 入っていない字体は測れないと言って飛ばす。
void verify_digit_room(IDWriteFactory2 &factory)
{
    for (const auto *family : {L"Cascadia Code", L"Consolas"})
    {
        if (!installed(factory, family))
        {
            unmeasured("gutter digit ink: font unavailable");
            continue;
        }
        verify_digit_ink(factory, family, core::default_font_size());
        verify_digit_ink(factory, family, core::FontSize::from_points(18).value());
    }
}
} // namespace

void verify_gutter_layouts()
{
    const auto factory = directwrite_factory();
    if (!factory)
    {
        unmeasured("gutter/title contracts: DirectWrite unavailable");
        return;
    }
    Format format;
    const auto made = factory->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                                DWRITE_FONT_STYLE_NORMAL,
                                                DWRITE_FONT_STRETCH_NORMAL, 18.0F, L"", &format);
    expect(SUCCEEDED(made), "the gutter/title contract format is created");
    if (!format)
    {
        return;
    }
    expect(SUCCEEDED(format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)),
           "one line does not wrap");
    expect(SUCCEEDED(format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER)),
           "the row's vertical alignment matches the renderer");
    const auto first = make_layout(*factory.Get(), format.Get(), L"1", area);
    const auto second = make_layout(*factory.Get(), format.Get(), L"2", area);
    if (!first || !second)
    {
        return;
    }
    verify_keys(first, second);
    verify_digit_room(*factory.Get());
    if (!installed(*factory.Get(), L"Consolas"))
    {
        unmeasured("gutter/title pixels: Consolas unavailable");
        return;
    }
    verify_pixels(*factory.Get(), format.Get());
}
} // namespace nenenib::tests::ui
