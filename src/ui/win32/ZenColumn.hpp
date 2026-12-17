#pragma once

#include "BodyTextLayouts.hpp"
#include "EditorSettings.hpp"
#include "LayoutRect.hpp"
#include "PaneLayouts.hpp"

#include <cstdint>

namespace nenenib::ui::win32
{
// Zen の本文の枠（ADR 0208 の決定 4）。桁の幅は本文の書式の 1 桁（BodyTextLayouts::cell・格子の
// 1 升と同じ所）で測り、測れなければ 0（core が 0.6 em で見積もる）。書式の鍵（字体・大きさ・行の
// 高さ・DPI・折り返し）は本文を描く問いと同じにして、保持を捨てない。窓（行数と当たり）と renderer
// （描画）が同じこの 1 本を引く。client は窓の client 領域（左上が原点）。
[[nodiscard]] core::PaneLayouts zen_panes(BodyTextLayouts &layouts,
                                          const core::EditorSettings &settings,
                                          core::LayoutRect client, std::uint32_t dpi);
} // namespace nenenib::ui::win32
