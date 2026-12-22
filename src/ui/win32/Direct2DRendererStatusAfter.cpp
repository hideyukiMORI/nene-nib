// Direct2DRenderer のステータスバーのモードの文の後ろ（録画・診断の文）と Vim の showcmd（#2356）。
// 本体の翻訳単位が CNF-014 の 3,000 行に届くので、ここへ分けた。
#include "Direct2DRenderer.hpp"

#include "Direct2DRendererDetail.hpp"
#include "DisplayForm.hpp"
#include "DisplayFormLabel.hpp"
#include "EditorFrame.hpp"
#include "LayoutRect.hpp"
#include "StatusBarLayout.hpp"

#include <cmath>
#include <cstdint>
#include <string>

namespace nenenib::ui::win32
{
using detail::to_rect;

namespace
{
// モード表示の文字と `recording @a` のあいだ（ADR 0046 の決定 8）。
constexpr float recording_gap_dips = 12.0F;
} // namespace

// 打ちかけの鍵と VISUAL の大きさ（#2356・D170 の (4)）。ステータスの字（左寄せの
// guide_status_format_・新しい書式は作らない）で、色は text（右の項目の muted より明るく、今の状態
// と文書の事実を分ける）。長い字は欄で切る。
void Direct2DRenderer::draw_shown_command(const application::EditorFrame &frame,
                                          const core::LayoutRect &area)
{
    if (frame.shown_command.empty() || core::width_of(area) <= 0)
    {
        return;
    }
    context_->PushAxisAlignedClip(to_rect(area), D2D1_ANTIALIAS_MODE_ALIASED);
    write_status(frame.shown_command, formats_.guide_status.Get(), area, frame.palette.text);
    context_->PopAxisAlignedClip();
}

// モード表示の文字の直後から右の項目の手前までの欄（core::status_after_mode）に、録画中のマクロ
// （ADR 0046 の決定 8・Vim のコマンド行と同じ `recording @a` を muted）か、キャレットの上の診断の文
// （ADR 0161 の 2026-11-24 の追補・text）を書く。2 つは排他（録画中は文が無い）。
// 長い文は欄で切る。色はトークンだけ（ADR 0008 決定 8）。
void Direct2DRenderer::draw_after_mode(const application::EditorFrame &frame,
                                       const core::StatusBarLayout &layout,
                                       const StatusTextLayout &mode,
                                       const core::LayoutRect &command)
{
    const bool recording = frame.recording.has_value();
    if (!recording && !frame.diagnostic_message.has_value())
    {
        return;
    }
    DWRITE_TEXT_METRICS metrics{};
    if (!mode.layout || FAILED(mode.layout->GetMetrics(&metrics)))
    {
        return;
    }
    const auto left = layout.mode.left +
                      static_cast<std::int32_t>(std::ceil(metrics.widthIncludingTrailingWhitespace +
                                                          scaled(recording_gap_dips)));
    // 表示形式の印を書く frame は印の手前まで（印は layout の欄に書く・#1658）。
    const bool marked =
        !core::display_form_label(frame.display).empty() && core::width_of(layout.display) > 0;
    const auto area = core::status_after_mode(layout, left, marked, command);
    if (core::width_of(area) <= 0)
    {
        return;
    }
    const std::string shown = recording ? std::string("recording @") + frame.recording.value()
                                        : std::string(frame.diagnostic_message.value().text());
    context_->PushAxisAlignedClip(to_rect(area), D2D1_ANTIALIAS_MODE_ALIASED);
    write_status(shown, formats_.command.Get(), area,
                 recording ? frame.palette.muted : frame.palette.text);
    context_->PopAxisAlignedClip();
}
} // namespace nenenib::ui::win32
