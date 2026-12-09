// 演出だけが進む frame は窓の絵の写しの上に描く（ADR 0203 の 2026-12-09 の追補・#2205）。
// - 写しを使う frame の判定（frame_backdrop_wanted）の表。
// - 写し（FrameBackdrop）を作った回と捨てた回: 合図でない描き直し・大きさ・DPI で捨てる・作れない
//   大きさなら全部を描く。
// - 写しを通した frame と通さない frame の画素が 1 画素も違わない（A・B・C・幕が薄い / 隠し切る・
//   明るい配色と暗い配色）。窓の絵は renderer の順（題名の帯 → 本文の帯の起動画面 → 演出 →
//   ステータスバー → 札）を写した見立てで、字の縁（DirectWrite の字）・角の丸い面・半透明の塗り・
//   塗らない所（透ける所）を持つ。描く先は WARP の device の D2D（製品と同じ GPU の道）と、WIC の
//   ソフトウェアの描画先の 2 つ。窓・swap chain は作らない。
#include "Appearance.hpp"
#include "DeviceWarmup.hpp"
#include "DirectWriteFactory.hpp"
#include "FrameBackdrop.hpp"
#include "FramePaint.hpp"
#include "IdlePlayCanvas.hpp"
#include "IdlePlayKind.hpp"
#include "IdlePlayLine.hpp"
#include "IdlePlayPainter.hpp"
#include "IdlePlayScene.hpp"
#include "IdlePlayScenes.hpp"
#include "IdlePlayView.hpp"
#include "LayoutRect.hpp"
#include "Palette.hpp"
#include "RepaintCause.hpp"
#include "RgbColor.hpp"
#include "Utf16.hpp"
#include "WindowChecks.hpp"
#include "WindowTimer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <d2d1_1.h>
#include <dxgi.h>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <wincodec.h>
#include <wrl/client.h>

