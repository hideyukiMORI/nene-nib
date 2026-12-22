// Issue #2437（ADR 0056 の 2026-12-22 の追補）: 帯のタブのドラッグの押し・しきい値・入れ替え・
// 帯の端の送り・Esc・離し。窓は作らず、窓の手続きが押しの覚え tab_grab_ と送る行き先を写す 1 本
// （TabDragPress.hpp）に点の列を流して確かめる。落ちる位置と送る向きは core の
// tab_drag_destination と tab_drag_edge（帯の配置は 96 DPI・幅 1200 の実物）。
#include "AutosaveId.hpp"
#include "TabDragPress.hpp"
#include "TabGrab.hpp"
#include "TabHeld.hpp"
#include "TitleBarHit.hpp"
#include "TitleBarInput.hpp"
#include "TitleBarLayout.hpp"
#include "TitleBarTarget.hpp"
#include "WindowChecks.hpp"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <vector>

namespace nenenib::tests::ui
{
namespace
{
namespace core = nenenib::core;
using core::TitleBarHit;
using core::TitleBarTarget;
using nenenib::application::AutosaveId;
using nenenib::ui::win32::band_press_after_tab_drag;
using nenenib::ui::win32::tab_drag_cancelled;
using nenenib::ui::win32::tab_drag_edge_stepped;
using nenenib::ui::win32::tab_drag_edge_wanted;
using nenenib::ui::win32::tab_drag_followed;
using nenenib::ui::win32::tab_grab_still;
using nenenib::ui::win32::tab_grabbed;
using nenenib::ui::win32::TabGrab;
using nenenib::ui::win32::TabHeld;

// SM_CXDRAG の既定（96 DPI）。
constexpr std::int32_t threshold = 4;

// 帯の位置 at のタブの退避番号（試験では 100 + 位置で振る）。
[[nodiscard]] constexpr AutosaveId id_at(std::size_t at) noexcept
{
    return AutosaveId{100 + at};
}

// 本数 count の帯で位置 at のタブがアクティブ（番号は id_at）。
[[nodiscard]] constexpr TabHeld held_at(std::size_t at, std::size_t count) noexcept
{
    return TabHeld{id_at(at), at, count};
}

// 幅 1200 DIP の帯（96 DPI）。4 本はタブの幅 200・間 2・左端 8（中央は 108 310 512 714）、9 本は
// あふれてタブの幅 120（中央は 68 + 122 × 位置）・領域は [8, 954)。
[[nodiscard]] core::TitleBarLayout band(std::size_t tabs, std::size_t active)
{
    return core::title_bar_layout(core::TitleBarInput{1200, 96, tabs, active, 0, std::nullopt});
}

// 点の列を流して、送った行き先を順に返す（押しの覚えは grab が持ち続ける）。
[[nodiscard]] std::vector<std::size_t> run(TabGrab &grab, const core::TitleBarLayout &layout,
                                           std::initializer_list<std::int32_t> points)
{
    std::vector<std::size_t> sent;
    for (const std::int32_t x : points)
    {
        const auto [next, destination] = tab_drag_followed(grab, layout, x, threshold);
        grab = next;
        if (destination.has_value())
        {
            sent.push_back(destination.value());
        }
    }
    return sent;
}

// 掴めるはずの押し（掴めなければ落ちて、空の覚えで続ける）。
[[nodiscard]] TabGrab grabbed(const TitleBarTarget &pressed, std::size_t active, std::size_t tabs,
                              std::int32_t x)
{
    const auto grab = tab_grabbed(pressed, id_at(pressed.tab), held_at(active, tabs), x);
    expect(grab.has_value(), "the pressed active tab is grabbed");
    return grab.value_or(TabGrab{id_at(0), 0, 0, x, x, false});
}

void verify_grab()
{
    const TitleBarTarget second{TitleBarHit::tab, 1};
    const auto grab = tab_grabbed(second, id_at(1), held_at(1, 4), 300);
    expect(grab.has_value() && grab.value().id == id_at(1) && grab.value().origin == 1 &&
               grab.value().at == 1 && grab.value().press_x == 300 && !grab.value().dragging,
           "pressing the tab that became active grabs it by its id without dragging yet");
    expect(!tab_grabbed(second, id_at(1), held_at(2, 4), 300).has_value(),
           "a tab still being read (not active) is not grabbed");
    // 読めないタブを押すと帯から外れ、右隣（番号 7）が同じ位置 1 に入ってアクティブになる。
    expect(!tab_grabbed(second, id_at(1), TabHeld{AutosaveId{7}, 1, 3}, 300).has_value(),
           "pressing an unreadable tab that left the band does not grab the neighbor in its place");
    expect(!tab_grabbed(second, std::nullopt, held_at(1, 4), 300).has_value(),
           "a press with no tab id is not grabbed");
    expect(
        !tab_grabbed(TitleBarTarget{TitleBarHit::tab, 0}, id_at(0), held_at(0, 1), 50).has_value(),
        "the only tab is not grabbed");
    expect(!tab_grabbed(TitleBarTarget{TitleBarHit::tab_close, 1}, id_at(1), held_at(1, 4), 300)
                   .has_value() &&
               !tab_grabbed(TitleBarTarget{TitleBarHit::add_tab, 0}, id_at(0), held_at(0, 4), 900)
                    .has_value(),
           "the close button and the band buttons are not grabbed");
}

// ドラッグの途中に掴んだタブが閉じた（帯の中ボタン・Ctrl+W）・ほかのタブへ移った。右隣が同じ位置に
// 入っても番号が違うので、覚えは値なしになり窓は何も動かさずに終える（#2439 のレビュー）。
void verify_grab_still()
{
    const auto layout = band(4, 1);
    TabGrab grab = grabbed(TitleBarTarget{TitleBarHit::tab, 1}, 1, 4, 300);
    static_cast<void>(run(grab, layout, {513}));
    expect(grab.at == 2, "the drag moved the grabbed tab to place 2");
    const auto still = tab_grab_still(grab, TabHeld{id_at(1), 2, 4});
    expect(still.has_value() && still.value().at == 2 && still.value().dragging,
           "while the grabbed tab stays active the grab goes on");
    expect(!tab_grab_still(grab, TabHeld{AutosaveId{103}, 2, 4}).has_value(),
           "the grabbed tab closed and the right neighbor took its place: the drag ends");
    expect(!tab_grab_still(grab, TabHeld{AutosaveId{100}, 0, 4}).has_value(),
           "another tab became active: the drag ends");
    const auto moved = tab_grab_still(grab, TabHeld{id_at(1), 1, 4});
    expect(moved.has_value() && moved.value().at == 1,
           "a tab closed on the left: the grab follows the grabbed tab to its new place");
}

void verify_threshold_and_swaps()
{
    const auto layout = band(4, 1);
    TabGrab grab = grabbed(TitleBarTarget{TitleBarHit::tab, 1}, 1, 4, 300);
    expect(run(grab, layout, {302, 304, 296}).empty() && !grab.dragging,
           "moving within SM_CXDRAG of the press does not start a drag");
    expect(run(grab, layout, {305, 400, 511}).empty() && grab.dragging && grab.at == 1,
           "past the threshold the drag starts but nothing moves before the next center");
    expect(run(grab, layout, {513}) == std::vector<std::size_t>{2} && grab.at == 2,
           "crossing the center of the right neighbor swaps one place");
    expect(run(grab, layout, {511, 400, 311}).empty() && grab.at == 2,
           "moving back without crossing the left neighbor's center does not swing back");
    expect(run(grab, layout, {309}) == std::vector<std::size_t>{1} && grab.at == 1,
           "crossing the center of the left neighbor swaps back");
    expect(run(grab, layout, {900}) == std::vector<std::size_t>{3} &&
               run(grab, layout, {-40}) == std::vector<std::size_t>{0},
           "a fast move crosses several centers at once and stops at the ends");
}

void verify_overflowing_band()
{
    const auto layout = band(9, 0);
    expect(layout.overflowing && layout.viewport.left == 8 && layout.viewport.right == 954,
           "nine tabs in 1200 DIP overflow with the tab area [8, 954)");
    TabGrab grab = grabbed(TitleBarTarget{TitleBarHit::tab, 0}, 0, 9, 50);
    expect(run(grab, layout, {2000}) == std::vector<std::size_t>{7},
           "past the right end the pointer counts as the last visible point, not a hidden center");
    expect(tab_drag_edge_wanted(grab, layout), "the edge timer runs while the pointer is outside");
    const auto [stepped, destination] = tab_drag_edge_stepped(grab, layout);
    expect(destination == std::optional<std::size_t>{8} && stepped.at == 8,
           "each edge tick moves the dragged tab one more place toward the hidden end");
    expect(!tab_drag_edge_stepped(stepped, layout).second.has_value(),
           "the edge tick stops at the last place");
    grab.x = 3;
    grab.at = 4;
    const auto left = tab_drag_edge_stepped(grab, layout);
    expect(left.second == std::optional<std::size_t>{3},
           "left of the tab area the tick moves left");
    grab.x = 500;
    expect(!tab_drag_edge_wanted(grab, layout) &&
               !tab_drag_edge_stepped(grab, layout).second.has_value(),
           "inside the tab area there is no edge tick");
    const auto narrow = band(4, 0);
    grab.x = 1100;
    expect(core::tab_drag_edge(narrow, 1100) == 0 && !tab_drag_edge_wanted(grab, narrow),
           "a band that does not overflow never scrolls");
    TabGrab resting = grabbed(TitleBarTarget{TitleBarHit::tab, 0}, 0, 9, 50);
    resting.x = 2000;
    expect(!tab_drag_edge_stepped(resting, layout).second.has_value(),
           "before the drag starts the edge tick does nothing");
}

void verify_cancel_and_release()
{
    const auto layout = band(4, 1);
    TabGrab grab = grabbed(TitleBarTarget{TitleBarHit::tab, 1}, 1, 4, 300);
    expect(!tab_drag_cancelled(grab).has_value(), "Esc before the drag starts moves nothing");
    static_cast<void>(run(grab, layout, {800}));
    expect(grab.at == 3 && tab_drag_cancelled(grab) == std::optional<std::size_t>{1},
           "Esc during the drag sends the tab back to where it was pressed");
    static_cast<void>(run(grab, layout, {300}));
    expect(!tab_drag_cancelled(grab).has_value(),
           "Esc with the tab back at its place moves nothing");
    const std::optional<TitleBarTarget> pressed = TitleBarTarget{TitleBarHit::tab, 1};
    expect(!band_press_after_tab_drag(std::optional{grab}, pressed).has_value(),
           "releasing after a drag leaves no band press, so ×, + and ∨ do nothing");
    TabGrab still = grabbed(TitleBarTarget{TitleBarHit::tab, 1}, 1, 4, 300);
    expect(band_press_after_tab_drag(std::optional{still}, pressed) == pressed &&
               band_press_after_tab_drag(std::nullopt, pressed) == pressed,
           "a press released within the threshold keeps the band press as before");
    for (const TitleBarHit released :
         {TitleBarHit::tab_close, TitleBarHit::add_tab, TitleBarHit::tab_list})
    {
        expect(!core::title_bar_released(band_press_after_tab_drag(std::optional{grab}, pressed),
                                         TitleBarTarget{released, 1})
                    .has_value(),
               "a drag released over ×, + or ∨ does not act on it");
    }
}
} // namespace

void verify_tab_drag_presses()
{
    verify_grab();
    verify_grab_still();
    verify_threshold_and_swaps();
    verify_overflowing_band();
    verify_cancel_and_release();
}
} // namespace nenenib::tests::ui
