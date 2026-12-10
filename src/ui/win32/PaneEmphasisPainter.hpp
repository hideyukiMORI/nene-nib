#pragma once

#include "PaneEmphasis.hpp"
#include "PaneEmphasisCanvas.hpp"
#include "PaneLayouts.hpp"

namespace nenenib::ui::win32
{
// 操作中の枠の印を描く（ADR 0148 の 2026-12-10 の追補の決定 2・3・5・#2233）。
// 何をどの側に描くかは core の pane_emphasis が決め、ここは値を描くだけ。
// 幕は受け身の枠の中身の後・境の前に、線は操作中の枠の中身の後に呼ぶ
// （描く順は呼び手の Direct2DRenderer が守る）。
class PaneEmphasisPainter final
{
  public:
    // emphasis.veil の側の帯（行番号の欄を含む）に background を veil_alpha で重ねる。値なしか 1 枠
    // （second が無い）なら何も描かない。
    static void veil(const PaneEmphasisCanvas &canvas, const core::PaneEmphasis &emphasis,
                     const core::PaneLayouts &panes);
    // emphasis.line の側の帯の上端に accent の線（core::pane_line_rect）を引く。値なしか 1 枠なら
    // 何も描かない。
    static void line(const PaneEmphasisCanvas &canvas, const core::PaneEmphasis &emphasis,
                     const core::PaneLayouts &panes);
};
} // namespace nenenib::ui::win32