namespace nenenib::tests::ui
{
namespace
{
namespace win32 = nenenib::ui::win32;
using Microsoft::WRL::ComPtr;
using Pixels = std::vector<std::uint8_t>;

constexpr UINT surface_width = 640;
constexpr UINT surface_height = 240;
// 窓の見立て: 題名の帯・本文の帯・ステータスバー（物理画素）。
constexpr core::LayoutRect title_band{0, 0, 640, 30};
constexpr core::LayoutRect body_band{0, 30, 640, 210};
constexpr core::LayoutRect status_band{0, 210, 520, 240};
constexpr float cell_width = 10.0F;
constexpr float cell_height = 20.0F;

[[nodiscard]] D2D1_COLOR_F color_of(core::RgbColor color, float alpha = 1.0F)
{
    return D2D1::ColorF(static_cast<float>(color.red) / 255.0F,
                        static_cast<float>(color.green) / 255.0F,
                        static_cast<float>(color.blue) / 255.0F, alpha);
}

[[nodiscard]] D2D1_RECT_F rect_of(const core::LayoutRect &area)
{
    return D2D1::RectF(static_cast<float>(area.left), static_cast<float>(area.top),
                       static_cast<float>(area.right), static_cast<float>(area.bottom));
}

// D2D の device context と、その描く先の画素を読み返す口。WARP の device（製品と同じ GPU の道・
// 描く先は target の bitmap）か、WIC のソフトウェアの描画先。
class Surface final
{
  public:
    [[nodiscard]] static std::optional<Surface> warp(win32::DeviceWarmup &warmup)
    {
        warmup.make(false);
        const auto warmed = warmup.take_provisional();
        ComPtr<IDXGIDevice> dxgi;
        ComPtr<ID2D1Factory1> factory;
        ComPtr<ID2D1Device> device;
        Surface surface;
        if (!warmed.has_value() ||
            FAILED(warmed.value().device->QueryInterface(IID_PPV_ARGS(&dxgi))) ||
            FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.GetAddressOf())) ||
            FAILED(factory->CreateDevice(dxgi.Get(), &device)) ||
            FAILED(
                device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &surface.context_)))
        {
            return std::nullopt;
        }
        const auto format =
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        ComPtr<ID2D1Bitmap1> target;
        if (FAILED(surface.context_->CreateBitmap(
                D2D1::SizeU(surface_width, surface_height), nullptr, 0,
                D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, format), &target)) ||
            FAILED(surface.context_->CreateBitmap(
                D2D1::SizeU(surface_width, surface_height), nullptr, 0,
                D2D1::BitmapProperties1(
                    D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, format),
                &surface.readback_)))
        {
            return std::nullopt;
        }
        surface.target_ = target;
        return surface.finished();
    }

    [[nodiscard]] static std::optional<Surface> software()
    {
        ComPtr<ID2D1Factory1> factory;
        ComPtr<IWICImagingFactory> imaging;
        ComPtr<ID2D1RenderTarget> target;
        Surface surface;
        const auto properties = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.GetAddressOf())) ||
            FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&imaging))) ||
            FAILED(imaging->CreateBitmap(surface_width, surface_height,
                                         GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad,
                                         &surface.wic_)) ||
            FAILED(factory->CreateWicBitmapRenderTarget(surface.wic_.Get(), properties, &target)) ||
            FAILED(target.As(&surface.context_)))
        {
            return std::nullopt;
        }
        surface.context_->GetTarget(&surface.target_);
        return surface.finished();
    }

    [[nodiscard]] ID2D1DeviceContext &context() const noexcept
    {
        return *context_.Get();
    }

    [[nodiscard]] ID2D1SolidColorBrush *brush() const noexcept
    {
        return brush_.Get();
    }

    // 描く先を答えに無い不透明な色で埋める（製品の back buffer は 2〜3 frame 前の別の絵なので、
    // 写しの道が描く先の全部を置き換える事を、答えと違う画素の上で比べる・レビュー m1）。
    void smear()
    {
        static_cast<void>(
            painted([this] { context_->Clear(D2D1::ColorF(1.0F, 0.0F, 1.0F, 1.0F)); }));
    }

    // draw を描く先に通して画素を返す（描く前に消さない・前の frame の画素の上に描く）。
    template <typename Draw> [[nodiscard]] Pixels painted(Draw &&draw)
    {
        context_->SetTarget(target_.Get());
        context_->BeginDraw();
        std::forward<Draw>(draw)();
        const bool ended = SUCCEEDED(context_->EndDraw());
        return ended ? pixels() : Pixels{};
    }

  private:
    Surface() = default;

    [[nodiscard]] std::optional<Surface> finished()
    {
        if (target_ == nullptr ||
            FAILED(context_->CreateSolidColorBrush(D2D1::ColorF(0.0F, 0.0F, 0.0F, 0.0F), &brush_)))
        {
            return std::nullopt;
        }
        return std::move(*this);
    }

    [[nodiscard]] Pixels pixels()
    {
        constexpr UINT stride = surface_width * 4;
        Pixels read(static_cast<std::size_t>(stride) * surface_height);
        if (wic_ != nullptr)
        {
            return SUCCEEDED(wic_->CopyPixels(nullptr, stride, static_cast<UINT>(read.size()),
                                              read.data()))
                       ? read
                       : Pixels{};
        }
        ComPtr<ID2D1Bitmap> drawn;
        if (FAILED(target_.As(&drawn)) ||
            FAILED(readback_->CopyFromBitmap(nullptr, drawn.Get(), nullptr)))
        {
            return {};
        }
        D2D1_MAPPED_RECT mapped{};
        if (FAILED(readback_->Map(D2D1_MAP_OPTIONS_READ, &mapped)))
        {
            return {};
        }
        for (UINT row = 0; row < surface_height; ++row)
        {
            std::memcpy(read.data() + (static_cast<std::size_t>(row) * stride),
                        mapped.bits + (static_cast<std::size_t>(row) * mapped.pitch), stride);
        }
        static_cast<void>(readback_->Unmap());
        return read;
    }

    ComPtr<ID2D1DeviceContext> context_;
    ComPtr<ID2D1Image> target_;
    ComPtr<ID2D1Bitmap1> readback_;
    ComPtr<IWICBitmap> wic_;
    ComPtr<ID2D1SolidColorBrush> brush_;
};

