// 演出だけが進む frame は、演出の無い窓の絵の写しの上に描く（ADR 0203 の 2026-12-09 の追補・
// #2205）。写しを使うかは窓が積んだ描き直しの理由と ui の純関数 frame_backdrop_wanted の 1 本が
// 決め、ここは写しを用意し・描き・写す。写しを使う frame は窓の全部の絵（題名の帯・本文の面・
// エクスプローラー・ミニマップ・ステータスバー）を描かず、写しを写して演出を重ね、その上に面と札を
// 今と同じ順で描く（本文の帯の上に描かれうる物は全部、演出より後）。swap chain・DirectComposition・
// Present(0, 0) の作りは変えない（ADR 0007 / 0132・back buffer は毎回全部が正しい絵）。
#include "Direct2DRenderer.hpp"

#include "RenderFailure.hpp"
#include "StartScreenLayout.hpp"
#include "WindowTimer.hpp"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <winerror.h>

namespace nenenib::ui::win32
{
FramePaint Direct2DRenderer::prepare_frame(RepaintCause cause, bool idle_play_shown)
{
    // 覆いの子窓（WARP の仮の renderer）の間は写しを使わない（決定 2 の道を閉じる）。
    bool wanted = !provisional_ &&
                  frame_backdrop_wanted(cause, caret_motion_.generation().has_value(),
                                        caret_sparks_.generation().has_value(), idle_play_shown);
    DXGI_SWAP_CHAIN_DESC1 description{};
    wanted = wanted && SUCCEEDED(swap_chain_->GetDesc1(&description));
    return backdrop_.prepared(*context_.Get(), wanted,
                              D2D1::SizeU(description.Width, description.Height), dpi_);
}

const FrameBackdrop &Direct2DRenderer::backdrop() const noexcept
{
    return backdrop_;
}

std::expected<void, RenderFailure>
Direct2DRenderer::drawn_frame(const application::EditorFrame &frame, FramePaint paint)
{
    // 写しの大きさは swap chain の buffer の大きさ（描く先と同じ）。演出と起動画面の無い frame・
    // 大きさが合わない frame は全部を描く。
    const bool over = !paints_whole(paint) && frame.idle_play.has_value() &&
                      frame.start_screen.has_value() &&
                      backdrop_.holds(surface_->GetPixelSize(), dpi_);
    if (over)
    {
        auto drawn = draw_over_backdrop(frame);
        if (drawn)
        {
            return drawn;
        }
        // 失敗した frame の写しは信じない。ミニマップの命令の失敗なら今の道で描き直す。
        backdrop_.discard();
        return minimap_failed_ ? redraw_without_minimap_bitmap(frame) : drawn;
    }
    backdrop_.discard();
    auto drawn = draw(frame, surface_.Get());
    if (!drawn && minimap_failed_)
    {
        drawn = redraw_without_minimap_bitmap(frame);
    }
    return drawn;
}

std::expected<void, RenderFailure>
Direct2DRenderer::draw_over_backdrop(const application::EditorFrame &frame)
{
    text_failure_.reset();
    minimap_failed_ = false;
    context_->SetTarget(surface_.Get());
    context_->BeginDraw();
    const auto shape = window_shape(frame);
    // 写しを作る回だけ窓の全部を描く（行番号の保持の frame もこの回だけ回す）。
    if (!backdrop_.recorded())
    {
        gutter_layouts_.begin();
        backdrop_.record(*context_.Get(), [this, &frame, &shape] { draw_window(frame, shape); });
        gutter_layouts_.end();
    }
    backdrop_.copy_to(*context_.Get());
    draw_backdrop_play(frame, shape.body);
    draw_overlays(frame, shape);
    return ended_window(frame);
}

// draw_start_screen の演出の層と同じ値（起動画面の配置・同じ絵）。写しの起動画面の上に重ねる。
void Direct2DRenderer::draw_backdrop_play(const application::EditorFrame &frame,
                                          const core::BodyLayout &body)
{
    if (!frame.start_screen.has_value())
    {
        return;
    }
    const auto &view = frame.start_screen.value();
    const auto layout = core::start_screen_layout(
        body, dpi_, core::start_screen_shape(view.entries, view.lists_read),
        start_key_width(view.keys));
    if (!layout.has_value())
    {
        return;
    }
    const auto scene = idle_play_scene_of(frame, body, view, layout.value());
    if (scene.has_value())
    {
        draw_idle_play(frame, body, scene.value());
    }
}

// render の frame の待ちが立たなかったとき（ADR 0133 の 2026-12-15 の追補・#2287）。一時の GPU の
// 停止は device が生きたまま待ちだけが切れる。外れていれば作り直しの道（device lost）へ。
RenderFailure Direct2DRenderer::missed_frame() const
{
    return FAILED(device_->GetDeviceRemovedReason()) ? RenderFailure::device_lost
                                                     : RenderFailure::frame_wait;
}
} // namespace nenenib::ui::win32
