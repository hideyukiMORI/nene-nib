#pragma once

#include "AutosaveId.hpp"
#include "TabGrab.hpp"
#include "TabHeld.hpp"
#include "TitleBarHit.hpp"
#include "TitleBarLayout.hpp"
#include "TitleBarTarget.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace nenenib::ui::win32
{
// 帯のタブのドラッグの押し・動き・帯の端の送り・Esc（ADR 0056 の 2026-12-22 の追補・#2437）。窓の
// 手続きは押しの覚え tab_grab_ の次の値と送る行き先（意図 DragTab の位置）をこの 1 本から写す（窓の
// 試験 --tab-drag はメッセージの代わりに点の列をここへ流す・SplitPress と同じ形）。落ちる位置と
// 送る向きは core の tab_drag_destination と tab_drag_edge が決める。

// 押しの覚えの次の値と、送る行き先（帯の位置）。
using TabDragStep = std::pair<TabGrab, std::optional<std::size_t>>;

// 帯のタブの押し（1 回目の押しで、切り替えを送った後）。pressed_id は押す前にその位置に
// いたタブの退避番号、now は切り替えを送った後のアクティブなタブ（番号と帯の位置）。押したタブ
// （番号で比べる）がアクティブになり、タブが 2 本以上あるときだけ覚える（読みを待つタブ・
// 読めずに帯から外れたタブ（右隣が同じ位置に入る）・1 本の帯は掴まない・#2439 のレビュー）。
[[nodiscard]] constexpr std::optional<TabGrab>
tab_grabbed(const core::TitleBarTarget &pressed, std::optional<application::AutosaveId> pressed_id,
            const TabHeld &now, std::int32_t x) noexcept
{
    const bool same =
        pressed_id.has_value() && pressed_id.value() == now.id && pressed.tab == now.at;
    if (pressed.hit != core::TitleBarHit::tab || !same || now.count < 2)
    {
        return std::nullopt;
    }
    return TabGrab{now.id, pressed.tab, pressed.tab, x, x, false};
}

// 動き・タイマー・Esc の前に、掴んだタブ（番号）が今もアクティブかを確かめ、帯の位置を今の値に
// 揃える。違えば値なし（ドラッグの途中に掴んだタブが閉じた・鍵でほかのタブへ移った）で、窓は何も
// 動かさずにドラッグを終える。
[[nodiscard]] constexpr std::optional<TabGrab> tab_grab_still(const TabGrab &held,
                                                              const TabHeld &now) noexcept
{
    if (held.id != now.id)
    {
        return std::nullopt;
    }
    TabGrab grab = held;
    grab.at = now.at;
    return grab;
}

// 押したまま動いた点 x。横の動きがしきい値 threshold（SM_CXDRAG の画素・押した点から片側）を越えた
// ときにドラッグが始まり、始まった後は落ちる位置が今の位置と違うときだけ行き先を返す。
[[nodiscard]] inline TabDragStep tab_drag_followed(const TabGrab &held,
                                                   const core::TitleBarLayout &layout,
                                                   std::int32_t x, std::int32_t threshold) noexcept
{
    TabGrab grab = held;
    grab.x = x;
    const std::int32_t moved = x > grab.press_x ? x - grab.press_x : grab.press_x - x;
    if (!grab.dragging && moved <= threshold)
    {
        return TabDragStep{grab, std::nullopt};
    }
    grab.dragging = true;
    const std::size_t destination = core::tab_drag_destination(layout, grab.at, x);
    if (destination == grab.at)
    {
        return TabDragStep{grab, std::nullopt};
    }
    grab.at = destination;
    return TabDragStep{grab, destination};
}

// 帯の端の外で送り続けるタイマーの 1 回。あふれた帯の端の外に点があれば、掴んだタブをその向きへ
// 1 つ動かす（controller が見える所へ帯を送る）。端の外でない・帯の端まで来た・ドラッグ前なら
// 行き先なし。
[[nodiscard]] inline TabDragStep tab_drag_edge_stepped(const TabGrab &held,
                                                       const core::TitleBarLayout &layout) noexcept
{
    const int edge = held.dragging ? core::tab_drag_edge(layout, held.x) : 0;
    const bool blocked =
        (edge < 0 && held.at == 0) || (edge > 0 && held.at + 1 >= layout.tab_count);
    if (edge == 0 || blocked)
    {
        return TabDragStep{held, std::nullopt};
    }
    TabGrab grab = held;
    grab.at = edge < 0 ? held.at - 1 : held.at + 1;
    return TabDragStep{grab, grab.at};
}

// 帯の端の外で送り続けるタイマーを張っておくか（ドラッグが始まっていて、点があふれた帯の端の外）。
[[nodiscard]] inline bool tab_drag_edge_wanted(const TabGrab &grab,
                                               const core::TitleBarLayout &layout) noexcept
{
    return grab.dragging && core::tab_drag_edge(layout, grab.x) != 0;
}

// 離したときの帯の押しの覚え（決定 9 の left_pressed_）。ドラッグが始まった後の離しは何も押して
// いない扱い（×・「＋」・「∨」・閉じるを動かさない）。始まる前の離しは今の押しの覚えのまま。
[[nodiscard]] constexpr std::optional<core::TitleBarTarget>
band_press_after_tab_drag(const std::optional<TabGrab> &grab,
                          const std::optional<core::TitleBarTarget> &pressed) noexcept
{
    return grab.has_value() && grab.value().dragging ? std::nullopt : pressed;
}

// ドラッグの途中の Esc（幅のドラッグ D78・境界のドラッグ D113 と同じ）。押す前の位置へ戻す行き先。
// 動いていなければ・ドラッグが始まる前なら値なし。
[[nodiscard]] constexpr std::optional<std::size_t> tab_drag_cancelled(const TabGrab &grab) noexcept
{
    if (!grab.dragging || grab.at == grab.origin)
    {
        return std::nullopt;
    }
    return grab.origin;
}
} // namespace nenenib::ui::win32
