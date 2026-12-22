// Direct2DRenderer の探して見る面のプレビュー欄の群（ADR 0189 の決定 5・#1785 / #1793）。本体の
// 翻訳単位が CNF-014 の 3,000 行を越えたので、欄の書式・描画・面の開閉の後始末をここへ分けた。
#include "Direct2DRenderer.hpp"

#include "EditorFrame.hpp"
#include "PaletteLayout.hpp"
#include "PanelFormat.hpp"
#include "PanelTextFormats.hpp"
#include "PreviewPanePainter.hpp"
#include "PreviewPaneText.hpp"

#include <cstdint>

namespace nenenib::ui::win32
{
PreviewPaneText Direct2DRenderer::preview_pane_text() const
{
    return PreviewPaneText{formats_.factory.Get(),        formats_.preview_line.Get(),
                           formats_.preview_number.Get(), formats_.preview_name.Get(),
                           formats_.preview_note.Get(),   dpi_};
}

void Direct2DRenderer::draw_preview_pane(const application::EditorFrame &frame,
                                         const core::PaletteLayout &layout)
{
    if (!frame.command_palette.has_value())
    {
        return;
    }
    // 守り: panels_drawn と組（作るのは描く前の panel_formats_ready・#2370 の 2 本目）。
    if (!panel_formats_drawable(formats_, PanelFormat::preview))
    {
        return;
    }
    PreviewPanePainter painter(*context_.Get(), *brush_.Get(), preview_pane_text(),
                               preview_layouts_);
    painter.paint(frame.command_palette.value().preview, layout, frame.palette, frame.body);
}

// 面が開いていれば描き、閉じていれば行とプレビュー欄の文字組みを捨てる（#900・ADR 0189）。
void Direct2DRenderer::draw_open_palette(const application::EditorFrame &frame, std::int32_t width,
                                         std::int32_t height)
{
    if (frame.command_palette.has_value())
    {
        const auto &palette = frame.command_palette.value();
        draw_palette(frame,
                     core::palette_layout(width, height, dpi_, {palette.total, palette.placement}));
    }
    else
    {
        // 面を閉じたら行の文字組みを捨てる。開くたびに作り直す（#900）。プレビュー欄も同じ。
        palette_layouts_.clear();
        preview_layouts_.clear();
    }
}
} // namespace nenenib::ui::win32
