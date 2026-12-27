#pragma once

#include "BodyLayout.hpp"
#include "LayoutRect.hpp"
#include "PaneLayouts.hpp"
#include "PaneSide.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>

// 選んだ文字の掴み（#2186 の段 1）の窓の側の判定。窓の手続きはこの 4 本を呼ぶだけで、窓を作らずに
// nib_window_tests が縛る（レビュー m4-6）。
namespace nenenib::ui::win32
{
// 押した点から OS のドラッグの距離（SM_CXDRAG / SM_CYDRAG）を越えたか。越えるまでは掴みかけで、
// 離せば今のクリック（仮の決め 3）。
[[nodiscard]] inline bool beyond_drag_distance(POINT press, POINT point, SIZE distance) noexcept
{
    return std::abs(point.x - press.x) > distance.cx || std::abs(point.y - press.y) > distance.cy;
}

// 押し続けた鍵の繰り返し（WM_KEYDOWN の LPARAM の bit 30）。掴みの Esc と Ctrl は繰り返しを
// 食べるだけで、描き直さない（レビュー n6）。
[[nodiscard]] constexpr bool repeated_key(LPARAM data) noexcept
{
    constexpr LPARAM repeated_key_bit = LPARAM{1} << 30;
    return (data & repeated_key_bit) != 0;
}

// タブの帯とステータスバーの矩形（描画と同じ core の配置から引く・順は問わない）。
using WindowBars = std::array<core::LayoutRect, 2>;

// 点がタブの帯かステータスバーの上か。掴んだ文字を落とせない（#2259）。窓の外は偽。
[[nodiscard]] inline bool over_window_bars(const WindowBars &bars, POINT point) noexcept
{
    return std::ranges::any_of(bars, [&point](const core::LayoutRect &bar)
                               { return core::contains(bar, point.x, point.y); });
}

// 落とす点（client の座標）。もう 1 つの枠と、操作中の枠の横の外（面・エクスプローラー）は値なし
// （段 2 まではそこへ落とさない・仮の決め 7）。タブの帯とステータスバーの上も値なし
// （自動の送りは続くが印は消える・#2259）。
// ほかの縦の外（窓の外・枠の境界・Zen の空き）は枠の端の画素へ丸め、窓の端の自動の送りの間も印を
// 出してそこへ落とせる（選択のドラッグと同じ・レビュー m3）。
[[nodiscard]] inline std::optional<POINT> text_drop_inside(const core::PaneLayouts &panes,
                                                           core::PaneSide active,
                                                           const WindowBars &bars,
                                                           POINT point) noexcept
{
    const core::BodyLayout body = core::active_pane_layout(panes, active);
    const auto other = core::other_pane_layout(panes, active);
    if (over_window_bars(bars, point) ||
        (other.has_value() && core::contains(other.value().band, point.x, point.y)) ||
        point.x < body.band.left || point.x >= body.band.right)
    {
        return std::nullopt;
    }
    const LONG lowest = std::max<LONG>(body.band.top, body.band.bottom - 1);
    return POINT{point.x, std::clamp<LONG>(point.y, body.band.top, lowest)};
}
} // namespace nenenib::ui::win32