// 起動画面の行の見立て（題と名前）と、演出が書き直す行。
constexpr std::array<const char *, 4> shown_names{"NeNe Nib", "notes.txt", "メモ帳の下書き.md",
                                                  "データ.txt"};

[[nodiscard]] std::vector<core::IdlePlayLine> idle_lines()
{
    std::vector<core::IdlePlayLine> lines;
    for (std::size_t row = 0; row < shown_names.size(); ++row)
    {
        lines.push_back(core::IdlePlayLine{shown_names.at(row),
                                           {4 * 256, static_cast<std::int32_t>(row + 1) * 256}});
    }
    return lines;
}

// 窓の見立てを描く順の部品。字の書式は 1 つ（字の縁を持つ）。
class Window final
{
  public:
    Window(Surface &surface, IDWriteTextFormat *format, core::Palette palette)
        : surface_(surface), format_(format), palette_(palette)
    {
    }

    void title() const
    {
        fill(title_band, palette_.title_bar, 1.0F);
        write("NeNe Nib — 無題", core::LayoutRect{12, 4, 400, 28}, palette_.text);
    }

    // 本文の帯の地と起動画面（題・行・鍵の枠の角の丸い面・半透明の選びの面）。
    void start_screen() const
    {
        fill(body_band, palette_.background, 1.0F);
        auto &context = surface_.context();
        context.PushAxisAlignedClip(rect_of(body_band), D2D1_ANTIALIAS_MODE_ALIASED);
        for (std::size_t row = 0; row < shown_names.size(); ++row)
        {
            const auto top = 40 + (static_cast<std::int32_t>(row) * 24);
            write(shown_names.at(row), core::LayoutRect{40, top, 600, top + 22},
                  row == 0 ? palette_.accent : palette_.text);
        }
        surface_.brush()->SetColor(color_of(palette_.panel_border));
        context.FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(420.5F, 150.25F, 520.75F, 176.5F), 5.0F, 5.0F),
            surface_.brush());
        fill(core::LayoutRect{36, 63, 300, 87}, palette_.ime, 0.5F);
        context.PopAxisAlignedClip();
    }

    // ステータスバー（右の端は塗らない・窓の後ろが透ける所）。
    void status() const
    {
        fill(status_band, palette_.status, 1.0F);
        write("1:1  UTF-8  LF", core::LayoutRect{8, 212, 300, 238}, palette_.text);
    }

    // 演出より上に描く札（本文の帯に重なる）。
    void tip() const
    {
        surface_.brush()->SetColor(color_of(palette_.panel));
        surface_.context().FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(30.0F, 24.0F, 260.0F, 52.0F), 4.0F, 4.0F),
            surface_.brush());
        write("C:\\notes\\notes.txt", core::LayoutRect{38, 26, 258, 50}, palette_.text);
    }

    [[nodiscard]] win32::IdlePlayCanvas canvas() const
    {
        return win32::IdlePlayCanvas{&surface_.context(),
                                     surface_.brush(),
                                     body_band,
                                     D2D1::Point2F(20.0F, 40.0F),
                                     cell_width,
                                     cell_height,
                                     2.0F,
                                     cell_height,
                                     palette_};
    }

  private:
    void fill(const core::LayoutRect &area, core::RgbColor color, float alpha) const
    {
        surface_.brush()->SetColor(color_of(color, alpha));
        surface_.context().FillRectangle(rect_of(area), surface_.brush());
    }

    void write(std::string_view text, const core::LayoutRect &area, core::RgbColor color) const
    {
        const auto wide = core::to_utf16(text).value_or(std::wstring{});
        surface_.brush()->SetColor(color_of(color));
        surface_.context().DrawTextW(wide.c_str(), static_cast<UINT32>(wide.size()), format_,
                                     rect_of(area), surface_.brush());
    }

    Surface &surface_;
    IDWriteTextFormat *format_;
    core::Palette palette_;
};

[[nodiscard]] win32::IdlePlayPainter::TextLayout
glyph_layout(IDWriteFactory2 &factory, IDWriteTextFormat *format, const std::string &text)
{
    const auto wide = core::to_utf16(text).value_or(std::wstring{});
    win32::IdlePlayPainter::TextLayout layout;
    static_cast<void>(factory.CreateTextLayout(wide.c_str(), static_cast<UINT32>(wide.size()),
                                               format, 200.0F, cell_height, layout.GetAddressOf()));
    return layout;
}

