#include "EditorWindow.hpp"
#include "EditorWindowDetail.hpp"

#include "CompletionPointer.hpp"

#include "BodyLayout.hpp"
#include "CancelTextDrag.hpp"
#include "CaptionPress.hpp"
#include "ChooseStartEntry.hpp"
#include "DevicePixels.hpp"
#include "DocumentFormatKind.hpp"
#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "ExplorerKey.hpp"
#include "ExplorerKeyKind.hpp"
#include "HoldText.hpp"
#include "LayoutRect.hpp"
#include "MinimapLayout.hpp"
#include "MinimapPress.hpp"
#include "NewTab.hpp"
#include "OpenDocumentFormatList.hpp"
#include "PaletteLayout.hpp"
#include "PaneLayouts.hpp"
#include "PinTab.hpp"
#include "PointTitleBar.hpp"
#include "PointerPress.hpp"
#include "PointerShape.hpp"
#include "ScrollPaletteList.hpp"
#include "ScrollPane.hpp"
#include "ScrollTabs.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "StartPress.hpp"
#include "StartScreenLayout.hpp"
#include "StartScreenView.hpp"
#include "StatusBarLayout.hpp"
#include "SwitchPane.hpp"
#include "SwitchTab.hpp"
#include "TabTip.hpp"
#include "TextDragPhase.hpp"
#include "TitleBarHit.hpp"
#include "TitleBarLayout.hpp"
#include "TitleBarTarget.hpp"
#include "WindowHit.hpp"
#include "ZenLayout.hpp"
#include "ZenMode.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <utility>

namespace nenenib::ui::win32
{
using detail::held;
using detail::high_word_of;
using detail::low_word_of;

namespace
{
constexpr std::int32_t resize_border_dips = 8;

// 窓が載っているモニターの物理の端（rcMonitor・作業領域ではない）。取れなければ nullopt（縁は
// どの辺も接していない扱い・#1498）。確保しない。
[[nodiscard]] std::optional<RECT> monitor_edges(HWND window) noexcept
{
    MONITORINFO monitor{};
    monitor.cbSize = static_cast<DWORD>(sizeof(monitor));
    if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor) == 0)
    {
        return std::nullopt;
    }
    return monitor.rcMonitor;
}
} // namespace

LRESULT EditorWindow::pointer_message(UINT message, WPARAM word, LPARAM data)
{
    // マウスの 7 通とカーソル。帯の上の要素は同じ 1 本の title_bar_target で引く（ADR 0056 の
    // 決定 9）。面と本文の境（ADR 0162 の追補 D78）は面の行より先に引く。
    switch (message)
    {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        press_left_button(message, data);
        return 0;
    case WM_LBUTTONUP:
        release_left(data);
        return 0;
    case WM_MBUTTONDOWN:
        press_middle(data);
        return 0;
    case WM_MBUTTONUP:
        middle_click(data);
        return 0;
    case WM_MOUSEMOVE:
        move_pointer(data);
        return 0;
    case WM_MOUSELEAVE:
        // 窓の外で離した押しは残さない（捕まえを取らないので離しが届かない・追補 24）。
        start_pressed_ = std::nullopt;
        preview_link_pressed_.reset();
        link_card_pressed_.reset();
        lose_completion_press(message);
        forget_divider_hover();
        hover_explorer_line(std::nullopt);
        hover_table_bar_of(std::nullopt);
        hover(std::nullopt);
        return 0;
    case WM_MOUSEWHEEL:
        turn_wheel(word, data);
        return 0;
    // 横のホイール（傾けるホイール・タッチパッド）はプレビューの広い表の上だけ（#1883）。右が正。
    case WM_MOUSEHWHEEL:
        if (wheel_table(static_cast<std::int16_t>(HIWORD(word)), data))
        {
            return 0;
        }
        break;
    case WM_CAPTURECHANGED:
        left_pressed_ =
            caption_step(message, core::TitleBarTarget{core::TitleBarHit::none, 0}, left_pressed_)
                .first;
        start_pressed_ = std::nullopt;
        lose_tab_drag();
        lose_completion_press(message);
        end_minimap_drag(message);
        static_cast<void>(release_table_bar());
        lose_dividers();
        end_selection_drag();
        return 0;
    case WM_SETCURSOR:
        return divider_cursor(data) ? TRUE : DefWindowProcW(window_, message, word, data);
    default:
        break;
    }
    return DefWindowProcW(window_, message, word, data);
}

// 左の押し（1 回目と、OS が数えた 2 回目）。
void EditorWindow::press_left_button(UINT message, LPARAM data)
{
    // 鍵の問いの面が開いている間の押しは、2 回目の押しも含めて面だけ（外の幕の上は何もしない・ADR
    // 0210）。
    if (press_vim_keys(data))
    {
        return;
    }
    // 起動画面の遊びの演出の最中の本文の帯の押しは止めるだけで、押した所の行を実行しない（ADR 0203
    // の決定 5）。
    if (swallow_idle_press(message, data))
    {
        return;
    }
    // 設定の面の外を押して閉じた直後の 2 回目の押しは 1 回目の押し（閉じるだけだった押しを
    // ダブルクリックに数えない＝本文の語を選ばない・面の行を開かない・#1836 の差し戻し）。
    const bool dismissed = take_settings_dismissal();
    if (message == WM_LBUTTONDOWN || dismissed)
    {
        press_left(data, counted_clicks(application::PointerClicks::single, data));
        return;
    }
    // 境の上は既定の幅へ戻す（D78）。面の上は面のダブルクリック（ADR 0162）。ほかは 2
    // 回目の押しで、本文なら語を選ぶ（#1250）。
    // 設定の面が開いている間は面の押しの道だけ（全幅の面の下のエクスプローラーへ渡さない）。
    if (!controller_.settings_open() && (reset_explorer_width(data) || reset_split_share(data) ||
                                         point_explorer(WM_LBUTTONDBLCLK, data)))
    {
        last_clicks_ = application::PointerClicks::single;
        return;
    }
    press_left(data, counted_clicks(application::PointerClicks::double_, data));
}

