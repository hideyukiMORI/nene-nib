#include "EditorWindow.hpp"

#include "BodyLayout.hpp"
#include "CancelTextDrag.hpp"
#include "Direct2DRenderer.hpp"
#include "DragText.hpp"
#include "DropText.hpp"
#include "EditMode.hpp"
#include "EditorWindowDetail.hpp"
#include "PointPreview.hpp"
#include "PointText.hpp"
#include "PointerClicks.hpp"
#include "PointerReach.hpp"
#include "PointerShape.hpp"
#include "ScrollLines.hpp"
#include "SelectionAnchoring.hpp"
#include "TextDragPhase.hpp"
#include "TextDragPointer.hpp"
#include "TextDropKind.hpp"
#include "TogglePreviewTask.hpp"

#include <algorithm>
#include <bit>
#include <optional>
#include <utility>
#include <windowsx.h>

namespace nenenib::ui::win32
{
void EditorWindow::point_text(POINT point, core::SelectionAnchoring anchoring,
                              application::PointerClicks clicks)
{
    selection_point_ = point;
    send(text_point(point, anchoring, clicks));
}

application::PointText EditorWindow::text_point(POINT point, core::SelectionAnchoring anchoring,
                                                application::PointerClicks clicks) const
{
    const auto body = active_body(controller_.delivery().settings);
    const auto row =
        static_cast<std::int64_t>(std::max(point.y - body.content.top, 0L) / body.line_height);
    return application::PointText{static_cast<float>(point.x - body.content.left), row, anchoring,
                                  clicks};
}

void EditorWindow::extend_text(POINT point)
{
    selection_point_ = point;
    // Vim のモードは押した点から OS のドラッグの距離（選んだ文字の掴みと同じ
    // beyond_drag_distance）を 越えるまで伸ばさない（手ぶれのクリックで VISUAL に入れない・#2188
    // のレビュー 1）。通常モードは 今のまま。
    if (mode_ == core::EditMode::vim && !drag_moved_ &&
        !beyond_drag_distance(drag_press_point_, point,
                              SIZE{GetSystemMetrics(SM_CXDRAG), GetSystemMetrics(SM_CYDRAG)}))
    {
        return;
    }
    drag_moved_ = true;
    auto pointed = text_point(point, core::SelectionAnchoring::extend, drag_clicks_);
    pointed.shape = drag_shape_;
    pointed.reach = application::PointerReach::extends;
    send(pointed);
}

// プレビューの枠は移る先ではないので、押しても本文のキャレットは動かさない（ADR 0155）。押した点の
// 下のチェックボックスだけを覚える（ADR 0155 の追補 24）。
void EditorWindow::press_preview_task(LPARAM data)
{
    preview_task_press_.press(
        renderer_ == nullptr ? std::nullopt
                             : renderer_->preview_task_at(GET_X_LPARAM(data), GET_Y_LPARAM(data)));
}

// プレビューの枠の押し（チェックボックス → リンクの文字・#1869 の段
// L2）。全面ではリンクの文字の上でも 選択を始める。
void EditorWindow::press_side_preview(LPARAM data)
{
    // 広い表の横の送りの棒の上の押しは棒だけ（#1883）。
    if (press_table_bar(data))
    {
        return;
    }
    press_preview_task(data);
    if (!preview_task_press_.pressed())
    {
        press_preview_link(data);
    }
}

void EditorWindow::press_full_preview(LPARAM data)
{
    if (press_table_bar(data))
    {
        return;
    }
    press_preview_task(data);
    if (!preview_task_press_.pressed())
    {
        press_preview_link(data);
        press_preview_text(data);
    }
}

void EditorWindow::release_preview_task(LPARAM data)
{
    if (!preview_task_press_.pressed())
    {
        return;
    }
    // 面（Ctrl+P）が開いている間は帯の離すと同じく送らない。押しは release で必ず消える。
    const bool reachable =
        renderer_ != nullptr && previewing() && !controller_.command_palette_active();
    const auto block = preview_task_press_.release(
        reachable ? renderer_->preview_task_at(GET_X_LPARAM(data), GET_Y_LPARAM(data))
                  : std::nullopt);
    if (block.has_value())
    {
        send(application::TogglePreviewTask{block.value()});
    }
}

void EditorWindow::press_preview_text(LPARAM data)
{
    const auto point = renderer_ == nullptr
                           ? std::nullopt
                           : renderer_->preview_point_at(GET_X_LPARAM(data), GET_Y_LPARAM(data));
    if (!point.has_value() || window_ == nullptr)
    {
        return;
    }
    send(application::PointPreview{point.value(), detail::held(VK_SHIFT)
                                                      ? core::SelectionAnchoring::extend
                                                      : core::SelectionAnchoring::collapse});
    SetCapture(window_);
    preview_dragging_ = GetCapture() == window_;
}

void EditorWindow::end_preview_drag()
{
    if (!preview_dragging_)
    {
        return;
    }
    // 捕まえを放すと WM_CAPTURECHANGED がここへ戻るので、先に印を消す。
    preview_dragging_ = false;
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
}

void EditorWindow::begin_selection_drag()
{
    if (controller_.is_composing() || window_ == nullptr)
    {
        return;
    }
    SetCapture(window_);
    selecting_ = GetCapture() == window_;
    if (selecting_)
    {
        // ポインタが止まっていても画面外への選択を継続する。本文の編集は行わない。
        constexpr UINT interval_milliseconds = 50;
        static_cast<void>(SetTimer(window_, selection_timer, interval_milliseconds, nullptr));
    }
}

void EditorWindow::end_selection_drag()
{
    end_preview_drag();
    if (!selecting_)
    {
        return;
    }
    // 掴んだ文字を落とさずに終える（捕まえを失った・鍵・焦点を失った・#2186 の段 1）。離しの道は
    // 先に DropText を送るので、ここへ来るときには掴みが無い。
    if (controller_.text_drag_phase().has_value())
    {
        send(application::CancelTextDrag{});
    }
    selecting_ = false;
    KillTimer(window_, selection_timer);
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
}

void EditorWindow::drag_selection(LPARAM data)
{
    // 全面プレビューの選択は描いた layout の文字で伸ばす（改訂 18・面が閉じていれば止める）。
    if (preview_dragging_)
    {
        const auto point = renderer_ != nullptr && full_previewing()
                               ? renderer_->preview_point_at(GET_X_LPARAM(data), GET_Y_LPARAM(data))
                               : std::nullopt;
        if (point.has_value())
        {
            send(application::PointPreview{point.value(), core::SelectionAnchoring::extend});
        }
        return;
    }
    if (!selecting_)
    {
        return;
    }
    const POINT point{GET_X_LPARAM(data), GET_Y_LPARAM(data)};
    if (controller_.text_drag_phase().has_value())
    {
        drag_text(point);
        return;
    }
    extend_text(point);
}

// 文字を掴んでいて自動の送りを止める所か。掴みかけの間と、落とせない帯（タブの帯・ステータスバー）の
// 上（#2259）。掴んでいない選択のドラッグは偽。
bool EditorWindow::rests_text_drag() const
{
    const auto grabbing = controller_.text_drag_phase();
    return grabbing.has_value() && (grabbing == application::TextDragPhase::held ||
                                    over_window_bars(window_bars(), selection_point_));
}

void EditorWindow::scroll_selection()
{
    // 掴んだ後は選択と同じ送りの 1 本（#1903・#2186 の段 1）。
    if (!selecting_ || rests_text_drag())
    {
        return;
    }
    const auto grabbing = controller_.text_drag_phase();
    const auto point = selection_point_;
    // ドラッグの選択は操作中の枠だけ（ADR 0148 の決定 11）。
    const auto body = active_body(controller_.delivery().settings);
    const auto bottom =
        body.content.top + static_cast<std::int32_t>(body.visible_lines) * body.line_height;
    const std::int32_t direction = point.y < body.content.top ? -1 : (point.y >= bottom ? 1 : 0);
    if (direction != 0)
    {
        send(application::ScrollLines{direction});
    }
    if (direction == 0 && point.x >= body.content.left && point.x < body.content.right)
    {
        return;
    }
    if (grabbing.has_value())
    {
        drag_text(point);
        return;
    }
    extend_text(point);
}

// 掴んだ文字を落とせない帯（#2259）。描画と当たりが読む配置（Zen を含む）と同じ 1 本から引く。
WindowBars EditorWindow::window_bars() const
{
    return {title_bar().band, status_bar().band};
}

// 落とす点（#2186 の段 1）。どこへ落とせるかは text_drop_inside の 1 本。
std::optional<application::PointText> EditorWindow::drop_point(POINT point) const
{
    const auto inside = text_drop_inside(body_panes(controller_.delivery().settings.font_size),
                                         controller_.split().active_side, window_bars(), point);
    if (!inside.has_value())
    {
        return std::nullopt;
    }
    return text_point(inside.value(), core::SelectionAnchoring::extend,
                      application::PointerClicks::single);
}

// 掴みかけ・掴んだ押しの動き（#2186 の段 1）。掴みかけは OS のドラッグの距離（SM_CXDRAG /
// SM_CYDRAG）を越えるまで何も送らない。controller が掴みを捨てたら（本文や選択が変わった）
// 捕まえを放し、残りの動きで選択を伸ばさない。
void EditorWindow::drag_text(POINT point)
{
    selection_point_ = point;
    if (controller_.text_drag_phase() == application::TextDragPhase::held &&
        !beyond_drag_distance(text_press_point_, point,
                              SIZE{GetSystemMetrics(SM_CXDRAG), GetSystemMetrics(SM_CYDRAG)}))
    {
        return;
    }
    const auto kind =
        detail::held(VK_CONTROL) ? core::TextDropKind::copy : core::TextDropKind::move;
    const auto dropped = drop_point(point);
    send(application::DragText{dropped, kind});
    if (!controller_.text_drag_phase().has_value())
    {
        end_selection_drag();
        return;
    }
    show_drag_cursor(kind, dropped.has_value());
}

// 掴みかけ・掴んだ押しの離し（掴んでいなければ偽・#2186 の段 1）。種類は離した瞬間の Ctrl。
bool EditorWindow::drop_text(LPARAM data)
{
    if (!controller_.text_drag_phase().has_value())
    {
        return false;
    }
    const auto kind =
        detail::held(VK_CONTROL) ? core::TextDropKind::copy : core::TextDropKind::move;
    send(application::DropText{drop_point(POINT{GET_X_LPARAM(data), GET_Y_LPARAM(data)}), kind});
    return true;
}

// 掴んでいる間の Ctrl と Shift の押しと離し（#2186 の段 1）。捕まえを終えず、掴んだ後なら印の
// 種類とマウスの形を今の Ctrl に合わせる。掴んでいなければ偽（今の鍵の道）。押し続けた繰り返しは
// 食べるだけで描き直さない（レビュー n6）。
bool EditorWindow::keeps_text_drag(WPARAM word, LPARAM data)
{
    if ((word != VK_CONTROL && word != VK_SHIFT) || !controller_.text_drag_phase().has_value())
    {
        return false;
    }
    if (!repeated_key(data) &&
        controller_.text_drag_phase() == application::TextDragPhase::dragging)
    {
        drag_text(selection_point_);
    }
    return true;
}

// WM_KEYDOWN の Esc（take_minimap_escape と同じ形）。掴みをやめ、本文も選択も変えない（#2186 の
// 段 1）。その Esc を押し続けた繰り返しも離して押し直すまで食べる（選択を外さない）。
bool EditorWindow::take_text_drag_escape(LPARAM data)
{
    if (repeated_key(data) && text_escape_held_)
    {
        return true;
    }
    text_escape_held_ = controller_.text_drag_phase().has_value();
    if (text_escape_held_)
    {
        send(application::CancelTextDrag{});
        end_selection_drag();
    }
    return text_escape_held_;
}

// 掴んだ後のマウスの形（移動 / 複写）。OLE のドラッグと同じ ole32 の形（番号 2 が移動・3
// が複写・文書に無い番号で、版で変わる保証は無い・レビュー n5）で、引けなければ矢印。落とせない
// 所（枠の外）は標準の禁止の形。捕まえている間は WM_SETCURSOR が来ないので、動きと Ctrl のたびに
// 置く。
void EditorWindow::show_drag_cursor(core::TextDropKind kind, bool droppable)
{
    if (!droppable)
    {
        SetCursor(LoadCursorW(nullptr, IDC_NO));
        return;
    }
    constexpr ULONG_PTR move_cursor = 2;
    constexpr ULONG_PTR copy_cursor = 3;
    const HMODULE ole = GetModuleHandleW(L"ole32.dll");
    const ULONG_PTR shape = kind == core::TextDropKind::copy ? copy_cursor : move_cursor;
    const HCURSOR cursor =
        ole == nullptr ? nullptr : LoadCursorW(ole, std::bit_cast<LPCWSTR>(shape));
    SetCursor(cursor != nullptr ? cursor : LoadCursorW(nullptr, IDC_ARROW));
}
} // namespace nenenib::ui::win32
