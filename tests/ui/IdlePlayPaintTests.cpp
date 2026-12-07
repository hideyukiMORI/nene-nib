// 起動画面を放置したときの遊びの演出の窓の側（ADR 0203 の段 1・#2205）。core の絵を IdlePlayPainter
// でメモリの bitmap に描き、薄さ・線・ペン先・字がそれぞれの色で塗られることと、字の文字組みの
// 保持（同じ字は作り直さない・clear で捨てる）を確かめる。押しを捨てる集合・タイマーの写し・
// 間隔も確かめる（窓・device・時計は使わない）。
#include "Appearance.hpp"
#include "DirectWriteFactory.hpp"
#include "IdlePlay.hpp"
#include "IdlePlayCanvas.hpp"
#include "IdlePlayPainter.hpp"
#include "IdlePlayPress.hpp"
#include "IdlePlayScene.hpp"
#include "Palette.hpp"
#include "SoftwareTarget.hpp"
#include "WindowChecks.hpp"
#include "WindowTimer.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>

namespace nenenib::tests::ui
{
namespace
{
namespace win32 = nenenib::ui::win32;
using Pixels = SoftwareTarget::Pixels;
using Layout = win32::IdlePlayPainter::TextLayout;

constexpr std::size_t channels = 4;
constexpr float cell_width = 10.0F;
constexpr float cell_height = 20.0F;

[[nodiscard]] std::size_t index_of(std::int32_t x, std::int32_t y) noexcept
{
    return ((static_cast<std::size_t>(y) * SoftwareTarget::width) + static_cast<std::size_t>(x)) *
           channels;
}

// 画素が色に近いか（BGRA・各 ±3）。
[[nodiscard]] bool near_color(const Pixels &pixels, std::int32_t x, std::int32_t y,
                              core::RgbColor color)
{
    const auto at = index_of(x, y);
    return pixels.size() > at + 2 && std::abs(int{pixels.at(at)} - int{color.blue}) <= 3 &&
           std::abs(int{pixels.at(at + 1)} - int{color.green}) <= 3 &&
           std::abs(int{pixels.at(at + 2)} - int{color.red}) <= 3;
}

// 箱の中の黒でない画素の数。
[[nodiscard]] std::size_t lit(const Pixels &pixels, core::LayoutRect box)
{
    std::size_t count = 0;
    for (std::int32_t y = box.top; y < box.bottom; ++y)
    {
        for (std::int32_t x = box.left; x < box.right; ++x)
        {
            const auto at = index_of(x, y);
            const bool bright =
                pixels.size() > at + 2 &&
                int{pixels.at(at)} + int{pixels.at(at + 1)} + int{pixels.at(at + 2)} > 30;
            count += bright ? 1U : 0U;
        }
    }
    return count;
}

[[nodiscard]] win32::IdlePlayCanvas canvas_of(ID2D1RenderTarget &target,
                                              ID2D1SolidColorBrush *brush)
{
    return win32::IdlePlayCanvas{
        &target,
        brush,
        core::LayoutRect{0, 0, static_cast<std::int32_t>(SoftwareTarget::width),
                         static_cast<std::int32_t>(SoftwareTarget::height)},
        D2D1::Point2F(0.0F, 0.0F),
        cell_width,
        cell_height,
        2.0F,
        cell_height,
        core::palette_for(core::Appearance::dark)};
}

[[nodiscard]] Pixels painted_scene(SoftwareTarget &target, win32::IdlePlayPainter &painter,
                                   const core::IdlePlayScene &scene)
{
    return target.painted(
        [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
        {
            painter.paint(scene, canvas_of(context, brush),
                          [](const std::string &) { return Layout{}; });
        });
}

void verify_veil_stroke_nib()
{
    SoftwareTarget target;
    expect(target.ready(), "the software target is ready");
    const auto palette = core::palette_for(core::Appearance::dark);
    win32::IdlePlayPainter painter;
    core::IdlePlayScene veiled;
    veiled.veil = 255;
    const auto covered = painted_scene(target, painter, veiled);
    expect(near_color(covered, 5, 5, palette.background) &&
               near_color(covered, 1'200, 70, palette.background),
           "a full veil covers the band with the background color");
    core::IdlePlayScene stroked;
    stroked.strokes.push_back(
        core::IdleStroke{{0, 512}, {2'560, 512}, core::IdleTint::accent, 255});
    const auto line = painted_scene(target, painter, stroked);
    expect(near_color(line, 50, 40, palette.accent) && lit(line, {0, 60, 200, 80}) == 0,
           "the stroke is drawn in the accent color on its row only");
    core::IdlePlayScene nibbed;
    nibbed.nib = core::IdleNib{{60 * 256, 3 * 256}, {0, 256}, 255};
    const auto nib = painted_scene(target, painter, nibbed);
    expect(lit(nib, {590, 40, 610, 60}) > 20 && lit(nib, {590, 61, 610, 80}) == 0,
           "the nib points down: its body lies above the tip");
    core::IdlePlayScene faint = nibbed;
    faint.nib.value().opacity = 0;
    expect(lit(painted_scene(target, painter, faint), {590, 40, 610, 60}) == 0,
           "a transparent nib draws nothing");
}

void verify_glyph_layouts()
{
    SoftwareTarget target;
    auto factory = directwrite_factory();
    Microsoft::WRL::ComPtr<IDWriteTextFormat> format;
    expect(factory != nullptr &&
               SUCCEEDED(factory->CreateTextFormat(
                   L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                   DWRITE_FONT_STRETCH_NORMAL, 16.0F, L"", format.GetAddressOf())),
           "the test text format is made");
    if (factory == nullptr || format == nullptr)
    {
        return;
    }
    std::size_t made = 0;
    const auto make = [&](const std::string &text)
    {
        ++made;
        const std::wstring wide(text.begin(), text.end());
        Layout layout;
        static_cast<void>(factory->CreateTextLayout(wide.c_str(), static_cast<UINT32>(wide.size()),
                                                    format.Get(), 100.0F, 40.0F,
                                                    layout.GetAddressOf()));
        return layout;
    };
    win32::IdlePlayPainter painter;
    core::IdlePlayScene scene;
    scene.glyphs.push_back(core::IdleGlyph{U'A', {10 * 256, 0}, core::IdleTint::text, 255});
    scene.glyphs.push_back(core::IdleGlyph{U'A', {20 * 256, 0}, core::IdleTint::text, 255});
    const auto pixels = target.painted([&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
                                       { painter.paint(scene, canvas_of(context, brush), make); });
    expect(lit(pixels, {100, 0, 114, 22}) > 0 && lit(pixels, {200, 0, 214, 22}) > 0 &&
               lit(pixels, {150, 0, 190, 22}) == 0,
           "each glyph is drawn at its cell");
    expect(made == 1 && painter.held() == 1, "the same character is laid out once");
    scene.glyphs.push_back(core::IdleGlyph{U'B', {30 * 256, 0}, core::IdleTint::text, 255});
    static_cast<void>(target.painted([&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
                                     { painter.paint(scene, canvas_of(context, brush), make); }));
    expect(made == 2 && painter.held() == 2, "a new character adds one layout");
    painter.clear();
    expect(painter.held() == 0, "clear drops the held layouts");
}

void verify_window_parts()
{
    expect(
        win32::idle_play_swallows(WM_LBUTTONDOWN) && win32::idle_play_swallows(WM_LBUTTONDBLCLK) &&
            win32::idle_play_swallows(WM_MBUTTONDOWN) && win32::idle_play_swallows(WM_RBUTTONDOWN),
        "the left, middle and right presses are swallowed during the play");
    expect(!win32::idle_play_swallows(WM_LBUTTONUP) && !win32::idle_play_swallows(WM_MOUSEMOVE) &&
               !win32::idle_play_swallows(WM_MOUSEWHEEL) && !win32::idle_play_swallows(WM_KEYDOWN),
           "releases, moves, the wheel and keys are not swallowed");
    expect(win32::window_timer_of(9) == std::optional{win32::WindowTimer::idle_play} &&
               win32::idle_play_interval_milliseconds == 30'000,
           "the idle timer is window timer 9 at 30 seconds");
}
} // namespace

void verify_idle_play_paint()
{
    verify_veil_stroke_nib();
    verify_glyph_layouts();
    verify_window_parts();
}
} // namespace nenenib::tests::ui