void EditorWindow::move_pointer(LPARAM data)
{
    if (controller_.vim_keys_question_open())
    {
        return;
    }
    // 右クリックのメニューが開いている間の動きは、載せた行だけ（#1051）。
    if (point_context_menu(data))
    {
        return;
    }
    // 設定の面の上の動きは面の下の本文・エクスプローラー・境へ渡さない（#1836）。選ぶ欄の一覧の上は
    // 載せた行を選ぼうとしている行にする（#1926）。
    if (point_settings_choice(data) || over_settings(data))
    {
        return;
    }
    // ミニマップを押している間の動きは面の送りだけ（帯の hover・境のカーソルを動かさない）。
    // プレビューの表の棒をつかんでいる間の動きもその表の送りだけ（#1883）。帯のタブのドラッグの間の
    // 動きもタブの並べ替えだけ（ADR 0056 の 2026-12-22 の追補）。
    if (drag_minimap(data) || drag_table_bar(data) || drag_tab(data))
    {
        return;
    }
    drag_explorer_divider(data);
    drag_split_divider(data);
    hover_explorer_divider(data);
    hover_split_divider(data);
    drag_selection(data);
    hover_explorer_row(data);
    hover_table_bar(data);
    point_at(data);
}

void EditorWindow::release_left(LPARAM data)
{
    // 面の上で押した左の離しは、その面の部品だけ: 鍵の問いの面（ADR 0210）・右クリックのメニュー
    // （#1051）・設定の面（#1836）・補完の面の候補の確定（#1844 の R1）。
    if (release_vim_keys(data) || release_context_menu(data) || release_settings(data) ||
        release_completion(data))
    {
        return;
    }
    // リンクの札の上で押した左の離しは、そのボタンだけ（#1869 の段 L2）。
    if (release_link_card(data))
    {
        return;
    }
    // 窓の操作を押して捕まえていたら、離したのはその押しの終わりだけ（#1464）。
    if (release_caption(data))
    {
        return;
    }
    // 境を押していたら、離したのは境のドラッグの終わりだけ（面の行・帯・本文の離しにしない・D78）。
    // 帯のタブを動かしていたら、離したのはドラッグの終わりだけ（×・「＋」・「∨」を動かさない・ADR
    // 0056 の 2026-12-22 の追補）。動かす前の離しは下の帯の離しへ流す。
    if (release_explorer_divider(data) || release_split_divider(data) || release_tab_drag())
    {
        return;
    }
    // ミニマップを押していたら、離したのはそのドラッグの終わりだけ（窓の操作の上で離しても閉じない・
    // #1464 と同じ）。
    if (release_minimap(data))
    {
        return;
    }
    // プレビューの表の棒をつかんでいたら、離したのはそのつかみの終わりだけ（#1883）。
    if (release_table_bar())
    {
        return;
    }
    // 選んだ文字を掴んでいたら、離したのは落とす（掴みかけなら今のクリック・#2186 の段 1）。
    if (!drop_text(data))
    {
        drag_selection(data);
    }
    // 全面の選択の捕まえを放す前に、押した文字と離した文字を組んで送る（#1869 の段 L2）。
    release_preview_link(data);
    end_selection_drag();
    release_preview_task(data);
    release_start_entry(data);
    release_title_bar(data);
    static_cast<void>(point_explorer(WM_LBUTTONUP, data));
}

// 点の下のミニマップの面（面が出ていて点がその上のときだけ値）。面は描画・本文の枠と同じ
// core::minimap_layout の 1 本（エクスプローラーの面の右の client から）。押しのときだけ引く。
std::optional<core::LayoutRect> EditorWindow::minimap_panel_under(LPARAM data) const
{
    if (!controller_.minimap_shown())
    {
        return std::nullopt;
    }
    const auto panel = core::minimap_layout(explorer_frame().body, dpi_,
                                            controller_.delivery().settings.font_size, true)
                           .panel;
    if (!core::contains(panel, low_word_of(data), high_word_of(data)))
    {
        return std::nullopt;
    }
    return panel;
}

// 面の上の押し（ADR 0171 の決定 5 の追補）。押した所へ跳び、窓が捕まえたときだけドラッグを覚える
// （捕まえの無い押しを残さない・#1464）。面の外なら偽。
bool EditorWindow::press_minimap(LPARAM data)
{
    const auto [grab, sent] =
        minimap_step(WM_LBUTTONDOWN, high_word_of(data), minimap_panel_under(data), std::nullopt);
    if (!grab.has_value())
    {
        return false;
    }
    left_pressed_ = band_press_after_minimap(grab, left_pressed_);
    SetCapture(window_);
    minimap_grab_ = GetCapture() == window_ ? grab : std::nullopt;
    // 押しの始まりで面を濃くする（送りが無い押しでも 1 回描く・#1487）。
    invalidate(RepaintCause::other);
    if (sent.has_value())
    {
        send(sent.value());
    }
    return true;
}

