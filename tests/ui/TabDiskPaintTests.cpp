// タブの題名の外の変更の印（#2327・ADR 0202 の決定 7）。renderer と同じ strike_title と
// paint_outside_mark を、本物の DirectWrite とメモリの bitmap で通し、外で消えたファイルの題名に
// 取り消し線が引かれること（字と字の間の空白にも線が掛かる）と、外でも変わっているタブの印が本文の
// テーマの warning の色で題名の欄の中だけに描かれ、その幅を返すことを画素で確かめる（窓・device
// は作らない）。字体に結果が依るので環境依存（QLT-013）。
#include "DirectWriteFactory.hpp"
#include "SoftwareTarget.hpp"
#include "TabDiskPaint.hpp"
#include "WindowChecks.hpp"

#include "Appearance.hpp"
#include "BuiltinThemePalettes.hpp"
#include "Palette.hpp"
#include "RgbColor.hpp"
#include "TabOutsideMark.hpp"
#include "Utf16.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <string_view>

namespace nenenib::tests::ui
{
namespace
{
namespace win32 = nenenib::ui::win32;
using Pixels = SoftwareTarget::Pixels;
using TextFormat = Microsoft::WRL::ComPtr<IDWriteTextFormat>;
using TextLayout = Microsoft::WRL::ComPtr<IDWriteTextLayout>;

constexpr std::size_t channels = 4;
constexpr float title_dips = 12.0F;
constexpr float left = 40.0F;
constexpr float top = 20.0F;
constexpr float right = 400.0F;
constexpr float bottom = 50.0F;

[[nodiscard]] D2D1_COLOR_F color_of(core::RgbColor color) noexcept
{
    constexpr float full = 255.0F;
    return D2D1::ColorF(static_cast<float>(color.red) / full,
                        static_cast<float>(color.green) / full,
                        static_cast<float>(color.blue) / full);
}

[[nodiscard]] std::uint32_t pixel_at(const Pixels &pixels, std::int32_t x, std::int32_t y)
{
    if (pixels.empty() || x < 0 || y < 0 || x >= static_cast<std::int32_t>(SoftwareTarget::width) ||
        y >= static_cast<std::int32_t>(SoftwareTarget::height))
    {
        return 0;
    }
    const auto at =
        ((static_cast<std::size_t>(y) * SoftwareTarget::width) + static_cast<std::size_t>(x)) *
        channels;
    return static_cast<std::uint32_t>(pixels.at(at)) |
           (static_cast<std::uint32_t>(pixels.at(at + 1)) << 8U) |
           (static_cast<std::uint32_t>(pixels.at(at + 2)) << 16U);
}

// 黒の上に color を覆いの割合で塗った画素か（字の縁と細い線は覆いが 1 に届かない）。各チャネルが
// color のチャネルに同じ割合を掛けた値から 12 以内で、少なくとも 1 つが 48 以上。
[[nodiscard]] bool tinted(std::uint32_t pixel, core::RgbColor color) noexcept
{
    const std::array<int, 3> seen{static_cast<int>(pixel & 0xFFU),
                                  static_cast<int>((pixel >> 8U) & 0xFFU),
                                  static_cast<int>((pixel >> 16U) & 0xFFU)};
    const std::array<int, 3> full{color.blue, color.green, color.red};
    const auto strongest =
        static_cast<std::size_t>(std::distance(full.begin(), std::ranges::max_element(full)));
    if (seen.at(strongest) < 48 || full.at(strongest) == 0)
    {
        return false;
    }
    for (std::size_t channel = 0; channel < full.size(); ++channel)
    {
        const int expected = full.at(channel) * seen.at(strongest) / full.at(strongest);
        if (std::abs(seen.at(channel) - expected) > 12)
        {
            return false;
        }
    }
    return true;
}

// 矩形 box（右と下は含まない）の中で color の画素の数。
[[nodiscard]] std::size_t inked(const Pixels &pixels, core::RgbColor color, const D2D1_RECT_L &box)
{
    std::size_t count = 0;
    for (std::int32_t y = box.top; y < box.bottom; ++y)
    {
        for (std::int32_t x = box.left; x < box.right; ++x)
        {
            count += tinted(pixel_at(pixels, x, y), color) ? 1U : 0U;
        }
    }
    return count;
}

[[nodiscard]] TextFormat title_format(IDWriteFactory &factory)
{
    TextFormat format;
    if (FAILED(factory.CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                        title_dips, L"ja-JP", &format)) ||
        FAILED(format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)))
    {
        return nullptr;
    }
    return format;
}

