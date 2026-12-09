// 起動画面を放置したときの遊びの演出の窓の側（ADR 0203 の段 1・2・3・#2205）。core の絵を
// IdlePlayPainter でメモリの bitmap
// に描き、薄さ・線・ペン先・字がそれぞれの色で塗られることと、字の文字組みの
// 保持（同じ字は作り直さない・clear で捨てる）を確かめる。押しを捨てる集合・タイマーの写し・
// 間隔も確かめる（窓・device・時計は使わない）。
#include "Appearance.hpp"
#include "DirectWriteFactory.hpp"
#include "IdlePlay.hpp"
#include "IdlePlayCanvas.hpp"
#include "IdlePlayHome.hpp"
#include "IdlePlayKind.hpp"
#include "IdlePlayLine.hpp"
#include "IdlePlayPainter.hpp"
#include "IdlePlayPress.hpp"
#include "IdlePlayScene.hpp"
#include "IdlePlayScenes.hpp"
#include "IdlePlayTimer.hpp"
#include "IdlePlayView.hpp"
#include "LayoutRect.hpp"
#include "Palette.hpp"
#include "SoftwareTarget.hpp"
#include "WindowChecks.hpp"
#include "WindowTimer.hpp"

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::tests::ui
{
namespace
{
namespace win32 = nenenib::ui::win32;
namespace application = nenenib::application;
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
                                              ID2D1SolidColorBrush *brush,
                                              core::Appearance appearance = core::Appearance::dark)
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
        core::palette_for(appearance)};
}