// 押したまま動かした。段が変わったときだけ送る。押していなければ偽（ほかの WM_MOUSEMOVE の道へ）。
// controller_.frame() は呼ばない（面の上端は押したときの値）。
bool EditorWindow::drag_minimap(LPARAM data)
{
    if (!minimap_grab_.has_value())
    {
        return false;
    }
    const auto [grab, sent] =
        minimap_step(WM_MOUSEMOVE, high_word_of(data), std::nullopt, minimap_grab_);
    minimap_grab_ = grab;
    if (sent.has_value())
    {
        send(sent.value());
    }
    return true;
}

// 離した。押していなければ偽。捕まえを放すと WM_CAPTURECHANGED がここへ戻るので、先に覚えを消す。
bool EditorWindow::release_minimap(LPARAM data)
{
    if (!minimap_grab_.has_value())
    {
        return false;
    }
    const auto [grab, sent] =
        minimap_step(WM_LBUTTONUP, high_word_of(data), std::nullopt, minimap_grab_);
    minimap_grab_ = grab;
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
    if (sent.has_value())
    {
        send(sent.value());
    }
    // 押しの終わりで面の濃さを戻す（#1487）。
    invalidate(RepaintCause::other);
    return true;
}

// ドラッグを終える（message は終えたメッセージ: 捕まえを失った WM_CAPTURECHANGED・Esc の
// WM_KEYDOWN。面が消えたときは WM_CAPTURECHANGED と同じ）。窓はその時点の
// 位置のまま。まだ捕まえていれば放す（覚えを先に消すので、戻る WM_CAPTURECHANGED は何もしない）。
void EditorWindow::end_minimap_drag(UINT message)
{
    if (!minimap_grab_.has_value())
    {
        return;
    }
    minimap_grab_ = minimap_step(message, 0, std::nullopt, minimap_grab_).first;
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
    invalidate(RepaintCause::other);
}

// WM_KEYDOWN の Esc（take_explorer_escape と同じ形）。押している間の Esc はドラッグを終えるだけで
// 本文・Vim・面へ流さず、その Esc を押し続けた繰り返し（bit 30）も離して押し直すまで食べる。
bool EditorWindow::take_minimap_escape(LPARAM data)
{
    constexpr LPARAM repeated_key_bit = LPARAM{1} << 30;
    if ((data & repeated_key_bit) != 0 && minimap_escape_held_)
    {
        return true;
    }
    minimap_escape_held_ = minimap_grab_.has_value();
    end_minimap_drag(WM_KEYDOWN);
    return minimap_escape_held_;
}

core::TitleBarLayout EditorWindow::title_bar() const
{
    RECT client{};
    GetClientRect(window_, &client);
    const auto layout = core::title_bar_layout(controller_.title_bar_input(client.right, dpi_));
    // Zen は帯の矩形だけ（窓を掴める所・ADR 0208 の決定 4）。描画と同じ zen_title_bar。
    return controller_.zen() == core::ZenMode::on ? core::zen_title_bar(layout) : layout;
}

// ステータスバーの当たりの配置（描画の status_layout_of と同じ欄の形）。Zen は下の 1 行で、
// どこも押せない（ADR 0208 の決定 4・5）。
core::StatusBarLayout EditorWindow::status_bar() const
{
    RECT client{};
    GetClientRect(window_, &client);
    const auto item = core::status_server_item(controller_.diagnostic_counts(),
                                               controller_.language_server_served());
    const auto layout = core::status_bar_layout(client.right, client.bottom, dpi_, item);
    if (controller_.zen() == core::ZenMode::off)
    {
        return layout;
    }
    return core::zen_status_bar(layout, active_body(controller_.delivery().settings), dpi_);
}

core::TitleBarTarget EditorWindow::title_bar_target_at(LPARAM data) const
{
    return core::title_bar_target(title_bar(), low_word_of(data), high_word_of(data));
}

bool EditorWindow::click_title_bar(LPARAM data, application::PointerClicks clicks)
{
    const auto target = title_bar_target_at(data);
    left_pressed_ = target;
    switch (target.hit)
    {
    case core::TitleBarHit::tab:
        // 題名のダブルクリックは、切り替えと固定を 1 意図で送る（ADR 0179 の決定 4-4）。controller
        // が 切り替えの成ったタブだけを固定するので、読めないタブが外れても隣を固定しない（#1427
        // L1）。
        if (clicks != application::PointerClicks::single)
        {
            send(application::PinTab{target.tab});
            return true;
        }
        {
            // 切り替えが成ったタブだけを掴む（横へ動かすと並べ替え・ADR 0056 の追補）。
            // 押したタブは押す前の番号で比べる（読めずに外れると右隣が同じ位置に入る）。
            const auto &ids = controller_.tab_ids();
            const auto pressed_id =
                target.tab < ids.size() ? std::optional{ids.at(target.tab)} : std::nullopt;
            send(application::SwitchTab{target.tab});
            grab_tab(target, pressed_id, data);
            return true;
        }
    // ×・「＋」・「∨」は離したときに動かす（窓の操作と同じ）。タブの札は押した時点で消す（#1789）。
    case core::TitleBarHit::tab_close:
        send(application::PointTitleBar{target, true});
        return true;
    case core::TitleBarHit::add_tab:
    case core::TitleBarHit::tab_list:
        return true;
    case core::TitleBarHit::caption:
    case core::TitleBarHit::minimize:
    case core::TitleBarHit::maximize:
    case core::TitleBarHit::close:
    case core::TitleBarHit::none:
        return false;
    }
    std::unreachable();
}