[[nodiscard]] TextLayout layout_of(IDWriteFactory &factory, IDWriteTextFormat *format,
                                   std::string_view text)
{
    const auto wide = core::to_utf16(text);
    TextLayout layout;
    if (!wide.has_value() || FAILED(factory.CreateTextLayout(
                                 wide.value().c_str(), static_cast<UINT32>(wide.value().size()),
                                 format, right - left, bottom - top, &layout)))
    {
        return nullptr;
    }
    return layout;
}

// 題名 "I      I" の字と字の間（空白だけの列）に、取り消し線のときだけ字の色が載る。
void check_strike(SoftwareTarget &target, IDWriteFactory &factory, IDWriteTextFormat *format)
{
    constexpr std::string_view spaced = "I            I";
    const core::RgbColor ink = core::palette_for(core::Appearance::dark).text;
    const auto drawn = [&](bool struck)
    {
        const TextLayout layout = layout_of(factory, format, spaced);
        if (struck)
        {
            win32::strike_title(layout.Get());
        }
        return target.painted(
            [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
            {
                brush->SetColor(color_of(ink));
                context.DrawTextLayout(D2D1::Point2F(left, top), layout.Get(), brush);
            });
    };
    // 2 つの I の間の真ん中の帯（字の外・空白の上）。
    constexpr std::int32_t from = static_cast<std::int32_t>(left) + 20;
    constexpr std::int32_t to = static_cast<std::int32_t>(left) + 30;
    const auto up = static_cast<std::int32_t>(top);
    const auto down = static_cast<std::int32_t>(bottom);
    expect(inked(drawn(false), ink, D2D1_RECT_L{from, up, to, down}) == 0,
           "a plain title leaves the space between letters empty");
    expect(inked(drawn(true), ink, D2D1_RECT_L{from, up, to, down}) >= 3,
           "a title of a file deleted outside is struck through across the spaces");
}

// 印は warning の色で題名の欄の中だけに描かれ、0 より大きい幅を返す。欄が狭ければ切り抜く。
void check_mark(SoftwareTarget &target, IDWriteFactory &factory, IDWriteTextFormat *format)
{
    const core::RgbColor warning = core::catppuccin_body.warning;
    const TextLayout mark = layout_of(factory, format, core::tab_outside_mark);
    float width = 0.0F;
    const Pixels pixels = target.painted(
        [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
        {
            brush->SetColor(color_of(warning));
            width = win32::paint_outside_mark(context, brush, mark.Get(),
                                              D2D1::RectF(left, top, right, bottom));
        });
    const auto up = static_cast<std::int32_t>(top);
    const auto down = static_cast<std::int32_t>(bottom);
    const auto end = static_cast<std::int32_t>(left + width);
    expect(width > 0.0F && width < 40.0F, "the mark returns its width to narrow the title");
    expect(inked(pixels, warning, D2D1_RECT_L{static_cast<std::int32_t>(left), up, end, down}) > 0,
           "the mark is drawn in the warning color of the body theme");
    expect(inked(pixels, warning, D2D1_RECT_L{end, 0, static_cast<std::int32_t>(right), 80}) == 0 &&
               inked(pixels, warning, D2D1_RECT_L{0, 0, static_cast<std::int32_t>(left), 80}) == 0,
           "nothing of the mark is drawn past its own width");
    const Pixels clipped = target.painted(
        [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
        {
            brush->SetColor(color_of(warning));
            static_cast<void>(win32::paint_outside_mark(
                context, brush, mark.Get(), D2D1::RectF(left, top, left + 2.0F, bottom)));
        });
    expect(inked(clipped, warning,
                 D2D1_RECT_L{static_cast<std::int32_t>(left) + 2, 0,
                             static_cast<std::int32_t>(right), 80}) == 0,
           "the mark is clipped to the title rectangle");
}
} // namespace

void verify_tab_disk_paint()
{
    SoftwareTarget target;
    auto factory = directwrite_factory();
    if (!target.ready() || !factory)
    {
        unmeasured("the tab disk marks need the software target and DirectWrite");
        return;
    }
    const TextFormat format = title_format(*factory.Get());
    if (!format)
    {
        unmeasured("the tab disk marks need the title text format");
        return;
    }
    check_strike(target, *factory.Get(), format.Get());
    check_mark(target, *factory.Get(), format.Get());
}
} // namespace nenenib::tests::ui
