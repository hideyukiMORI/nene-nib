#include "EditorWindow.hpp"
#include "EditorWindowDetail.hpp"

#include "AutosaveId.hpp"
#include "DragTab.hpp"
#include "TabDragPress.hpp"
#include "TabGrab.hpp"
#include "TabHeld.hpp"
#include "TitleBarTarget.hpp"
#include "WindowTimer.hpp"

#include <optional>
#include <utility>

namespace nenenib::ui::win32
{
using detail::low_word_of;

// 帯のタブのドラッグ（ADR 0056 の 2026-12-22 の追補・#2437）。押したときの切り替えは今のまま
// （決定 9）で、その後に押したタブがアクティブになっていれば窓が捕まえて覚える。しきい値
// （SM_CXDRAG）を越えて横へ動いたらドラッグが始まり、落ちる位置が変わるたびに DragTab を送る。
// 落ちる位置は core の tab_drag_destination、覚えの次の値は TabDragPress.hpp の 1 本。掴んだタブは
// 帯の位置ではなく退避番号で名指しする（#2439 のレビュー）。

// アクティブなタブの番号と帯の位置（状態の欄を読むだけで frame を作らない）。
TabHeld EditorWindow::held_tab() const
{
    const std::size_t active = controller_.active_tab();
    const auto &ids = controller_.tab_ids();
    return TabHeld{ids.at(active), active, ids.size()};
}

void EditorWindow::grab_tab(const core::TitleBarTarget &target,
                            std::optional<application::AutosaveId> pressed_id, LPARAM data)
{
    const auto grab = tab_grabbed(target, pressed_id, held_tab(), low_word_of(data));
    if (!grab.has_value())
    {
        return;
    }
    SetCapture(window_);
    // 捕まえられなければ覚えない（離しが届かず古い押しが残る・境のドラッグと同じ）。
    tab_grab_ = GetCapture() == window_ ? grab : std::nullopt;
}

// 掴んだタブ（番号）が今もアクティブなら、帯の位置を今の値に揃えた覚え。違えば（ドラッグの途中に
// 閉じた・鍵でほかのタブへ移った）何も動かさずにドラッグを終えて値なし。
std::optional<TabGrab> EditorWindow::current_tab_grab()
{
    const auto still =
        tab_grab_.has_value() ? tab_grab_still(tab_grab_.value(), held_tab()) : std::nullopt;
    if (!still.has_value())
    {
        lose_tab_drag();
    }
    return still;
}

// 押したまま動かした。ドラッグが始まっていれば真（帯の
// hover・境のカーソル・本文の選択へ渡さない）。
bool EditorWindow::drag_tab(LPARAM data)
{
    if (!tab_grab_.has_value())
    {
        return false;
    }
    const auto held = current_tab_grab();
    if (!held.has_value())
    {
        return false;
    }
    const auto layout = title_bar();
    const auto step = tab_drag_followed(held.value(), layout, low_word_of(data),
                                        GetSystemMetricsForDpi(SM_CXDRAG, dpi_));
    move_dragged_tab(step);
    follow_tab_drag_timer(tab_drag_edge_wanted(step.first, layout));
    return step.first.dragging;
}

// 端の送りのタイマーを要るときだけ張り、要らなくなったときだけ外す（張ったかの印で、動くたびに
// KillTimer を呼ばない）。
void EditorWindow::follow_tab_drag_timer(bool wanted)
{
    if (wanted == tab_drag_ticking_)
    {
        return;
    }
    tab_drag_ticking_ = wanted;
    const auto timer = std::to_underlying(WindowTimer::tab_drag);
    if (wanted)
    {
        static_cast<void>(SetTimer(window_, timer, tab_drag_edge_milliseconds, nullptr));
        return;
    }
    static_cast<void>(KillTimer(window_, timer));
}

// 覚えを次の値にし、行き先があれば送る。
void EditorWindow::move_dragged_tab(const TabDragStep &step)
{
    tab_grab_ = step.first;
    if (step.second.has_value())
    {
        send(application::DragTab{step.first.id, step.second.value()});
    }
}

// 帯の端の外で止めている間のタイマー。掴んだタブを 1 つずつ端へ動かす（controller が帯を送る）。
void EditorWindow::step_tab_drag_edge()
{
    const auto held = current_tab_grab();
    if (!held.has_value())
    {
        follow_tab_drag_timer(false);
        return;
    }
    const auto step = tab_drag_edge_stepped(held.value(), title_bar());
    if (!step.second.has_value())
    {
        follow_tab_drag_timer(false);
        return;
    }
    move_dragged_tab(step);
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
    follow_tab_drag_timer(false);
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
    left_pressed_ = band_press_after_tab_drag(grab, left_pressed_);
    return grab.value().dragging;
}

// 離す前に捕まえを失った・窓が焦点を失った（別の窓へ移った・Alt+Tab）・右の押し・掴んだタブが
// 居なくなった。タブはその時点の位置のまま（ブラウザと同じ・境のドラッグと同じ）。印だけ消す。
void EditorWindow::lose_tab_drag()
{
    const auto grab = std::exchange(tab_grab_, std::nullopt);
    if (!grab.has_value())
    {
        return;
    }
    follow_tab_drag_timer(false);
    left_pressed_ = band_press_after_tab_drag(grab, left_pressed_);
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
}

// WM_KEYDOWN の Esc（take_split_escape と同じ形）。ドラッグの途中なら押す前の位置へ戻して終え、その
// Esc を押し続けた繰り返し（bit 30）も離して押し直すまで食べる。ドラッグが始まる前の押しの Esc は
// 食べない（鍵の道へ流れる）。掴んだタブが居なくなっていれば何も動かさずに終える。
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
    const auto held = current_tab_grab();
    lose_tab_drag();
    const auto back = held.has_value() ? tab_drag_cancelled(held.value()) : std::nullopt;
    if (held.has_value() && back.has_value())
    {
        send(application::DragTab{held.value().id, back.value()});
    }
    return true;
}
} // namespace nenenib::ui::win32
