// #2186 の段 1 のレビュー m4-6: 選んだ文字の掴みの窓の側の判定（ドラッグの距離・鍵の繰り返し・
// 帯の上・落とす点）。窓は作らず、窓の手続きが呼ぶ 4 本（TextDragPointer.hpp）を確かめる。限界:
// 捕まえ （SetCapture / WM_CAPTURECHANGED）とマウスの形は窓の手続きの中で、ここでは縛らない。
#include "FontSize.hpp"
#include "LayoutRect.hpp"
#include "PaneLayouts.hpp"
#include "PaneSide.hpp"
#include "PaneSplit.hpp"
#include "SplitLayout.hpp"
#include "StatusBarLayout.hpp"
#include "TextDragPointer.hpp"
#include "TitleBarInput.hpp"
#include "TitleBarLayout.hpp"
#include "WindowChecks.hpp"

#include <windows.h>

#include <optional>

namespace nenenib::tests::ui
{
namespace
{
namespace core = nenenib::core;
using nenenib::ui::win32::beyond_drag_distance;
using nenenib::ui::win32::over_window_bars;
using nenenib::ui::win32::repeated_key;
using nenenib::ui::win32::text_drop_inside;
using nenenib::ui::win32::WindowBars;

constexpr core::LayoutRect client{0, 0, 800, 600};

[[nodiscard]] core::PaneLayouts panes_of(core::SplitLayout layout)
{
    return core::pane_layouts(client, 96, core::default_font_size(), core::PaneSplit{layout, {}});
}

[[nodiscard]] WindowBars bars_of_client()
{
    return {
        core::title_bar_layout(core::TitleBarInput{client.right, 96, 1, 0, 0, std::nullopt}).band,
        core::status_bar_layout(client.right, client.bottom, 96).band};
}

[[nodiscard]] bool dropped_at(const std::optional<POINT> &point, LONG x, LONG y)
{
    return point.has_value() && point.value().x == x && point.value().y == y;
}

void verify_drag_distance()
{
    constexpr SIZE distance{4, 4};
    expect(!beyond_drag_distance(POINT{100, 100}, POINT{104, 96}, distance),
           "a move within the drag distance only holds the text");
    expect(beyond_drag_distance(POINT{100, 100}, POINT{105, 100}, distance) &&
               beyond_drag_distance(POINT{100, 100}, POINT{100, 95}, distance),
           "a move past the drag distance on either axis grabs the text");
}

void verify_repeated_keys()
{
    expect(!repeated_key(LPARAM{1}) && repeated_key(LPARAM{1} << 30) &&
               repeated_key((LPARAM{1} << 30) | LPARAM{1}),
           "only bit 30 of a key press marks it as repeated");
}

void verify_drop_points()
{
    const auto bars = bars_of_client();
    const auto single = panes_of(core::SplitLayout::none);
    const auto &body = single.first;
    const LONG x = body.content.left + 10;
    const LONG middle = (body.band.top + body.band.bottom) / 2;
    const auto drop = [&](LONG across, LONG down)
    { return text_drop_inside(single, core::PaneSide::first, bars, POINT{across, down}); };
    expect(dropped_at(drop(x, middle), x, middle), "a point on the body is dropped where it is");
    expect(dropped_at(drop(x, -1), x, body.band.top) &&
               dropped_at(drop(x, client.bottom), x, body.band.bottom - 1),
           "above and below the window the point goes to the edge while the body scrolls");
    expect(dropped_at(drop(x, body.band.bottom - 1), x, body.band.bottom - 1) &&
               dropped_at(drop(x, body.band.top), x, body.band.top),
           "the first and last pixels of the body are still drop targets");
    expect(!drop(body.band.right, middle) && !drop(body.band.left - 1, middle),
           "beside the body nothing is dropped");
}

// #2259: ステータスバーとタブの帯の上は落とせない。帯の最初と最後の画素まで。
void verify_window_bars()
{
    const auto bars = bars_of_client();
    const auto single = panes_of(core::SplitLayout::none);
    const auto &body = single.first;
    const LONG x = body.content.left + 10;
    const auto dropped = [&](LONG down)
    { return text_drop_inside(single, core::PaneSide::first, bars, POINT{x, down}).has_value(); };
    expect(!dropped(body.band.bottom) && !dropped(client.bottom - 1),
           "on the status bar nothing is dropped");
    expect(!dropped(0) && !dropped(body.band.top - 1), "on the tab band nothing is dropped");
    expect(over_window_bars(bars, POINT{x, body.band.bottom}) &&
               over_window_bars(bars, POINT{x, client.bottom - 1}) &&
               over_window_bars(bars, POINT{x, 0}),
           "a point on the status bar or the tab band is on a window bar");
    expect(!over_window_bars(bars, POINT{x, body.band.top}) &&
               !over_window_bars(bars, POINT{x, body.band.bottom - 1}) &&
               !over_window_bars(bars, POINT{x, -1}) &&
               !over_window_bars(bars, POINT{x, client.bottom}),
           "the body and the outside of the window are not on a window bar");
}

void verify_split_drop_points()
{
    const auto bars = bars_of_client();
    const auto split = panes_of(core::SplitLayout::horizontal);
    expect(split.second.has_value(), "a horizontal split has a second pane");
    if (!split.second.has_value())
    {
        return;
    }
    const auto &second = split.second.value();
    const LONG x = second.content.left + 10;
    const LONG lower = (second.band.top + second.band.bottom) / 2;
    const auto drop = [&](core::PaneSide active, LONG down)
    { return text_drop_inside(split, active, bars, POINT{x, down}); };
    expect(!drop(core::PaneSide::first, lower) &&
               dropped_at(drop(core::PaneSide::second, lower), x, lower),
           "the other pane is never a drop target, the active one is");
    expect(dropped_at(drop(core::PaneSide::second, client.bottom), x, second.band.bottom - 1),
           "below the window the point goes to the last pixel of the lower pane");
    expect(!drop(core::PaneSide::first, second.band.bottom) &&
               !drop(core::PaneSide::second, second.band.bottom),
           "the status bar is not a drop target from either pane");
}
} // namespace

void verify_text_drag_pointer()
{
    verify_drag_distance();
    verify_repeated_keys();
    verify_drop_points();
    verify_window_bars();
    verify_split_drop_points();
}
} // namespace nenenib::tests::ui