void EditorWindow::release_title_bar(LPARAM data)
{
    // 押した要素と離した要素が同じときだけ動かす。押して帯が送られ、同じ点へ来た × では閉じない。
    const auto pressed = std::exchange(left_pressed_, std::nullopt);
    if (controller_.command_palette_active())
    {
        return;
    }
    const auto target = core::title_bar_released(pressed, title_bar_target_at(data));
    if (!target.has_value())
    {
        return;
    }
    if (target.value().hit == core::TitleBarHit::tab_close)
    {
        close_tab(target.value().tab);
    }
    if (target.value().hit == core::TitleBarHit::add_tab)
    {
        send(application::NewTab{});
    }
    // 「∨」は Ctrl+P の面にタブの一覧を開く（ADR 0057 の決定 7）。面が開いている間は上で
    // 帯のクリックを受けないので、閉じるのは Esc と面の外のクリック（今の Ctrl+P と同じ）。
    if (target.value().hit == core::TitleBarHit::tab_list)
    {
        send(application::OpenTabList{});
    }
}

void EditorWindow::press_middle(LPARAM data)
{
    middle_pressed_ = std::nullopt;
    if (controller_.vim_keys_question_open())
    {
        return;
    }
    if (swallow_idle_press(WM_MBUTTONDOWN, data))
    {
        return;
    }
    // 補完の面の上の中ボタンは面を閉じるだけ（#1844 の L3b）。
    if (controller_.command_palette_active() || close_completion_under(data))
    {
        return;
    }
    middle_pressed_ = title_bar_target_at(data);
    // タブの上の中ボタンは押した時点でタブの札を消す（#1789）。
    const auto hovered = core::title_bar_hover(middle_pressed_.value());
    if (core::tab_tip_tab(hovered).has_value())
    {
        send(application::PointTitleBar{hovered, true});
    }
}

void EditorWindow::middle_click(LPARAM data)
{
    const auto pressed = std::exchange(middle_pressed_, std::nullopt);
    if (controller_.command_palette_active())
    {
        return;
    }
    const auto target = core::title_bar_released(pressed, title_bar_target_at(data));
    if (!target.has_value())
    {
        return;
    }
    if (target.value().hit == core::TitleBarHit::tab ||
        target.value().hit == core::TitleBarHit::tab_close)
    {
        close_tab(target.value().tab);
    }
}

void EditorWindow::point_at(LPARAM data)
{
    // 窓の外や caption（非クライアント領域）へ出たとき WM_MOUSELEAVE が来るように頼む。
    TRACKMOUSEEVENT track{};
    track.cbSize = static_cast<DWORD>(sizeof(track));
    track.dwFlags = TME_LEAVE;
    track.hwndTrack = window_;
    TrackMouseEvent(&track);
    hover(core::title_bar_hover(title_bar_target_at(data)));
}

void EditorWindow::hover(const std::optional<core::TitleBarTarget> &target)
{
    // 前の値は application の状態が持つ。変わったときだけ意図を送る（ADR 0056 の決定 3）。
    RECT client{};
    GetClientRect(window_, &client);
    if (controller_.title_bar_input(client.right, dpi_).hovered == target)
    {
        return;
    }
    send(application::PointTitleBar{target});
}

LRESULT EditorWindow::hit_test(LPARAM data) noexcept
{
    POINT point{low_word_of(data), high_word_of(data)};
    ScreenToClient(window_, &point);
    RECT client{};
    GetClientRect(window_, &client);
    const auto hit = core::title_bar_target(title_bar(), point.x, point.y).hit;
    // 最大化していなければ縁（8 DIP・8 方向・窓の操作の上は 4 DIP）が窓の操作より先に勝つ（右上の
    // 角・× の上端と右端・#1498）。最大化した窓とモニターの端に接した辺には縁が無い。全画面の間も
    // 縁でつかめない（ADR 0199 の 2026-12-10 の追補の決定 5）。
    RECT placed{};
    GetWindowRect(window_, &placed);
    const auto borders =
        resize_borders(core::to_pixels(resize_border_dips, dpi_), fullscreen_.borderless(window_),
                       placed, monitor_edges(window_));
    return window_hit(point, client, borders, hit);
}