[[nodiscard]] Pixels painted_scene(SoftwareTarget &target, win32::IdlePlayPainter &painter,
                                   const core::IdlePlayScene &scene,
                                   core::Appearance appearance = core::Appearance::dark)
{
    return target.painted(
        [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
        {
            painter.paint(scene, canvas_of(context, brush, appearance),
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

// A「インクの雫」の雫の尾は、明るい配色でも暗い配色でもその配色の accent で塗る（色は配色の
// トークンだけ・段 2）。130 × 4 の升の格子で frame 20 の最初の雫の尾（升 43
// の真ん中・上の端から）。
void verify_ink_themes()
{
    SoftwareTarget target;
    constexpr std::array<core::IdlePlayLine, 1> title{{{"NeNe Nib", {}}}};
    auto scene = core::idle_ink_scene(7, 20, {130, 4}, title);
    for (auto &stroke : scene.strokes)
    {
        stroke.opacity = 255;
    }
    win32::IdlePlayPainter painter;
    bool themed = !scene.strokes.empty();
    for (const auto appearance : {core::Appearance::light, core::Appearance::dark})
    {
        const auto pixels = painted_scene(target, painter, scene, appearance);
        themed = themed && near_color(pixels, 435, 3, core::palette_for(appearance).accent);
    }
    expect(themed, "the ink trail takes the accent of the light and the dark scheme");
}

[[nodiscard]] Layout no_layout(const std::string & /*text*/)
{
    return Layout{};
}

// 起動画面に見立てた accent の塗りの上に scene を描く。
[[nodiscard]] Pixels painted_over_accent(SoftwareTarget &target, win32::IdlePlayPainter &painter,
                                         const core::IdlePlayScene &scene,
                                         core::Appearance appearance)
{
    const auto accent = core::palette_for(appearance).accent;
    const auto paint = [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
    {
        brush->SetColor(D2D1::ColorF(static_cast<float>(accent.red) / 255.0F,
                                     static_cast<float>(accent.green) / 255.0F,
                                     static_cast<float>(accent.blue) / 255.0F));
        context.FillRectangle(D2D1::RectF(0.0F, 0.0F, 400.0F, 80.0F), brush);
        painter.paint(scene, canvas_of(context, brush, appearance), no_layout);
    };
    return target.painted(paint);
}

// C「ほどけて組み直る」の途中の frame は veil が 100%（段 3）。起動画面に見立てた accent の塗りを
// 本文の地の色で隠し切る（明るい配色と暗い配色のそれぞれ）。
void verify_unravel_veil()
{
    SoftwareTarget target;
    constexpr std::array<core::IdlePlayLine, 1> title{{{"NeNe Nib", {10 * 256, 2 * 256}}}};
    const auto scene = core::idle_play_scene(
        core::IdlePlayView{core::IdlePlayKind::unravel, 7, 1, 300, std::nullopt}, {130, 40}, title);
    expect(scene.veil == 255, "the unravel play covers the start screen fully");
    win32::IdlePlayPainter painter;
    bool covered = true;
    for (const auto appearance : {core::Appearance::light, core::Appearance::dark})
    {
        const auto palette = core::palette_for(appearance);
        const auto pixels = painted_over_accent(target, painter, scene, appearance);
        covered = covered && near_color(pixels, 5, 5, palette.background) &&
                  near_color(pixels, 390, 75, palette.background);
    }
    expect(covered, "the start screen under the unravel play is hidden by the background color");
}

// 幕が不透明な絵は下の起動画面を隠し切る（#2205）。その frame は renderer が起動画面を描かない。
// 起動画面に見立てた accent の塗りの上に描いても、何も無い所に描いても画素が同じであることで縛る
// （描かなくても 1 画素も変わらない）。A と B の幕は 75% で隠し切らないので、起動画面を描く。
void verify_covered_start_screen()
{
    SoftwareTarget target;
    constexpr std::array<core::IdlePlayLine, 1> title{{{"NeNe Nib", {10 * 256, 2 * 256}}}};
    const auto scene_at = [&](core::IdlePlayKind kind, std::uint32_t frame)
    {
        return core::idle_play_scene(core::IdlePlayView{kind, 7, 1, frame, std::nullopt}, {130, 40},
                                     title);
    };
    std::size_t covered = 0;
    bool same = true;
    win32::IdlePlayPainter painter;
    for (std::uint32_t frame = 0; frame < 760; frame += 20)
    {
        const auto scene = scene_at(core::IdlePlayKind::unravel, frame);
        expect(win32::IdlePlayPainter::covers(scene) == (scene.veil == 255),
               "the scene covers the start screen exactly when its veil is opaque");
        if (!win32::IdlePlayPainter::covers(scene))
        {
            continue;
        }
        ++covered;
        for (const auto appearance : {core::Appearance::light, core::Appearance::dark})
        {
            same = same && painted_over_accent(target, painter, scene, appearance) ==
                               painted_scene(target, painter, scene, appearance);
        }
    }
    expect(covered > 0 && same,
           "over a covering veil the start screen underneath changes no pixel");
    bool veiled_only = true;
    for (std::uint32_t frame = 0; frame < 2'000; frame += 7)
    {
        veiled_only = veiled_only &&
                      !win32::IdlePlayPainter::covers(scene_at(core::IdlePlayKind::ink, frame)) &&
                      !win32::IdlePlayPainter::covers(scene_at(core::IdlePlayKind::pen, frame));
    }
    expect(veiled_only, "the ink and pen veils never cover the start screen");
}

// interval_us おきの合図 1 秒ぶんのうち、送った数と frame の番号の数。
[[nodiscard]] std::pair<std::size_t, std::size_t> sent_ticks(bool moving, bool sparking,
                                                             std::uint32_t interval_us)
{
    std::optional<win32::IdlePlayStep> sent;
    std::size_t sends = 0;
    std::set<std::uint32_t> frames;
    for (std::uint32_t tick = 1; tick * interval_us <= 1'000'000U; ++tick)
    {
        const std::uint32_t frame = core::idle_play_frame((tick * interval_us) / 1'000U);
        frames.insert(frame);
        const win32::IdlePlayStep now{3, frame};
        const bool wanted = win32::caret_motion_tick_wanted(moving, sparking, sent, now);
        sent = wanted ? std::optional{now} : sent;
        sends += wanted ? 1U : 0U;
    }
    return {sends, frames.size()};
}

// 動きの合図を送るか（#2205）。演出だけを運ぶ間は frame の番号が変わった合図だけを送り、
// キャレットの動きか火花が生きていれば毎回送る。約 15.6 ms おきの合図 1 秒ぶん（64 回）のうち、
// 送るのは frame の番号の数だけで、残りは描かない回。
void verify_skipped_ticks()
{
    const auto count = sent_ticks;
    const auto [sends, frames] = count(false, false, 15'625);
    expect(sends == frames && sends < 64,
           "a tick of an unchanged play frame is not sent (64 ticks, one per frame number)");
    const auto [fine, fine_frames] = count(false, false, 10'000);
    expect(fine == fine_frames && fine <= 61, "a 10 ms timer sends one tick per frame number");
    expect(count(true, false, 15'625).first == 64 && count(false, true, 15'625).first == 64,
           "while the caret moves or sparks every tick is sent");
    expect(win32::caret_motion_tick_wanted(false, false, std::nullopt, std::nullopt) &&
               win32::caret_motion_tick_wanted(false, false, win32::IdlePlayStep{3, 9},
                                               win32::IdlePlayStep{4, 9}) &&
               !win32::caret_motion_tick_wanted(false, false, win32::IdlePlayStep{3, 9},
                                                win32::IdlePlayStep{3, 9}),
           "a tick without the play is sent and a new play run is sent from its first frame");
}

// 起動画面の欄から行の home（升の固定小数）を作る（段 3）。本文の欄の左上が原点で、縦は行の高さの
// 1 行を欄の上下の中央に置く。升の大きさ（窓の大きさや DPI）が替われば home も替わる。
void verify_unravel_homes()
{
    constexpr core::LayoutRect content{100, 50, 1'100, 850};
    const auto row = win32::idle_play_home({300, 250, 700, 270}, content, 10.0F, 20);
    expect(row.x == 20 * 256 && row.y == 10 * 256, "a row's home is its label corner in cells");
    const auto title = win32::idle_play_home({300, 90, 700, 120}, content, 10.0F, 20);
    expect(title.x == 20 * 256 && title.y == (2 * 256) + 64,
           "the taller title is centred on one line height");
    const auto doubled = win32::idle_play_home({300, 250, 700, 270}, content, 20.0F, 40);
    expect(doubled.x == 10 * 256 && doubled.y == (5 * 256) - 64,
           "a larger cell (another DPI) gives another home");
    const auto above = win32::idle_play_home({50, 10, 90, 30}, content, 10.0F, 20);
    expect(above.x < 0 && above.y < 0 &&
               win32::idle_play_home({300, 250, 700, 270}, content, 0.0F, 20).x == 0,
           "a home above or left of the body stays outside and a missing cell gives the origin");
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
    scene.glyphs.push_back(core::IdleGlyph{"A", {10 * 256, 0}, core::IdleTint::text, 255});
    scene.glyphs.push_back(core::IdleGlyph{"A", {20 * 256, 0}, core::IdleTint::text, 255});
    const auto pixels = target.painted([&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
                                       { painter.paint(scene, canvas_of(context, brush), make); });
    expect(lit(pixels, {100, 0, 114, 22}) > 0 && lit(pixels, {200, 0, 214, 22}) > 0 &&
               lit(pixels, {150, 0, 190, 22}) == 0,
           "each glyph is drawn at its cell");
    expect(made == 1 && painter.held() == 1, "the same character is laid out once");
    scene.glyphs.push_back(core::IdleGlyph{"B", {30 * 256, 0}, core::IdleTint::text, 255});
    static_cast<void>(target.painted([&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
                                     { painter.paint(scene, canvas_of(context, brush), make); }));
    expect(made == 2 && painter.held() == 2, "a new character adds one layout");
    static_cast<void>(target.painted(
        [&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
        {
            auto taller = canvas_of(context, brush);
            taller.cell_height += 2.0F;
            painter.paint(scene, taller, make);
        }));
    expect(made == 4 && painter.held() == 2,
           "a new cell height (another font size or DPI) lays the characters out again");
    painter.clear();
    expect(painter.held() == 0, "clear drops the held layouts");
}

// 漢字（U+4E00 から）の 1 字を UTF-8 に。
[[nodiscard]] std::string kanji(std::uint32_t offset)
{
    const std::uint32_t point = 0x4E00U + offset;
    return std::string{static_cast<char>(0xE0U | (point >> 12U)),
                       static_cast<char>(0x80U | ((point >> 6U) & 0x3FU)),
                       static_cast<char>(0x80U | (point & 0x3FU))};
}

// 日本語の長い名前の一覧 20 件（最近使ったファイル 10・ブックマーク 10・どの字も違う 13 字）と題。
[[nodiscard]] std::vector<std::string> long_japanese_names()
{
    constexpr std::uint32_t names = 20;
    constexpr std::uint32_t length = 13;
    std::vector<std::string> texts{"NeNe Nib"};
    for (std::uint32_t name = 0; name < names; ++name)
    {
        std::string text;
        for (std::uint32_t index = 0; index < length; ++index)
        {
            text += kanji((name * length) + index);
        }
        texts.push_back(std::move(text));
    }
    return texts;
}

[[nodiscard]] std::size_t kinds_of(const core::IdlePlayScene &scene)
{
    std::set<std::string> kinds;
    for (const auto &glyph : scene.glyphs)
    {
        kinds.insert(glyph.text);
    }
    return kinds.size();
}

// C「ほどけて組み直る」は起動画面の字を全部同時に描くので、1 つの場面が要る字の種類が保持の上限
// を超えうる（独立レビュー m1）。超えても、同じ場面を続けて描く frame は字組みを作り直さない（今の
// frame で使っていない物だけを捨てる）。
void verify_unravel_layouts()
{
    SoftwareTarget target;
    const auto texts = long_japanese_names();
    std::vector<core::IdlePlayLine> lines;
    for (std::size_t row = 0; row < texts.size(); ++row)
    {
        lines.push_back({texts.at(row), {10 * 256, static_cast<std::int32_t>(row + 2) * 256}});
    }
    const auto scene_at = [&](std::uint32_t frame)
    {
        return core::idle_play_scene(
            core::IdlePlayView{core::IdlePlayKind::unravel, 7, 1, frame, std::nullopt}, {130, 40},
            lines);
    };
    std::size_t made = 0;
    const auto count = [&](const std::string &)
    {
        ++made;
        return Layout{};
    };
    win32::IdlePlayPainter painter;
    const auto paint = [&](const core::IdlePlayScene &scene)
    {
        made = 0;
        static_cast<void>(
            target.painted([&](ID2D1RenderTarget &context, ID2D1SolidColorBrush *brush)
                           { painter.paint(scene, canvas_of(context, brush), count); }));
        return made;
    };
    const auto away = scene_at(300);
    const auto kinds = kinds_of(away);
    expect(kinds > win32::IdlePlayPainter::retained,
           "twenty long Japanese names need more kinds of characters than the retained limit");
    expect(paint(away) == kinds && painter.held() == kinds,
           "every kind of the scene is laid out once and held for the frame");
    expect(paint(away) == 0, "the next frame of the same characters lays nothing out again");
    const auto returning = scene_at(520);
    const auto noisy = kinds_of(returning);
    static_cast<void>(paint(returning));
    expect(paint(returning) == 0 && painter.held() >= noisy,
           "after an overflow the characters of the current frame stay held");
}

void verify_window_parts()
{
    // 本文の帯（演出が薄くする所）。上のタブの帯・左のエクスプローラーの面は帯の外。
    constexpr core::LayoutRect band{240, 40, 1'200, 760};
    const auto swallowed = [&](UINT message, std::int32_t x, std::int32_t y)
    { return win32::idle_play_swallows(message, x, y, band); };
    expect(swallowed(WM_LBUTTONDOWN, 600, 300) && swallowed(WM_LBUTTONDBLCLK, 600, 300) &&
               swallowed(WM_MBUTTONDOWN, 240, 40) && swallowed(WM_RBUTTONDOWN, 1'199, 759),
           "the left, middle and right presses on the veiled body band are swallowed");
    expect(!swallowed(WM_LBUTTONDOWN, 600, 20) && !swallowed(WM_MBUTTONDOWN, 600, 39) &&
               !swallowed(WM_RBUTTONDOWN, 100, 300) && !swallowed(WM_LBUTTONDBLCLK, 239, 300) &&
               !swallowed(WM_LBUTTONDOWN, 1'200, 300) && !swallowed(WM_LBUTTONDOWN, 600, 760),
           "presses on the tab band, the explorer and outside the band are not swallowed");
    expect(win32::idle_play_press(WM_LBUTTONDOWN) && win32::idle_play_press(WM_RBUTTONDBLCLK) &&
               win32::idle_play_press(WM_MBUTTONDBLCLK),
           "every press stops the play, swallowed or not");
    expect(!swallowed(WM_LBUTTONUP, 600, 300) && !swallowed(WM_MOUSEMOVE, 600, 300) &&
               !swallowed(WM_MOUSEWHEEL, 600, 300) && !swallowed(WM_KEYDOWN, 600, 300) &&
               !win32::idle_play_press(WM_LBUTTONUP) && !win32::idle_play_press(WM_MOUSEMOVE),
           "releases, moves, the wheel and keys are not presses");
    expect(win32::window_timer_of(9) == std::optional{win32::WindowTimer::idle_play} &&
               win32::idle_play_interval_milliseconds == 30'000,
           "the idle timer is window timer 9 at 30 seconds");
}

// 窓の段のタイマーの約束（ADR 0203 の決定 1・6）。表に出ない message-only の窓（前に出ず、鍵も
// 送らない）に、controller の頼みのとおりに張る・外すかを KillTimer
// の戻り（張ってあれば真）で見る。 動きのタイマーは、動き・火花・演出のどれも描いていなければ外す。
void verify_idle_play_timers()
{
    const HWND window = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                                        GetModuleHandleW(nullptr), nullptr);
    expect(window != nullptr, "the message-only window is made");
    if (window == nullptr)
    {
        return;
    }
    const auto idle = static_cast<UINT_PTR>(std::to_underlying(win32::WindowTimer::idle_play));
    win32::follow_idle_play_timer(window, std::nullopt);
    expect(KillTimer(window, idle) == FALSE,
           "no request (idleplay off or a tab with text) sets no idle timer");
    win32::follow_idle_play_timer(window, application::IdlePlayTimer::start);
    expect(KillTimer(window, idle) != FALSE, "a start request sets the idle timer");
    win32::follow_idle_play_timer(window, application::IdlePlayTimer::start);
    win32::follow_idle_play_timer(window, application::IdlePlayTimer::stop);
    expect(KillTimer(window, idle) == FALSE, "a stop request removes the idle timer");
    static_cast<void>(DestroyWindow(window));
    expect(win32::caret_motion_wanted(false, false, true) &&
               !win32::caret_motion_wanted(false, false, false) &&
               win32::caret_motion_wanted(true, false, false) &&
               win32::caret_motion_wanted(false, true, false),
           "the motion timer stays while the play is drawn and goes once nothing moves");
}
} // namespace

void verify_idle_play_paint()
{
    verify_veil_stroke_nib();
    verify_ink_themes();
    verify_unravel_veil();
    verify_unravel_homes();
    verify_covered_start_screen();
    verify_skipped_ticks();
    verify_glyph_layouts();
    verify_unravel_layouts();
    verify_window_parts();
    verify_idle_play_timers();
    verify_idle_play_backdrop();
}
} // namespace nenenib::tests::ui
