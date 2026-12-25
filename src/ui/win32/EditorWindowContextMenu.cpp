// 右クリックのメニューの窓の側（ADR 0078 の追補 #1051・D71・FR-031・タブのメニューは #1790・D98）。
// 本文は右クリック・Shift+F10・メニューキーで、タブは帯のタブの上の右クリックだけで開き、開いて
// いる間の鍵とマウスはメニューへ送る。何を出すか・何で閉じるか・選んだ行で何をするかは controller
// が決め、窓は意図を送るだけ（ARC-011）。当たりは renderer が
// 最後に描いた配置（core::context_menu_layout の 1 本）を引く。
#include "EditorWindow.hpp"
#include "EditorWindowDetail.hpp"

#include "ChooseContextMenu.hpp"
#include "CloseContextMenu.hpp"
#include "ContextMenuKey.hpp"
#include "ExplorerLayout.hpp"
#include "LayoutRect.hpp"
#include "OpenContextMenu.hpp"
#include "OpenExplorerMenu.hpp"
#include "OpenTabMenu.hpp"
#include "PaneLayouts.hpp"
#include "PointContextMenu.hpp"
#include "PointerClicks.hpp"
#include "SelectionAnchoring.hpp"
#include "SettingsKeys.hpp"
#include "StepContextMenu.hpp"
#include "SwitchPane.hpp"
#include "TabRightPress.hpp"
#include "TitleBarHit.hpp"
#include "TitleBarLayout.hpp"
#include "TitleBarTarget.hpp"

#include <windows.h>

#include <cstddef>
#include <optional>
#include <utility>

