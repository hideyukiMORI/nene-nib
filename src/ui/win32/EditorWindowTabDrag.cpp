#include "EditorWindow.hpp"
#include "EditorWindowDetail.hpp"

#include "DragTab.hpp"
#include "TabDragPress.hpp"
#include "TabGrab.hpp"
#include "TitleBarTarget.hpp"
#include "WindowTimer.hpp"

#include <utility>

namespace nenenib::ui::win32
{
using detail::low_word_of;

// 帯のタブのドラッグ（ADR 0056 の 2026-12-22 の追補・#2437）。押したときの切り替えは今のまま
// （決定 9）で、その後に押したタブがアクティブになっていれば窓が捕まえて覚える。しきい値
// （SM_CXDRAG）を越えて横へ動いたらドラッグが始まり、落ちる位置が変わるたびに DragTab を送る。
// 落ちる位置は core の tab_drag_destination、覚えの次の値は TabDragPress.hpp の 1 本。

void EditorWindow::grab_tab(const core::TitleBarTarget &target, LPARAM data)
{
    RECT client{};
    GetClientRect(window_, &client);
    const auto input = controller_.title_bar_input(client.right, dpi_);
    const auto grab = tab_grabbed(target, input.active, input.tab_count, low_word_of(data));
    if (!grab.has_value())
    {
        return;
    }
    SetCapture(window_);
    // 捕まえられなければ覚えない（離しが届かず古い押しが残る・境のドラッグと同じ）。
    tab_grab_ = GetCapture() == window_ ? grab : std::nullopt;
}

// 押したまま動かした。ドラッグが始まっていれば真（帯の
// hover・境のカーソル・本文の選択へ渡さない）。
// 掴んだタブがアクティブでなくなった（鍵でほかのタブへ移った・閉じた）らその場で終える。
bool EditorWindow::drag_tab(LPARAM data)
{
    if (!tab_grab_.has_value())
    {
        return false;
    }
    RECT client{};
    GetClientRect(window_, &client);
    if (controller_.title_bar_input(client.right, dpi_).active != tab_grab_.value().at)
    {
        lose_tab_drag();
        return false;
    }
    const auto layout = title_bar();
    const auto held = tab_grab_.value();
    move_dragged_tab(
        held.at, tab_drag_followed(held, layout, low_word_of(data), GetSystemMetrics(SM_CXDRAG)));
    const auto timer = std::to_underlying(WindowTimer::tab_drag);
    if (tab_grab_.has_value() && tab_drag_edge_wanted(tab_grab_.value(), layout))
    {
        static_cast<void>(SetTimer(window_, timer, tab_drag_edge_milliseconds, nullptr));
    }
    else
    {
        static_cast<void>(KillTimer(window_, timer));
    }
    return tab_grab_.has_value() && tab_grab_.value().dragging;
}

// 覚えを次の値にし、行き先があれば送る（送る前の位置のタブを動かす）。
void EditorWindow::move_dragged_tab(std::size_t from, const TabDragStep &step)
{
    tab_grab_ = step.first;
    if (step.second.has_value())
    {
        send(application::DragTab{from, step.second.value()});
    }
}

// 帯の端の外で止めている間のタイマー。掴んだタブを 1 つずつ端へ動かす（controller が帯を送る）。
void EditorWindow::step_tab_drag_edge()
{
    const auto timer = std::to_underlying(WindowTimer::tab_drag);
    RECT client{};
    GetClientRect(window_, &client);
    if (!tab_grab_.has_value() ||
        controller_.title_bar_input(client.right, dpi_).active != tab_grab_.value().at)
    {
        static_cast<void>(KillTimer(window_, timer));
        return;
    }
    const auto held = tab_grab_.value();
    const auto step = tab_drag_edge_stepped(held, title_bar());
    if (!step.second.has_value())
    {
        static_cast<void>(KillTimer(window_, timer));
        return;
    }
    move_dragged_tab(held.at, step);
}

// 離した。ドラッグが始まっていれば真で、離しはドラッグの終わりだけ（×・「＋」・「∨」・窓の操作を
// 動かさない）。始まる前の離しは偽で、今までの帯の離し（release_title_bar）へ流す。捕まえを放すと
// WM_CAPTURECHANGED が lose_tab_drag へ戻るので、先に覚えを消す。
bool EditorWindow::release_tab_drag()
{
    const auto grab = std::exchange(tab_grab_, std::nullopt);
    if (!grab.has_value())
    {
        return false;
    }
    static_cast<void>(KillTimer(window_, std::to_underlying(WindowTimer::tab_drag)));
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
    left_pressed_ = band_press_after_tab_drag(grab, left_pressed_);
    return grab.value().dragging;
}

// 離す前に捕まえを失った・窓が焦点を失った（別の窓へ移った・Alt+Tab）。タブはその時点の位置のまま
// （ブラウザと同じ・境のドラッグと同じ）。印だけ消す。
void EditorWindow::lose_tab_drag()
{
    const auto grab = std::exchange(tab_grab_, std::nullopt);
    if (!grab.has_value())
    {
        return;
    }
    static_cast<void>(KillTimer(window_, std::to_underlying(WindowTimer::tab_drag)));
    left_pressed_ = band_press_after_tab_drag(grab, left_pressed_);
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
}

// WM_KEYDOWN の Esc（take_split_escape と同じ形）。ドラッグの途中なら押す前の位置へ戻して終え、その
// Esc を押し続けた繰り返し（bit 30）も離して押し直すまで食べる。ドラッグが始まる前の押しの Esc は
// 食べない（鍵の道へ流れる）。
bool EditorWindow::take_tab_drag_escape(LPARAM data)
{
    constexpr LPARAM repeated_key_bit = LPARAM{1} << 30;
    if ((data & repeated_key_bit) != 0 && tab_drag_escape_held_)
    {
        return true;
    }
    tab_drag_escape_held_ = tab_grab_.has_value() && tab_grab_.value().dragging;
    if (!tab_drag_escape_held_)
    {
        return false;
    }
    const auto grab = tab_grab_.value();
    lose_tab_drag();
    const auto back = tab_drag_cancelled(grab);
    if (back.has_value())
    {
        send(application::DragTab{grab.at, back.value()});
    }
    return true;
}
} // namespace nenenib::ui::win32