LRESULT EditorWindow::press_caption(UINT message, WPARAM word, LPARAM data) noexcept
{
    // 押した窓の操作は帯と同じ left_pressed_ に覚え、離した要素と同じときだけ動かす（ADR 0056 の
    // 決定 9・#1464）。client で押して × の上で離した WM_NCLBUTTONUP だけでは閉じない。
    // クライアントの外を押したら開いている右クリックのメニューを閉じる（#1051）。
    if (message == WM_NCLBUTTONDOWN || message == WM_NCLBUTTONDBLCLK)
    {
        close_context_menu_outside();
    }
    const auto at = caption_target_of(word);
    const auto [pressed, button] = caption_step(message, at, left_pressed_);
    left_pressed_ = pressed;
    // 起動画面の行の押しは非クライアントの押しと離しで消す（窓の操作の上で離して行を開かない）。
    start_pressed_ = std::nullopt;
    // 全画面の間は帯の空きのドラッグで動かさず、ダブルクリックは全画面をやめる（ADR 0199 の
    // 2026-12-10 の追補の決定 5）。既定の処理へ渡すと動かす輪と最大化の切り替えが始まる。
    if (fullscreen_.take_caption(window_, message, word))
    {
        return 0;
    }
    if (!window_button(at.hit))
    {
        return DefWindowProcW(window_, message, word, data);
    }
    // 押下は飲み込み、離したときに動かす。DefWindowProcW に任せると OS の描画が混ざる。押した後は
    // 捕まえて、窓の外の離しも WM_LBUTTONUP で受ける（release_caption）。
    if (message != WM_NCLBUTTONUP)
    {
        SetCapture(window_);
        // 捕まえられなければ覚えない（離しが届かず古い押しが残る・選択と境のドラッグと同じ）。
        if (GetCapture() != window_)
        {
            left_pressed_ = std::nullopt;
        }
        return 0;
    }
    finish_caption(button);
    return 0;
}

bool EditorWindow::release_caption(LPARAM data) noexcept
{
    if (!holds_caption_press(left_pressed_))
    {
        return false;
    }
    const auto [pressed, button] =
        caption_step(WM_LBUTTONUP, title_bar_target_at(data), left_pressed_);
    left_pressed_ = pressed;
    finish_caption(button);
    return true;
}

void EditorWindow::finish_caption(std::optional<WPARAM> button) noexcept
{
    // 覚えは先に消してある。捕まえを放すと WM_CAPTURECHANGED が戻るが、消す押しはもう無い。
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
    if (button.has_value())
    {
        activate_caption(button.value());
    }
}

void EditorWindow::activate_caption(WPARAM word) noexcept
{
    if (word == HTMINBUTTON)
    {
        ShowWindow(window_, SW_MINIMIZE);
    }
    // 全画面の間の □ は全画面をやめる（ADR 0199 の 2026-12-10 の追補の決定 5）。
    if (word == HTMAXBUTTON && !fullscreen_.take_maximize_button(window_))
    {
        ShowWindow(window_, IsZoomed(window_) != 0 ? SW_RESTORE : SW_MAXIMIZE);
    }
    if (word == HTCLOSE)
    {
        // 閉じる経路は WM_CLOSE 1 本（ARC-001）。未保存の確認もそこで 1 度だけ起きる。
        SendMessageW(window_, WM_CLOSE, 0, 0);
    }
}

void EditorWindow::press_left(LPARAM data, application::PointerClicks clicks)
{
    // 起動画面の行で始まった押しの列（ダブル・トリプルクリック）は本文へ渡さない。1 回目の離しで
    // 開いた文書の語を 2 回目の押しが選ばない（ADR 0172 の追補 24）。
    // 補完の面の行で始まった押しの列も同じ（1 回目の離しで確定して面が閉じた後の 2 回目の押しが、
    // 面の下の語を選ばない・#1844 の R1b）。
    if ((clicks != application::PointerClicks::single && start_click_began_) ||
        completion_swallows_press(clicks, completion_click_began_))
    {
        return;
    }
    start_click_began_ = false;
    completion_click_began_ = false;
    // 右クリックのメニューが開いている間の押しはメニューへ（外なら閉じるだけ・#1051）。
    if (press_context_menu(data))
    {
        return;
    }
    // 設定の面が開いている間の押しは面へ（外なら閉じて保存するだけ・#1836）。
    if (press_settings(data))
    {
        return;
    }
    // 補完の面の上の押しは面へ（本文へ渡さない・面の外は今までどおり本文へ）。
    if (press_completion(data))
    {
        return;
    }
    // リンクの札の上の押しは札へ（外なら閉じてから今までどおり・#1869 の段 L2）。
    if (press_link_card(data))
    {
        return;
    }
    click_client(data, clicks);
}

void EditorWindow::click_client(LPARAM data, application::PointerClicks clicks)
{
    left_pressed_ = std::nullopt;
    start_pressed_ = std::nullopt;
    preview_task_press_.forget();
    preview_link_pressed_.reset();
    if (controller_.command_palette_active())
    {
        click_palette(data);
        return;
    }
    if (click_title_bar(data, clicks))
    {
        return;
    }
    const auto layout = status_bar();
    const bool in_status = core::contains(layout.band, low_word_of(data), high_word_of(data));
    if (controller_.command_line_active() && in_status)
    {
        return;
    }
    if (controller_.command_line_active())
    {
        send(application::CancelCommand{});
    }
    if (controller_.delivery().command_message.has_value() && in_status)
    {
        send(application::CancelCommand{});
        return;
    }
    if (press_explorer_divider(data) || point_explorer(WM_LBUTTONDOWN, data) ||
        press_minimap(data) || press_split_divider(data))
    {
        return;
    }
    // キャレットの上の診断の文はモードの後ろに出てトグルを覆わないので、文の間もトグルを押せる
    // （ADR 0161 の 2026-11-24 の追補・#2025）。
    switch (core::status_bar_hit(layout, low_word_of(data), high_word_of(data)))
    {
    // 意図は「どちらを選んだか」。同じ側を押しても controller が同じ表示値を返すだけ（ARC-011）。
    case core::StatusBarHit::toggle_ordinary:
        send(application::SelectEditMode{core::EditMode::ordinary});
        return;
    case core::StatusBarHit::toggle_vim:
        send(application::SelectEditMode{core::EditMode::vim});
        return;
    // 右の文字コードと改行の項目は保存の形の面を開く（ADR 0010 の追補 #1049 の決定 2 の (a)）。
    case core::StatusBarHit::encoding:
        send(application::OpenDocumentFormatList{core::DocumentFormatKind::encoding});
        return;
    case core::StatusBarHit::line_ending:
        send(application::OpenDocumentFormatList{core::DocumentFormatKind::line_ending});
        return;
    case core::StatusBarHit::none:
        break;
    }
    click_body(data, clicks);
}