namespace nenenib::ui::win32
{
using detail::held;
using detail::high_word_of;
using detail::low_word_of;

namespace
{
[[nodiscard]] POINT point_of(LPARAM data) noexcept
{
    return POINT{low_word_of(data), high_word_of(data)};
}
} // namespace

// 操作中の枠の本文の中か。面・入力行・エクスプローラーの焦点の間は本文の右クリックにしない。
bool EditorWindow::in_text_body(POINT point) const
{
    if (controller_.command_palette_active() || controller_.command_line_active() ||
        controller_.explorer_focused())
    {
        return false;
    }
    const auto body = active_body(controller_.delivery().settings);
    return core::contains(body.content, point.x, point.y);
}

bool EditorWindow::in_other_text_body(POINT point) const
{
    if (controller_.command_palette_active() || controller_.command_line_active() ||
        controller_.explorer_focused() || previewing())
    {
        return false;
    }
    const auto other = core::other_pane_layout(body_panes(controller_.font_size()),
                                               controller_.split().active_side);
    return other.has_value() && core::contains(other.value().content, point.x, point.y);
}

// 右の押し。設定の面の間（外なら面を閉じるだけ・#1836）・補完の面の上（面を閉じるだけ・#1844 の
// L3b）・開いているメニューの上の押しは、本文のメニューもタブのメニューも開かない。面とメニューが
// 取った押しでは本文とタブの両方の覚えを消す（窓の外で離した古いタブの押しを残さない・#1790 の
// レビューの推奨 1）。
void EditorWindow::press_right(LPARAM data)
{
    // タブを掴んだままの右の押しは、タブのドラッグをその時点の位置で終える（メニューの間に端の送りが
    // 続かない・#2439 のレビュー）。
    lose_tab_drag();
    // 鍵の問いの面が開いている間の右の押しは何もしない（ADR 0210）。
    if (controller_.vim_keys_question_open())
    {
        right_pressed_ = std::nullopt;
        tab_right_pressed_ = std::nullopt;
        explorer_right_pressed_ = std::nullopt;
        return;
    }
    // 起動画面の遊びの演出の最中の本文の帯の右の押しは止めるだけ（離してもメニューを開かない・ADR
    // 0203 の決定 5）。本文とタブの両方の覚えを消す（古いタブの押しで離しがメニューを開かない）。
    if (swallow_idle_press(WM_RBUTTONDOWN, data))
    {
        right_pressed_ = std::nullopt;
        tab_right_pressed_ = std::nullopt;
        explorer_right_pressed_ = std::nullopt;
        return;
    }
    const auto point = point_of(data);
    const bool taken =
        press_settings_right(data) || close_completion_under(data) || press_right_on_menu(point);
    right_pressed_ = !taken && (in_text_body(point) || in_other_text_body(point))
                         ? std::optional{point}
                         : std::nullopt;
    tab_right_pressed_ = tab_right_press_kept(taken, taken ? std::nullopt : tab_under(data));
    // 木の行の上の押し（#1014）。Ctrl+P の面の間は開かない。
    explorer_right_pressed_ =
        taken || controller_.command_palette_active() ? std::nullopt : explorer_row_at(data);
}

// 開いているメニューの上の右の押しは取る（何もしない）。外の押しはメニューを閉じてから、新しい点の
// 押しとして続ける。
bool EditorWindow::press_right_on_menu(POINT point)
{
    if (!controller_.context_menu_active())
    {
        return false;
    }
    if (renderer_ != nullptr && renderer_->context_menu_covers(point.x, point.y))
    {
        return true;
    }
    send(application::CloseContextMenu{});
    return false;
}

std::optional<core::TitleBarTarget> EditorWindow::tab_under(LPARAM data) const
{
    if (controller_.command_palette_active())
    {
        return std::nullopt;
    }
    const auto target = title_bar_target_at(data);
    if (target.hit != core::TitleBarHit::tab && target.hit != core::TitleBarHit::tab_close)
    {
        return std::nullopt;
    }
    return core::TitleBarTarget{core::TitleBarHit::tab, target.tab};
}

// 押したタブと離したタブが同じときだけ開く（ADR 0056 の決定 9・押して帯が送られ、同じ点に来た別の
// タブでは開かない）。置き場は離した点の横位置と帯のすぐ下で、窓の右端と下端に収まらなければ
// core::context_menu_layout が寄せる。
bool EditorWindow::release_right_on_tab(LPARAM data)
{
    const auto pressed = std::exchange(tab_right_pressed_, std::nullopt);
    if (!pressed.has_value())
    {
        return false;
    }
    const auto released = tab_under(data);
    const auto target =
        released.has_value() ? core::title_bar_released(pressed, released.value()) : std::nullopt;
    if (!target.has_value())
    {
        return false;
    }
    send(application::OpenTabMenu{low_word_of(data), title_bar().band.bottom, target.value().tab});
    return true;
}

// 押した木の行と離した木の行が同じときだけ開く（タブと同じ考え・ADR 0056 の決定 9）。行の外
// （行の無い所）の押しと離しも開き、作る場所はルートになる（#1014）。
bool EditorWindow::release_right_on_explorer(LPARAM data)
{
    const auto pressed = std::exchange(explorer_right_pressed_, std::nullopt);
    const auto released = explorer_row_at(data);
    if (!pressed.has_value() || released != pressed)
    {
        return false;
    }
    send(application::OpenExplorerMenu{low_word_of(data), high_word_of(data), released});
    return true;
}

void EditorWindow::release_right(LPARAM data)
{
    const auto pressed = std::exchange(right_pressed_, std::nullopt);
    if (release_right_on_tab(data) || release_right_on_explorer(data))
    {
        return;
    }
    const auto point = point_of(data);
    if (!pressed.has_value())
    {
        return;
    }
    // 押した枠と離した枠が同じときだけ開く（ADR 0056 の決定 9 と同じ考え・V-1791b の K4）。
    const bool other = in_other_text_body(point);
    if (other != in_other_text_body(pressed.value()) || (!other && !in_text_body(pressed.value())))
    {
        return;
    }
    // もう 1 つの枠の上なら、左クリックと同じくその枠へ移ってから開く（ADR 0148 の決定 11）。
    if (other)
    {
        send(application::SwitchPane{});
    }
    if (!in_text_body(point))
    {
        return;
    }
    send(application::OpenContextMenu{
        point.x, point.y,
        text_point(point, core::SelectionAnchoring::collapse, application::PointerClicks::single)});
}

// lParam が -1 は鍵から（Shift+F10・メニューキー・DefWindowProc が送る）。開いたときだけ真。本文の
// 右クリックは窓が右の離しを受けて DefWindowProc に渡さないので WM_CONTEXTMENU は来ず、2 回開かない
// （来ても lParam が -1 でないので開かず、既定の処理へ渡る）。
bool EditorWindow::open_context_menu_from_keys(LPARAM data)
{
    if (!opened_from_keys(data) || controller_.command_palette_active() ||
        controller_.command_line_active() || controller_.vim_keys_question_open())
    {
        return false;
    }
    if (controller_.explorer_focused())
    {
        return open_explorer_menu_from_keys();
    }
    const auto body = active_body(controller_.delivery().settings);
    POINT at{body.content.left, body.content.top};
    if (renderer_ != nullptr)
    {
        const RECT caret = renderer_->caret_rectangle();
        at = POINT{caret.left, caret.bottom};
    }
    send(application::OpenContextMenu{at.x, at.y, std::nullopt});
    return true;
}

// 木に焦点があるときのメニューキーと Shift+F10（#1014）。選んだ行が見えていればその行の左下、
// 見えていなければ面の左上に開く。選びはそのまま。
bool EditorWindow::open_explorer_menu_from_keys()
{
    const auto frame = explorer_frame();
    const auto view = controller_.explorer_view();
    if (!frame.panel.has_value() || !view.has_value())
    {
        return false;
    }
    const auto &panel = frame.panel.value();
    POINT at{panel.left, panel.top};
    const auto selected = view.value().selected;
    const auto first = view.value().first_visible;
    if (selected.has_value() && selected.value() >= first &&
        selected.value() - first < view.value().rows.size())
    {
        const auto line = core::explorer_line(frame, selected.value() - first + 1U);
        at = POINT{line.left, line.bottom};
    }
    send(application::OpenExplorerMenu{at.x, at.y, std::nullopt});
    return true;
}

// メニューの上の左の押しは覚えるだけ（離したときに行を実行する）。外の押しは閉じるだけで、本文へ
// 渡さない（Windows のメニューと同じ）。
bool EditorWindow::press_context_menu(LPARAM data)
{
    if (!controller_.context_menu_active())
    {
        return false;
    }
    const auto point = point_of(data);
    context_menu_pressed_ =
        renderer_ != nullptr && renderer_->context_menu_covers(point.x, point.y);
    if (!context_menu_pressed_)
    {
        send(application::CloseContextMenu{});
    }
    return true;
}

bool EditorWindow::release_context_menu(LPARAM data)
{
    if (!std::exchange(context_menu_pressed_, false) || !controller_.context_menu_active())
    {
        return false;
    }
    const auto point = point_of(data);
    const auto row =
        renderer_ == nullptr ? std::nullopt : renderer_->context_menu_row_at(point.x, point.y);
    if (row.has_value())
    {
        send(application::ChooseContextMenu{row});
    }
    return true;
}

// 載せた行が変わったときだけ送る（同じ行の上の動きで描き直さない・frame を作らない）。
bool EditorWindow::point_context_menu(LPARAM data)
{
    if (!controller_.context_menu_active())
    {
        return false;
    }
    const auto point = point_of(data);
    const auto row =
        renderer_ == nullptr ? std::nullopt : renderer_->context_menu_row_at(point.x, point.y);
    const auto shown = controller_.context_menu_highlighted();
    if (row != shown && (row.has_value() || shown.has_value()))
    {
        send(application::PointContextMenu{row});
    }
    return true;
}

// 開かなかった WM_CONTEXTMENU（帯の空きの右クリックの窓のメニュー・面や入力行の間の Shift+F10）は
// 既定の処理へ渡す。
LRESULT EditorWindow::context_menu_message(UINT message, WPARAM word, LPARAM data)
{
    switch (message)
    {
    case WM_RBUTTONDOWN:
        press_right(data);
        return 0;
    case WM_RBUTTONUP:
        release_right(data);
        return 0;
    // 帯の空き（クライアントの外）の右の押しでも閉じてから、既定の処理（窓のメニュー）へ。
    case WM_NCRBUTTONDOWN:
        close_context_menu_outside();
        return DefWindowProcW(window_, message, word, data);
    // 鍵 1 つの離し（Alt 単独・F10・Shift+F10）の SC_KEYMENU
    // を捨てる（ContextMenuKey.hpp・#2227）。 設定の一覧の Alt+↓ / Alt+↑ の後の SC_KEYMENU は先に
    // take_settings_key_menu が受けて覚えを 下ろす（SettingsKeys.hpp・#1926 のレビュー R3）。ほかの
    // WM_SYSCOMMAND は既定へ。全画面の間の移動・大きさの変更・最大化・元に戻すは
    // fullscreen_ が受ける（ADR 0199 の 2026-12-10 の追補の決定 5）。
    case WM_SYSCOMMAND:
        return take_settings_key_menu(word, data) ||
                       swallows_key_menu(word, data, controller_.context_menu_active()) ||
                       fullscreen_.take_command(window_, word)
                   ? 0
                   : DefWindowProcW(window_, message, word, data);
    default:
        return open_context_menu_from_keys(data) ? 0 : DefWindowProcW(window_, message, word, data);
    }
}

void EditorWindow::close_context_menu_outside()
{
    if (controller_.context_menu_active())
    {
        send(application::CloseContextMenu{});
    }
}

bool EditorWindow::take_context_menu_key(UINT message, WPARAM word)
{
    if (!controller_.context_menu_active())
    {
        return false;
    }
    switch (message)
    {
    case WM_KEYDOWN:
        press_context_menu_key(word);
        return true;
    case WM_CHAR:
        return true;
    case WM_KILLFOCUS:
        send(application::CloseContextMenu{});
        return false;
    default:
        return false;
    }
}

// 開いている間の鍵は上下・Enter・Esc だけで、ほかは捨てる（文字も本文へ入れない）。OS の仮想キーは
// 開いた集合（CPP-017）。
void EditorWindow::press_context_menu_key(WPARAM word)
{
    switch (word)
    {
    case VK_UP:
        send(application::StepContextMenu{false});
        return;
    case VK_DOWN:
        send(application::StepContextMenu{true});
        return;
    case VK_RETURN:
        send(application::ChooseContextMenu{std::nullopt});
        return;
    case VK_ESCAPE:
        send(application::CloseContextMenu{});
        return;
    default:
        return;
    }
}
} // namespace nenenib::ui::win32
