// 行番号の欄の字（行番号と巨大な行の印）。Zen の分岐はここの入口の 1 つ（ADR 0208 の決定 5）。
#include "Direct2DRenderer.hpp"

#include "BodyPane.hpp"
#include "EditorFrame.hpp"
#include "GutterLabels.hpp"
#include "ZenMode.hpp"

#include <cstdint>
#include <string_view>

namespace nenenib::ui::win32
{
namespace
{
// text の表示の巨大な行の印 `»`（ADR 0139 の決定 2）。
constexpr std::string_view giant_mark = "\xC2\xBB";

// 行番号の欄の中の文字の枠。右寄せの番号は右に余白を置き、左寄せ（relativenumber のキャレットの
// 行・#1041）は同じ幅の余白を左にも置く（左右対称）。
[[nodiscard]] core::LayoutRect
gutter_number_area(core::LayoutRect cell, core::GutterAlignment alignment, std::int32_t padding)
{
    if (alignment == core::GutterAlignment::leading)
    {
        cell.left += padding;
    }
    cell.right -= padding;
    return cell;
}
} // namespace

void Direct2DRenderer::draw_row_number(const application::EditorFrame &frame, const BodyPane &pane,
                                       core::LineNumber number, std::int32_t top)
{
    // Zen では行番号の欄が無い（幅 0 の欄に文字組みを作らない）。
    if (frame.zen == core::ZenMode::on)
    {
        return;
    }
    const auto &body = pane.body;
    const bool current = pane.role == PaneRole::active && number == pane.caret.position.line;
    const auto label =
        core::gutter_label(number, pane.caret.position.line, frame.settings.relativenumber);
    write_gutter(
        label.text, label.alignment,
        gutter_number_area({body.gutter.left, top, body.gutter.right, top + body.line_height},
                           label.alignment, gutter_padding(frame.settings)),
        current ? frame.palette.text : frame.palette.gutter);
}

// 巨大な行の印は行番号の隣の 1 文字（ADR 0139 の決定 2）。行番号の右の余白に置く。Zen では欄が
// 無いので描かない（左の余白に出さない）。
void Direct2DRenderer::draw_giant_mark(const application::EditorFrame &frame,
                                       const core::BodyLayout &body, std::int32_t top)
{
    if (frame.zen == core::ZenMode::on)
    {
        return;
    }
    write_gutter(giant_mark, core::GutterAlignment::trailing,
                 core::LayoutRect{body.gutter.right - gutter_padding(frame.settings), top,
                                  body.gutter.right, top + body.line_height},
                 frame.palette.giant_mark);
}
} // namespace nenenib::ui::win32