// もう 1 つの枠を押したら先にその枠へ移り、移った後の配置で同じ点を解く（ADR 0148 の決定 11）。
// プレビューの枠は移る先ではないので、押しても何もしない（本文のキャレットも動かさない・ADR
// 0155）。
void EditorWindow::click_body(LPARAM data, application::PointerClicks clicks)
{
    // 面に焦点がある間に本文を押したら焦点を本文へ戻す。面の Esc と同じ意図（ADR 0162 の追補）。
    if (controller_.explorer_focused())
    {
        send(application::ExplorerKey{application::ExplorerKeyKind::esc});
    }
    // 全面プレビューの間は本文の面の全部がプレビューで、押すのはチェックボックスか描いた文字の
    // 選択（本文のキャレットも枠も動かさない・ADR 0155 の改訂 15・18・追補 24）。
    if (full_previewing())
    {
        press_full_preview(data);
        return;
    }
    // 起動画面の行の上の押しは行を覚えるだけ（本文のキャレットを動かさない・ADR 0172 の決定 4）。
    if (press_start_entry(data))
    {
        return;
    }
    const auto settings = controller_.delivery().settings;
    const auto other =
        core::other_pane_layout(body_panes(settings.font_size), controller_.split().active_side);
    if (other.has_value() &&
        core::contains(other.value().band, low_word_of(data), high_word_of(data)))
    {
        if (previewing())
        {
            press_side_preview(data);
            return;
        }
        send(application::SwitchPane{});
    }
    if (core::contains(active_body(settings).band, low_word_of(data), high_word_of(data)))
    {
        place_caret(data, clicks);
    }
}

std::optional<std::size_t> EditorWindow::start_row_at(const application::StartScreenView &view,
                                                      LPARAM data) const
{
    // 描画と同じ操作中の枠（面とミニマップを除いた client の pane_layouts の active_side・
    // body_panes の 1 本）。鍵の行は選べないので、鍵の枠の幅は当たりに効かない（0 を渡す）。
    const auto body = active_body(controller_.delivery().settings);
    const auto layout = core::start_screen_layout(
        body, dpi_, core::start_screen_shape(view.entries, view.lists_read), 0);
    if (!layout.has_value())
    {
        return std::nullopt;
    }
    return core::start_screen_row_at(layout.value(), body, low_word_of(data), high_word_of(data));
}

bool EditorWindow::press_start_entry(LPARAM data)
{
    const auto view = controller_.start_screen();
    start_pressed_ = view.has_value() ? core::start_pressed(view.value().entries,
                                                            start_row_at(view.value(), data))
                                      : std::nullopt;
    start_click_began_ = start_pressed_.has_value();
    return start_pressed_.has_value();
}

void EditorWindow::release_start_entry(LPARAM data)
{
    const auto pressed = std::exchange(start_pressed_, std::nullopt);
    if (!pressed.has_value())
    {
        return;
    }
    // 押して離すまでの間に行の列が変わったら（読みが届いた・行が外れた）、同じ位置の行の中身が
    // 違うので実行しない。起動画面が消えていれば何もしない（レビュー M3・追補 24）。
    const auto view = controller_.start_screen();
    if (!view.has_value())
    {
        return;
    }
    const auto chosen =
        core::start_released(pressed, view.value().entries, start_row_at(view.value(), data));
    if (chosen.has_value())
    {
        send(application::ChooseStartEntry{chosen.value()});
    }
}

void EditorWindow::click_palette(LPARAM data)
{
    RECT client{};
    GetClientRect(window_, &client);
    const auto view = controller_.command_palette_view();
    if (!view.has_value())
    {
        return;
    }
    const auto &palette = view.value();
    const auto layout =
        core::palette_layout(client.right, client.bottom, dpi_, {palette.total, palette.placement});
    // 見出しの右端の印は Ctrl+Shift+P と同じ（ADR 0189 の決定 3）。
    if (core::palette_toggle_hit(layout, low_word_of(data), high_word_of(data)))
    {
        run_operation(core::EditorOperation::cycle_finder_preview);
        return;
    }
    const auto hit = core::palette_hit(layout, low_word_of(data), high_word_of(data));
    if (hit.has_value())
    {
        send(application::ActivateCommandChoice{palette.first + hit.value()});
        return;
    }
    if (!core::contains(layout.panel, low_word_of(data), high_word_of(data)))
    {
        send(application::CancelCommand{});
    }
}