// 1 つの案と配色の演出を、今の道（窓の全部を描く）と写しの道で描く。写しは最初の frame で 1 回だけ
// 作り、後の frame は写しを写すだけ。
class PlayRun final
{
  public:
    PlayRun(Surface &surface, IDWriteFactory2 &factory, IDWriteTextFormat *format,
            core::Appearance appearance)
        : surface_(surface), factory_(factory), format_(format),
          window_(surface, format, core::palette_for(appearance))
    {
    }

    // 演出の無い窓（演出が何かを描いたかを比べる相手）。
    [[nodiscard]] Pixels bare()
    {
        return surface_.painted(
            [this]
            {
                surface_.context().Clear(D2D1::ColorF(0.0F, 0.0F, 0.0F, 0.0F));
                window_.title();
                window_.start_screen();
                window_.status();
                window_.tip();
            });
    }

    // 今の道: 題名 → 起動画面（幕が隠し切るなら描かない）→ 演出 → ステータス → 札。
    [[nodiscard]] Pixels whole(const core::IdlePlayScene &scene)
    {
        return surface_.painted(
            [this, &scene]
            {
                surface_.context().Clear(D2D1::ColorF(0.0F, 0.0F, 0.0F, 0.0F));
                window_.title();
                if (!win32::IdlePlayPainter::covers(scene))
                {
                    window_.start_screen();
                }
                paint_play(scene);
                window_.status();
                window_.tip();
            });
    }

    // 写しの道: 答えに無い不透明な色で埋めた描く先に、写し（無ければ演出なしの窓を描いて作る）→
    // 演出 → 札。写しを用意できなければ空。
    [[nodiscard]] Pixels over(const core::IdlePlayScene &scene)
    {
        if (backdrop_.prepared(surface_.context(), true, D2D1::SizeU(surface_width, surface_height),
                               96) != win32::FramePaint::over_backdrop)
        {
            return {};
        }
        surface_.smear();
        return surface_.painted(
            [this, &scene]
            {
                record_once();
                backdrop_.copy_to(surface_.context());
                paint_play(scene);
                window_.tip();
            });
    }

    [[nodiscard]] const win32::FrameBackdrop &backdrop() const noexcept
    {
        return backdrop_;
    }

  private:
    void record_once()
    {
        if (backdrop_.recorded())
        {
            return;
        }
        backdrop_.record(surface_.context(),
                         [this]
                         {
                             window_.title();
                             window_.start_screen();
                             window_.status();
                         });
    }

    void paint_play(const core::IdlePlayScene &scene)
    {
        painter_.paint(scene, window_.canvas(), [this](const std::string &text)
                       { return glyph_layout(factory_, format_, text); });
    }

    Surface &surface_;
    IDWriteFactory2 &factory_;
    IDWriteTextFormat *format_;
    Window window_;
    win32::IdlePlayPainter painter_;
    win32::FrameBackdrop backdrop_;
};

[[nodiscard]] core::IdlePlayScene scene_of(core::IdlePlayKind kind, std::uint32_t frame)
{
    return core::idle_play_scene(core::IdlePlayView{kind, 11, 1, frame, std::nullopt}, {60, 8},
                                 idle_lines());
}

// 違った frame の数・演出が何かを描いた frame の数・透ける所が透明に戻らなかった frame の数
// （足していく）。
using Tally = std::array<std::size_t, 3>;

// ステータスバーの右の塗らない所（窓の後ろが透ける所）の 1 画素が透明か。
[[nodiscard]] bool clear_through(const Pixels &pixels)
{
    constexpr std::size_t column = 600;
    constexpr std::size_t row = 225;
    const std::size_t at = ((row * surface_width) + column) * 4;
    return pixels.size() >= at + 4 && pixels.at(at) == 0 && pixels.at(at + 1) == 0 &&
           pixels.at(at + 2) == 0 && pixels.at(at + 3) == 0;
}

