// Direct2DRenderer のもう 1 つの枠と境界と操作中の枠の印（ADR 0148 の決定 8 と 2026-12-10 の
// 追補・#2233）。本体の翻訳単位が CNF-014 の 3,000 行を越えたので、ここへ分けた。
#include "Direct2DRenderer.hpp"

#include "BodyPane.hpp"
#include "EditorFrame.hpp"
#include "PaneEmphasis.hpp"
#include "PaneEmphasisCanvas.hpp"
#include "PaneEmphasisPainter.hpp"
#include "PaneLayouts.hpp"
#include "PaneRole.hpp"

#include <variant>

namespace nenenib::ui::win32
{
// もう 1 つの枠と境界（ADR 0148 の決定 8・採用案の案 A）。境界は panel_border の 1 本。frame に
// もう 1 つの枠が載らない間（見つからない文書）も、その側の帯は背景で塗る。受け身の本文の枠には、
// 中身の後・境界の前に幕を重ねる（2026-12-10 の追補の決定 3・5）。1 枠は最初の分岐で返る。
void Direct2DRenderer::draw_other_body(const application::EditorFrame &frame,
                                       const core::PaneLayouts &panes,
                                       const core::PaneEmphasis &emphasis)
{
    const auto layout = core::other_pane_layout(panes, frame.active_side);
    // プレビューを描かない frame は、プレビューの画像の bitmap と画素の参照を放す（ADR 0155 の
    // 追補 63・分岐は足さず、もともとプレビューでない道で呼ぶ）。
    if (!layout.has_value())
    {
        preview_.release();
        return;
    }
    if (!frame.other.has_value())
    {
        preview_.release();
        draw_pane(frame, BodyPane{layout.value(), {}, {}, frame.caret, PaneRole::passive});
    }
    else
    {
        std::visit([this, &frame, &layout](const auto &other)
                   { this->draw_other(frame, layout.value(), other); }, frame.other.value());
    }
    PaneEmphasisPainter::veil(emphasis_canvas(frame), emphasis, panes);
    if (panes.divider.has_value())
    {
        fill(panes.divider.value(), frame.palette.panel_border);
    }
}

PaneEmphasisCanvas Direct2DRenderer::emphasis_canvas(const application::EditorFrame &frame) const
{
    return PaneEmphasisCanvas{context_.Get(), brush_.Get(), frame.palette, dpi_};
}
} // namespace nenenib::ui::win32