void EditorWindow::place_caret(LPARAM data, application::PointerClicks clicks)
{
    const auto anchoring =
        held(VK_SHIFT) ? core::SelectionAnchoring::extend : core::SelectionAnchoring::collapse;
    const POINT point{low_word_of(data), high_word_of(data)};
    drag_clicks_ = clicks;
    drag_press_point_ = point;
    drag_moved_ = false;
    drag_shape_ =
        held(VK_MENU) ? application::PointerShape::block : application::PointerShape::characters;
    if (clicks == application::PointerClicks::single &&
        anchoring == core::SelectionAnchoring::collapse && mode_ == core::EditMode::ordinary)
    {
        hold_text(point);
        return;
    }
    point_text(point, anchoring, clicks);
    // 通常モードの語と行を選んだ押しはドラッグを始めない（離したときの位置で選択を縮めない・
    // #1250）。Vim のモードは語と行の単位で伸ばす（gvim の do_mouse・#2188）。
    if (clicks == application::PointerClicks::single || mode_ == core::EditMode::vim)
    {
        begin_selection_drag();
    }
}

// 通常モードの 1 回目の押し（Shift なし・#2186 の段 1）。選択の上なら controller が掴みかけにし、
// そうでなければ今のクリックと同じ PointText を受ける。どちらもドラッグを始める（選択の伸ばしか
// 文字の掴みかは動きのたびに controller の段で分ける）。捕まえられなければ掴みかけを残さず、今の
// クリックにする（離しが届かない）。
void EditorWindow::hold_text(POINT point)
{
    selection_point_ = point;
    text_press_point_ = point;
    send(application::HoldText{
        text_point(point, core::SelectionAnchoring::collapse, application::PointerClicks::single)});
    begin_selection_drag();
    if (!selecting_ && controller_.text_drag_phase().has_value())
    {
        send(application::CancelTextDrag{});
        point_text(point, core::SelectionAnchoring::collapse, application::PointerClicks::single);
    }
}

application::PointerClicks EditorWindow::counted_clicks(application::PointerClicks pressed,
                                                        LPARAM data)
{
    const POINT point{low_word_of(data), high_word_of(data)};
    const LONG pressed_at = GetMessageTime();
    // 升は OS のダブルクリックの升（幅と高さの全体・押した点が中心）。時刻は 32 ビットで巡るので
    // 符号なしの差で比べる。
    const bool close_by =
        std::abs(point.x - last_click_point_.x) <= GetSystemMetrics(SM_CXDOUBLECLK) / 2 &&
        std::abs(point.y - last_click_point_.y) <= GetSystemMetrics(SM_CYDOUBLECLK) / 2;
    const bool soon = static_cast<DWORD>(pressed_at) - static_cast<DWORD>(last_click_time_) <=
                      GetDoubleClickTime();
    const bool continued = last_clicks_ != application::PointerClicks::single && close_by && soon;
    const auto clicks = continued ? application::PointerClicks::triple : pressed;
    last_clicks_ = clicks;
    last_click_time_ = pressed_at;
    last_click_point_ = point;
    return clicks;
}

std::int32_t EditorWindow::title_bar_width() const
{
    RECT client{};
    GetClientRect(window_, &client);
    return core::to_dips(client.right, dpi_);
}

void EditorWindow::turn_wheel(WPARAM word, LPARAM data)
{
    const auto delta = static_cast<std::int16_t>(HIWORD(word));
    // 鍵の問いの面が開いている間のホイールは、どこの上でも面の送りだけ（ADR 0210）。
    if (wheel_vim_keys(delta))
    {
        return;
    }
    // Ctrl を押したホイールは、面・エクスプローラー・プレビュー・帯の上でも字の大きさ（ADR 0150 の
    // 追補・#1048）。送りの分岐より前に見る。Ctrl の無いホイールは残りを捨てる。
    if ((GET_KEYSTATE_WPARAM(word) & MK_CONTROL) != 0)
    {
        zoom_wheel(delta);
        return;
    }
    zoom_wheel_remainder_ = 0;
    // 設定の面の上のホイールは面の行だけを送る（面の外は下の今の道・#1836）。
    if (wheel_settings(delta, data))
    {
        return;
    }
    settings_wheel_remainder_ = 0;
    // 面の上のホイールは一覧だけを送り、選択は動かさない（ADR 0150 の決定 2）。
    if (controller_.command_palette_active())
    {
        scroll_palette(delta);
        return;
    }
    // 面を閉じた後のホイールは面の余りを持ち越さない（#737）。
    palette_wheel_remainder_ = 0;
    // 補完の面の上のホイールは面の行だけを送る（#1844 の R1）。
    if (scroll_completion(delta, data))
    {
        return;
    }
    if (over_title_bar(data))
    {
        scroll_tabs(delta);
        return;
    }
    // エクスプローラーの面の上は面の行だけを送る（ADR 0162 の決定 4・wheel_turned の累積）。
    if (over_explorer(data))
    {
        scroll_explorer(delta);
        return;
    }
    explorer_wheel_remainder_ = 0;
    // Shift+縦のホイールはプレビューの広い表の上ならその表を横に送る（奥が左・#1883）。表の外は
    // 今までどおり縦。
    if ((GET_KEYSTATE_WPARAM(word) & MK_SHIFT) != 0 && wheel_table(-delta, data))
    {
        return;
    }
    scroll_body(delta, data);
}