void compare_frames(PlayRun &run, core::IdlePlayKind kind, const std::vector<std::uint32_t> &frames,
                    Tally &tally)
{
    const Pixels bare = run.bare();
    for (const auto frame : frames)
    {
        const auto scene = scene_of(kind, frame);
        const Pixels whole = run.whole(scene);
        const Pixels over = run.over(scene);
        tally.at(0) += whole.empty() || whole != over ? 1U : 0U;
        tally.at(1) += whole != bare ? 1U : 0U;
        tally.at(2) += clear_through(whole) && clear_through(over) ? 0U : 1U;
    }
    expect(run.backdrop().pictures() == 1 && run.backdrop().discards() == 0,
           "one backdrop is made for the play and every later frame only copies it");
}

[[nodiscard]] ComPtr<IDWriteTextFormat> body_format(IDWriteFactory2 &factory)
{
    ComPtr<IDWriteTextFormat> format;
    if (FAILED(factory.CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 15.0F,
                                        L"ja-jp", format.GetAddressOf())))
    {
        return nullptr;
    }
    return format;
}

// A は雫が溜まる途中、B は走る途中、C は離れる前・隠し切って漂う・戻る・周の終わり（幕 0）。
const std::vector<std::uint32_t> ink_frames{20, 90, 240, 600};
const std::vector<std::uint32_t> pen_frames{10, 75, 200, 480};
const std::vector<std::uint32_t> unravel_frames{30, 180, 300, 520, 640, 690, 730};

[[nodiscard]] std::size_t covering_frames()
{
    std::size_t covered = 0;
    for (const auto frame : unravel_frames)
    {
        covered +=
            win32::IdlePlayPainter::covers(scene_of(core::IdlePlayKind::unravel, frame)) ? 1U : 0U;
    }
    return covered;
}

void check_pixels(Surface &surface, const char *where)
{
    auto factory = directwrite_factory();
    const auto format = factory == nullptr ? nullptr : body_format(*factory.Get());
    if (format == nullptr)
    {
        unmeasured("a DirectWrite text format for the backdrop pixels");
        return;
    }
    Tally tally{0, 0, 0};
    for (const auto appearance : {core::Appearance::dark, core::Appearance::light})
    {
        PlayRun ink(surface, *factory.Get(), format.Get(), appearance);
        compare_frames(ink, core::IdlePlayKind::ink, ink_frames, tally);
        PlayRun pen(surface, *factory.Get(), format.Get(), appearance);
        compare_frames(pen, core::IdlePlayKind::pen, pen_frames, tally);
        PlayRun unravel(surface, *factory.Get(), format.Get(), appearance);
        compare_frames(unravel, core::IdlePlayKind::unravel, unravel_frames, tally);
    }
    const std::string label = std::string{"over the backdrop ("} + where +
                              ") every A, B and C frame has the same pixels as the whole window";
    expect(tally.at(0) == 0, label.c_str());
    const std::string clear = std::string{"over the backdrop ("} + where +
                              ") the unpainted corner is transparent again over an opaque target";
    expect(tally.at(2) == 0, clear.c_str());
    const std::size_t compared =
        2 * (ink_frames.size() + pen_frames.size() + unravel_frames.size());
    const std::size_t covered = covering_frames();
    expect(tally.at(1) * 4 >= compared * 3 && covered > 0 && covered < unravel_frames.size(),
           "most compared frames draw the play and C has covering and thin veils");
}

