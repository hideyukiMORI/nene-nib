// #2186 の段 1 のレビュー m4-6: 選んだ文字の掴みの窓の側の判定（ドラッグの距離・鍵の繰り返し・
// 落とす点）。窓は作らず、窓の手続きが呼ぶ 3 本（TextDragPointer.hpp）を確かめる。限界: 捕まえ
// （SetCapture / WM_CAPTURECHANGED）とマウスの形は窓の手続きの中で、ここでは縛らない。
#include "FontSize.hpp"
#include "LayoutRect.hpp"
#include "PaneLayouts.hpp"
#include "PaneSide.hpp"
#include "PaneSplit.hpp"
#include "SplitLayout.hpp"
#include "TextDragPointer.hpp"
#include "WindowChecks.hpp"

#include <windows.h>

#include <optional>

namespace nenenib::tests::ui
{
namespace
{
namespace core = nenenib::core;
using nenenib::ui::win32::beyond_drag_distance;
using nenenib::ui::win32::repeated_key;
using nenenib::ui::win32::text_drop_inside;

constexpr core::LayoutRect client{0, 0, 800, 600};

[[nodiscard]] core::PaneLayouts panes_of(core::SplitLayout layout)
{
    return core::pane_layouts(client, 96, core::default_font_size(), core::PaneSplit{layout, {}});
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
    const auto single = panes_of(core::SplitLayout::none);
    const auto &body = single.first;
    const LONG x = body.content.left + 10;
    const LONG middle = (body.band.top + body.band.bottom) / 2;
    expect(dropped_at(text_drop_inside(single, core::PaneSide::first, POINT{x, middle}), x, middle),
           "a point on the body is dropped where it is");
    expect(dropped_at(text_drop_inside(single, core::PaneSide::first, POINT{x, 0}), x,
                      body.band.top) &&
               dropped_at(text_drop_inside(single, core::PaneSide::first, POINT{x, 900}), x,
                          body.band.bottom - 1),
           "above and below the body the point goes to the edge while the body scrolls");
    expect(!text_drop_inside(single, core::PaneSide::first, POINT{body.band.right, middle}) &&
               !text_drop_inside(single, core::PaneSide::first, POINT{body.band.left - 1, middle}),
           "beside the body nothing is dropped");
    const auto split = panes_of(core::SplitLayout::horizontal);
    expect(split.second.has_value(), "a horizontal split has a second pane");
    if (!split.second.has_value())
    {
        return;
    }
    const auto &second = split.second.value();
    const LONG lower = (second.band.top + second.band.bottom) / 2;
    expect(
        !text_drop_inside(split, core::PaneSide::first, POINT{x, lower}) &&
            dropped_at(text_drop_inside(split, core::PaneSide::second, POINT{x, lower}), x, lower),
        "the other pane is never a drop target, the active one is");
    expect(dropped_at(text_drop_inside(split, core::PaneSide::second, POINT{x, 900}), x,
                      second.band.bottom - 1),
           "below the lower pane the point goes to its last pixel");
}
} // namespace

void verify_text_drag_pointer()
{
    verify_drag_distance();
    verify_repeated_keys();
    verify_drop_points();
}
} // namespace nenenib::tests::ui