void EditorWindow::scroll_palette(std::int32_t delta)
{
    // 本文と同じく delta を累積して行に変える（#737）。1 刻みの行数は OS の設定から
    // （1 画面の設定なら面の見えている行数・#499）。
    std::size_t visible = 0;
    if (wheel_setting_ == WHEEL_PAGESCROLL)
    {
        RECT client{};
        GetClientRect(window_, &client);
        visible = core::palette_window_rows(client.right, client.bottom, dpi_,
                                            controller_.palette_placement());
    }
    const auto turn = wheel_turned(palette_wheel_remainder_, delta,
                                   wheel_lines_per_notch(wheel_setting_, visible));
    palette_wheel_remainder_ = turn.remainder;
    if (turn.lines == 0)
    {
        return;
    }
    send(application::ScrollPaletteList{turn.lines});
}

void EditorWindow::scroll_body(std::int32_t delta, LPARAM data)
{
    // 1 刻みの行数は OS の設定から。1 画面の設定なら見えている行数（#499）。
    std::size_t visible = 0;
    if (wheel_setting_ == WHEEL_PAGESCROLL)
    {
        RECT client{};
        GetClientRect(window_, &client);
        visible = core::body_layout(client.right, client.bottom, dpi_,
                                    controller_.delivery().settings.font_size)
                      .visible_lines;
    }
    const auto turn =
        wheel_turned(body_wheel_remainder_, delta, wheel_lines_per_notch(wheel_setting_, visible));
    body_wheel_remainder_ = turn.remainder;
    if (turn.lines == 0)
    {
        return;
    }
    // 点の下の枠を送る。もう 1 つの枠なら枠を移らずに送る（ADR 0148 の決定 11）。
    if (over_other_pane(data))
    {
        send(application::ScrollPane{turn.lines});
        return;
    }
    send(application::ScrollLines{turn.lines});
    // 掴んで動かしている間は、送った本文の上で印を引き直す（離す所と印を揃える・#2186 のレビュー
    // n2）。
    if (selecting_ && controller_.text_drag_phase() == application::TextDragPhase::dragging)
    {
        drag_text(selection_point_);
    }
}

void EditorWindow::read_wheel_setting()
{
    // 起動と WM_SETTINGCHANGE で読む 1 か所。読めなければ Windows の既定の 3 行。値が変わったとき
    // だけ単位が変わるので前の余りを捨てる（ほかの設定の変更でも WM_SETTINGCHANGE は来る）。
    UINT lines = default_wheel_scroll_lines;
    if (SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0) == FALSE)
    {
        lines = default_wheel_scroll_lines;
    }
    if (lines != wheel_setting_)
    {
        body_wheel_remainder_ = 0;
        palette_wheel_remainder_ = 0;
    }
    wheel_setting_ = lines;
}

void EditorWindow::read_hover_setting()
{
    // 読めないか 0 なら Windows の既定の 400 ms（#1789）。時刻は読まず、待ちは OS
    // のタイマーが数える。
    UINT milliseconds = 0;
    if (SystemParametersInfoW(SPI_GETMOUSEHOVERTIME, 0, &milliseconds, 0) == FALSE ||
        milliseconds == 0)
    {
        milliseconds = default_tab_tip_milliseconds;
    }
    hover_setting_ = milliseconds;
}

bool EditorWindow::over_other_pane(LPARAM data) const
{
    // WM_MOUSEWHEEL の位置は画面の座標なので、クライアントの座標に直してから見る。
    POINT point{low_word_of(data), high_word_of(data)};
    ScreenToClient(window_, &point);
    const auto other = core::other_pane_layout(body_panes(controller_.font_size()),
                                               controller_.split().active_side);
    return other.has_value() && core::contains(other.value().band, point.x, point.y);
}

bool EditorWindow::over_title_bar(LPARAM data) const
{
    // WM_MOUSEWHEEL の位置は画面の座標なので、クライアントの座標に直してから帯の上かを見る。
    POINT point{low_word_of(data), high_word_of(data)};
    ScreenToClient(window_, &point);
    return core::title_bar_target(title_bar(), point.x, point.y).hit != core::TitleBarHit::none;
}

void EditorWindow::scroll_tabs(std::int32_t delta)
{
    // 刻みに満たない分は次へ繰り越す（高分解能のホイール）。奥が正・手前が負（ADR 0056 の決定 3）。
    tab_wheel_remainder_ += delta;
    const std::int32_t notches = tab_wheel_remainder_ / WHEEL_DELTA;
    tab_wheel_remainder_ %= WHEEL_DELTA;
    if (notches != 0)
    {
        send(application::ScrollTabs{notches});
    }
}

void EditorWindow::zoom_wheel(std::int32_t delta)
{
    // 1 刻み（WHEEL_DELTA）で 1 段。本文と同じ wheel_turned の累積で、lines の負が奥（大きく）。
    // 実行は鍵（Ctrl+＋ / −）と一覧と同じ run_operation の 1 本（ADR 0078 / ADR 0150 の追補）。
    const auto turn = wheel_turned(zoom_wheel_remainder_, delta, 1);
    zoom_wheel_remainder_ = turn.remainder;
    const auto operation = zoom_wheel_operation(turn.lines);
    for (std::int32_t step = 0; step < (turn.lines < 0 ? -turn.lines : turn.lines); ++step)
    {
        run_operation(operation);
    }
}
} // namespace nenenib::ui::win32