// 写しを作った回と捨てた回（決定 2・5・6）。
void check_counts(ID2D1DeviceContext &context)
{
    win32::FrameBackdrop backdrop;
    const auto size = D2D1::SizeU(surface_width, surface_height);
    expect(backdrop.prepared(context, false, size, 96) == win32::FramePaint::whole &&
               backdrop.pictures() == 0 && backdrop.discards() == 0,
           "without a backdrop a whole frame makes and drops nothing");
    expect(backdrop.prepared(context, true, size, 96) == win32::FramePaint::over_backdrop &&
               backdrop.pictures() == 1 && !backdrop.recorded(),
           "the first play frame makes one empty backdrop");
    backdrop.record(context, [] {});
    expect(backdrop.recorded() &&
               backdrop.prepared(context, true, size, 96) == win32::FramePaint::over_backdrop &&
               backdrop.pictures() == 1 && backdrop.recorded(),
           "the next play frame keeps the recorded backdrop");
    expect(backdrop.prepared(context, false, size, 96) == win32::FramePaint::whole &&
               backdrop.discards() == 1 && !backdrop.holds(size, 96),
           "a repaint that is not the motion signal drops the backdrop");
    static_cast<void>(backdrop.prepared(context, true, size, 96));
    expect(backdrop.prepared(context, true, D2D1::SizeU(320, 200), 96) ==
                   win32::FramePaint::over_backdrop &&
               backdrop.pictures() == 3 && backdrop.discards() == 2 &&
               backdrop.holds(D2D1::SizeU(320, 200), 96),
           "a new size drops the backdrop and makes one of the new size");
    expect(backdrop.prepared(context, true, D2D1::SizeU(320, 200), 144) ==
                   win32::FramePaint::over_backdrop &&
               backdrop.pictures() == 4 && backdrop.discards() == 3,
           "a new DPI drops the backdrop and makes another");
    const UINT32 most = context.GetMaximumBitmapSize();
    expect(backdrop.prepared(context, true, D2D1::SizeU(most + 1, 10), 144) ==
                   win32::FramePaint::whole &&
               backdrop.pictures() == 4 && backdrop.discards() == 4 &&
               !backdrop.holds(D2D1::SizeU(most + 1, 10), 144),
           "a backdrop over the device limit is not made and the frame is drawn whole");
    expect(backdrop.prepared(context, true, D2D1::SizeU(0, 10), 144) == win32::FramePaint::whole &&
               backdrop.pictures() == 4,
           "an empty size is drawn whole");
    static_cast<void>(backdrop.prepared(context, true, size, 96));
    backdrop.discard();
    backdrop.discard();
    expect(backdrop.discards() == 5 && !backdrop.recorded(),
           "releasing drops a held backdrop once");
}

// 写しを使う frame の判定の表（決定 2）。理由 2 つ × 動き × 粒 × 演出の 16 通りのうち 1 通りだけ。
void verify_backdrop_choice()
{
    std::size_t wanted = 0;
    for (unsigned row = 0; row < 16U; ++row)
    {
        const auto cause =
            (row & 8U) != 0 ? win32::RepaintCause::other : win32::RepaintCause::motion_signal;
        wanted +=
            win32::frame_backdrop_wanted(cause, (row & 4U) != 0, (row & 2U) != 0, (row & 1U) != 0)
                ? 1U
                : 0U;
    }
    expect(wanted == 1 &&
               win32::frame_backdrop_wanted(win32::RepaintCause::motion_signal, false, false, true),
           "only a motion signal repaint with the play shown and no caret motion or sparks uses "
           "the backdrop");
    constexpr auto signal = win32::RepaintCause::motion_signal;
    constexpr auto other = win32::RepaintCause::other;
    expect(win32::merged_cause(signal, signal) == signal &&
               win32::merged_cause(signal, other) == other &&
               win32::merged_cause(other, signal) == other &&
               win32::merged_cause(other, other) == other,
           "held repaint causes merge to other when any one is other (the four rows)");
    expect(win32::merged_cause(std::nullopt, signal) == signal &&
               win32::merged_cause(std::nullopt, other) == other,
           "the first cause after a paint is held as it is");
    expect(win32::paints_whole(win32::FramePaint::whole) &&
               !win32::paints_whole(win32::FramePaint::over_backdrop),
           "a whole frame turns the text layout frame and a backdrop frame does not");
}
} // namespace

void verify_idle_play_backdrop()
{
    verify_backdrop_choice();
    win32::DeviceWarmup warmup;
    auto warp = Surface::warp(warmup);
    if (warp.has_value())
    {
        check_counts(warp.value().context());
        check_pixels(warp.value(), "WARP device");
    }
    else
    {
        unmeasured("a WARP Direct2D device for the backdrop");
    }
    auto software = Surface::software();
    if (software.has_value())
    {
        check_pixels(software.value(), "software target");
    }
    else
    {
        unmeasured("a software Direct2D target for the backdrop");
    }
}
} // namespace nenenib::tests::ui
