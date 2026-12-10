// EditorWindow のエクスプローラーの面の群（ADR 0162 の決定 4・ADR 0158 の追補 7）。面に焦点が
// あるときの鍵の写し・面の上の押した行と離した行とダブルクリック・ホイール・面と本文の境の
// ドラッグ（追補 D78）。面の状態と規則は application が持ち、ここは窓の入力を意図へ写すだけ。
#include "EditorWindow.hpp"
#include "EditorWindowDetail.hpp"

#include "ExplorerKey.hpp"
#include "ExplorerKeyKind.hpp"
#include "ExplorerLayout.hpp"
#include "ExplorerPointer.hpp"
#include "ExplorerPointing.hpp"
#include "ExplorerResizing.hpp"
#include "ExplorerView.hpp"
#include "HoverExplorer.hpp"
#include "LayoutRect.hpp"
#include "PointExplorer.hpp"
#include "ResizeExplorer.hpp"
#include "ScrollExplorer.hpp"
#include "WheelTurn.hpp"

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>

namespace nenenib::ui::win32
{
namespace
{
using application::ExplorerKeyKind;
using detail::high_word_of;
using detail::low_word_of;

// 表の 2 欄目: WM_KEYDOWN の仮想キーで引く行か、WM_CHAR の文字で引く行か。
constexpr bool pressed = false;
constexpr bool typed = true;
// 表の 4 欄目: 操作の鍵（core の operation_bindings）より先に面が受ける行か（#1014・ADR 0204 の
// 決定 4）。立てるのは F2 の 1 行だけ（面に焦点があるときは名前の変更・無いときは rename_symbol）。
constexpr bool before_operations = true;
constexpr bool after_operations = false;

// 面に焦点があるときの鍵の表（決定 4・#2119 の段 1）。表にない鍵と文字は捨てる（Vim の表と `map`
// の表を通さない）。j k h l と特別な鍵は仮想キー（Shift を見ない・今までのまま）、大小で意味の
// 違う g G n N R と、配列で鍵の場所が変わる / ? は WM_CHAR の文字で引く（1 打鍵が両方の行に当たら
// ない）。R は開いていて読み込み済みのフォルダの読み直し（#2226 の段 1）。ファイル操作（#1014）は
// a A r d が文字、F2 と Delete が仮想キー。
using ExplorerKeyRow = std::tuple<WPARAM, bool, ExplorerKeyKind, bool>;
constexpr std::array<ExplorerKeyRow, 27> explorer_keys{{
    {'J', pressed, ExplorerKeyKind::j, after_operations},
    {'K', pressed, ExplorerKeyKind::k, after_operations},
    {'H', pressed, ExplorerKeyKind::h, after_operations},
    {'L', pressed, ExplorerKeyKind::l, after_operations},
    {VK_RETURN, pressed, ExplorerKeyKind::enter, after_operations},
    {VK_ESCAPE, pressed, ExplorerKeyKind::esc, after_operations},
    {VK_DOWN, pressed, ExplorerKeyKind::down, after_operations},
    {VK_UP, pressed, ExplorerKeyKind::up, after_operations},
    {VK_LEFT, pressed, ExplorerKeyKind::left, after_operations},
    {VK_RIGHT, pressed, ExplorerKeyKind::right, after_operations},
    {VK_HOME, pressed, ExplorerKeyKind::home, after_operations},
    {VK_END, pressed, ExplorerKeyKind::end, after_operations},
    {VK_PRIOR, pressed, ExplorerKeyKind::page_up, after_operations},
    {VK_NEXT, pressed, ExplorerKeyKind::page_down, after_operations},
    {VK_F2, pressed, ExplorerKeyKind::f2, before_operations},
    {VK_DELETE, pressed, ExplorerKeyKind::delete_key, after_operations},
    {L'g', typed, ExplorerKeyKind::g, after_operations},
    {L'G', typed, ExplorerKeyKind::capital_g, after_operations},
    {L'n', typed, ExplorerKeyKind::n, after_operations},
    {L'N', typed, ExplorerKeyKind::capital_n, after_operations},
    {L'/', typed, ExplorerKeyKind::slash, after_operations},
    {L'?', typed, ExplorerKeyKind::question, after_operations},
    {L'R', typed, ExplorerKeyKind::capital_r, after_operations},
    {L'a', typed, ExplorerKeyKind::a, after_operations},
    {L'A', typed, ExplorerKeyKind::capital_a, after_operations},
    {L'r', typed, ExplorerKeyKind::r, after_operations},
    {L'd', typed, ExplorerKeyKind::d, after_operations},
}};

[[nodiscard]] const ExplorerKeyRow *explorer_row_for(WPARAM key, bool character) noexcept
{
    for (const auto &row : explorer_keys)
    {
        if (std::get<0>(row) == key && std::get<1>(row) == character)
        {
            return &row;
        }
    }
    return nullptr;
}

[[nodiscard]] std::optional<ExplorerKeyKind> explorer_key_for(WPARAM key, bool character) noexcept
{
    const auto *row = explorer_row_for(key, character);
    return row != nullptr ? std::optional{std::get<2>(*row)} : std::nullopt;
}
} // namespace

// 面に焦点があるときの鍵（WM_KEYDOWN）。操作の鍵（Ctrl+P・F1・Ctrl+Shift+E など）は press_key が
// 先に受けるので、ここへ来るのはそれ以外の鍵だけ。文字の鍵の WM_CHAR は type_character が捨てる。
void EditorWindow::press_explorer_key(WPARAM word)
{
    const auto kind = explorer_key_for(word, pressed);
    if (kind.has_value())
    {
        send(application::ExplorerKey{kind.value()});
    }
}

// 面に焦点があるとき、操作の鍵より先に面が受ける鍵（表の印の行・#1014 の F2）。受けたら真。
// 入力行が開いていれば受けない（press_key が先に入力行へ渡す）。
bool EditorWindow::press_explorer_first(WPARAM word)
{
    if (!controller_.explorer_focused())
    {
        return false;
    }
    const auto *row = explorer_row_for(word, pressed);
    if (row == nullptr || std::get<3>(*row) != before_operations)
    {
        return false;
    }
    send(application::ExplorerKey{std::get<2>(*row)});
    return true;
}

// 面に焦点があり入力行が無いときの文字（WM_CHAR・#2119 の段 1）。表の文字の行だけを送り、ほかの
// 文字は捨てる（本文へ入れない）。面が受けた（焦点があり入力行が無い）なら真。
bool EditorWindow::type_explorer_character(WPARAM word)
{
    if (!controller_.explorer_focused() || controller_.command_line_active())
    {
        return false;
    }
    const auto kind = explorer_key_for(word, typed);
    if (kind.has_value())
    {
        send(application::ExplorerKey{kind.value()});
    }
    return true;
}

// 点の下の面の行（木の行の位置）。面の外なら値なし。面の先頭の行（ルート名）と行の無い所は
// 木の行の数（行の外・controller は何もしない・押した印は消す）。行の高さは core の
// explorer_line_at の 1 本が決める（描画の explorer_line と同じ寸法・#1390）。
std::optional<std::size_t> EditorWindow::explorer_row_at(LPARAM data) const
{
    const auto line =
        core::explorer_line_at(explorer_frame(), low_word_of(data), high_word_of(data));
    if (!line.has_value())
    {
        return std::nullopt;
    }
    const auto view = controller_.explorer_view();
    if (!view.has_value())
    {
        return std::nullopt;
    }
    if (line.value() == 0 || line.value() > view.value().rows.size())
    {
        return view.value().total;
    }
    return view.value().first_visible + line.value() - 1;
}

// WM_MOUSEMOVE の点の下の面の画面の行（#1390・帯の hover と同じ形）。ルート名の行・面の外・境の
// ドラッグの間・境の上（左右の矢印のカーソル・hover_explorer_divider が先に決める）・本文と全面
// プレビューの選択のドラッグの間・Ctrl+P の面が開いている間は値なし（レビュー V-1428 の L-4）。
// 面が消えていれば controller の 1 欄を読むだけで配置を引かない。行の数は見ない（見えている行の
// 外は controller が値なしとして写す）。
void EditorWindow::hover_explorer_row(LPARAM data)
{
    std::optional<std::size_t> line;
    if (controller_.explorer_width().has_value() && !explorer_grab_offset_.has_value() &&
        !over_explorer_divider_ && !selecting_ && !preview_dragging_ &&
        !controller_.command_palette_active())
    {
        const auto at =
            core::explorer_line_at(explorer_frame(), low_word_of(data), high_word_of(data));
        if (at.has_value() && at.value() > 0)
        {
            line = at.value() - 1;
        }
    }
    hover_explorer_line(line);
}

// 前の値は application の状態が持つ。変わったときだけ意図を送る（ADR 0056 の決定 3 と同じ）。
void EditorWindow::hover_explorer_line(std::optional<std::size_t> line)
{
    if (controller_.explorer_hovered() == line)
    {
        return;
    }
    send(application::HoverExplorer{line});
}

// 面の行の上の左ボタン（ADR 0056 の決定 9・ADR 0162 の決定 4 の改め #1388）。押しと DBLCLK は
// 面の上の行（ルート名と行の無い所は行の外）を、離しは押した印が立っているときだけ離した点の行
// （面の外なら行の外・controller が押した印を消す）を送る。写しは explorer_pointing_of の 1 本で、
// クリックとダブルクリックの意味は controller が決める。面の上で受けたら真。
bool EditorWindow::point_explorer(UINT message, LPARAM data)
{
    const auto pointing = explorer_pointing_of(message, explorer_pressed_);
    if (!pointing.has_value())
    {
        return false;
    }
    auto row = explorer_row_at(data);
    if (pointing.value() == application::ExplorerPointing::released)
    {
        explorer_pressed_ = false;
        const auto view = controller_.explorer_view();
        if (!view.has_value())
        {
            return false;
        }
        row = row.value_or(view.value().total);
    }
    if (!row.has_value())
    {
        return false;
    }
    explorer_pressed_ = explorer_pressed_after(pointing.value());
    send(application::PointExplorer{row.value(), pointing.value()});
    return true;
}

void EditorWindow::scroll_explorer(std::int32_t delta)
{
    // 1 刻みの行数は OS の設定から。1 画面の設定なら本文の見えている行数。
    std::size_t visible = 0;
    if (wheel_setting_ == WHEEL_PAGESCROLL)
    {
        visible = active_body(controller_.delivery().settings).visible_lines;
    }
    const auto turn = wheel_turned(explorer_wheel_remainder_, delta,
                                   wheel_lines_per_notch(wheel_setting_, visible));
    explorer_wheel_remainder_ = turn.remainder;
    if (turn.lines == 0)
    {
        return;
    }
    send(application::ScrollExplorer{turn.lines});
}

// ---------------------------------------------------------------- 境のドラッグ（ADR 0162 の追補
// D78）

// 点が面と本文の境（左右 3 DIP）の上か。面が消えていれば設定を読まずに偽（マウスの動くたびに
// 通るので、frame を作らない・面が消えている道は controller の 1 欄を読むだけ）。
bool EditorWindow::explorer_divider_at(std::int32_t x, std::int32_t y) const
{
    if (!controller_.explorer_width().has_value())
    {
        return false;
    }
    return core::explorer_divider_hit(explorer_frame(), dpi_, x, y);
}

// 面の右端を点 x に置いたときに覚える幅（DIP）。押した点と右端のずれを引く。
std::int32_t EditorWindow::explorer_width_at(std::int32_t x) const
{
    RECT client{};
    GetClientRect(window_, &client);
    return core::explorer_dragged_width(client.right, dpi_, x - explorer_grab_offset_.value_or(0));
}

// 境の押し。面の行の押しより先に引く（境は面の右端の行と重なる）。押しただけでは何も送らない。
bool EditorWindow::press_explorer_divider(LPARAM data)
{
    const auto x = low_word_of(data);
    if (!explorer_divider_at(x, high_word_of(data)))
    {
        return false;
    }
    const auto panel = explorer_frame().panel;
    SetCapture(window_);
    if (GetCapture() == window_ && panel.has_value())
    {
        explorer_grab_offset_ = x - panel.value().right;
        explorer_grab_x_ = x;
        explorer_drag_point_ = data;
        explorer_dragged_.reset();
    }
    return true;
}

// 押したまま動かした。押した点から動いたときだけ幅を送り、本文の寸法を送り直す（窓の寸法が変わった
// ときと同じ道・設定には書かない）。
void EditorWindow::drag_explorer_divider(LPARAM data)
{
    const auto x = low_word_of(data);
    if (!explorer_grab_offset_.has_value() ||
        (!explorer_dragged_.has_value() && x == explorer_grab_x_))
    {
        return;
    }
    explorer_drag_point_ = data;
    const auto width = explorer_width_at(x);
    if (explorer_dragged_ == width)
    {
        return;
    }
    explorer_dragged_ = width;
    send(application::ResizeExplorer{application::ExplorerResizing::dragged, width});
    send(body_view());
}

// 離した。動かしていれば離した点の幅を送る（controller が設定へ 1
// 回書く）。境を押していなければ偽。
bool EditorWindow::release_explorer_divider(LPARAM data)
{
    if (!explorer_grab_offset_.has_value())
    {
        return false;
    }
    const bool moved = std::exchange(explorer_dragged_, std::nullopt).has_value() ||
                       low_word_of(data) != explorer_grab_x_;
    const auto width = explorer_width_at(low_word_of(data));
    // 捕まえを放すと WM_CAPTURECHANGED がここへ戻るので、先に印を消す。
    explorer_grab_offset_.reset();
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
    if (moved)
    {
        send(application::ResizeExplorer{application::ExplorerResizing::dragged, width});
        send(application::ResizeExplorer{application::ExplorerResizing::released, width});
        send(body_view());
    }
    settle_explorer_divider(data);
    return true;
}

// 離す前に捕まえを失った（別の窓へ移った・Alt+Tab）。最後に送った幅を離したのと同じに送る。
// 帯の印と境のカーソルの印も消す（点は別の窓の上かもしれないので、カーソルは置かない）。
void EditorWindow::lose_explorer_divider()
{
    if (!std::exchange(explorer_grab_offset_, std::nullopt).has_value())
    {
        return;
    }
    left_pressed_.reset();
    over_explorer_divider_ = false;
    const auto dragged = std::exchange(explorer_dragged_, std::nullopt);
    if (dragged.has_value())
    {
        send(application::ResizeExplorer{application::ExplorerResizing::released, dragged.value()});
        send(body_view());
    }
}

// ドラッグ中の Esc（Issue #1413・Windows の分割バーの慣習）。押す前の幅へ戻してドラッグを終える
// （controller はドラッグの幅を捨て、設定に書かない）。境を押していなければ偽で、Esc は鍵の道へ
// 流れる。押していればその 1 回の Esc を食べる（本文・Vim・面へ流さない）。捕まえを放すと
// WM_CAPTURECHANGED が lose_explorer_divider へ戻るので、先に印を消す。
bool EditorWindow::cancel_explorer_divider()
{
    if (!std::exchange(explorer_grab_offset_, std::nullopt).has_value())
    {
        return false;
    }
    const auto dragged = std::exchange(explorer_dragged_, std::nullopt);
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
    if (dragged.has_value())
    {
        send(application::ResizeExplorer{application::ExplorerResizing::cancelled, 0});
        send(body_view());
    }
    // 離すまで待たず、戻った境と最後の点でカーソルを決め直す（レビュー V-1421 の L-3）。
    settle_explorer_divider(explorer_drag_point_);
    return true;
}

// WM_KEYDOWN の Esc。取り消した Esc を押し続けた繰り返し（bit 30 が立つ）は、離して押し直すまで
// 食べる（レビュー V-1421 の L-1・Vim の Esc・面を閉じる・通知を消すへ流さない）。繰り返しでない
// Esc は印を消してから、境を押していれば取り消す。食べたら真。
bool EditorWindow::take_explorer_escape(LPARAM data)
{
    constexpr LPARAM repeated_key_bit = LPARAM{1} << 30;
    if ((data & repeated_key_bit) != 0 && explorer_escape_held_)
    {
        return true;
    }
    explorer_escape_held_ = cancel_explorer_divider();
    return explorer_escape_held_;
}

// 境の捕まえが終わった（離した・Esc）。押しで click_title_bar が置いた帯の印（帯の外でも
// {none}）を消す。境の離しは release_title_bar を通らないので、消さないと hover が次のクリック
// まで止まり、左右の矢印が client 全体に残る（#1380 から・#1413 で直す）。捕まえの間は
// WM_SETCURSOR が来ないので、カーソルは点で今決め直す。
void EditorWindow::settle_explorer_divider(LPARAM point)
{
    left_pressed_.reset();
    over_explorer_divider_ = explorer_divider_under(point);
    SetCursor(LoadCursorW(nullptr, over_explorer_divider_ ? IDC_SIZEWE : IDC_ARROW));
}

// 点が境の上か（Ctrl+P の面が開いている間は境を出さない）。
bool EditorWindow::explorer_divider_under(LPARAM point) const
{
    return !controller_.command_palette_active() &&
           explorer_divider_at(low_word_of(point), high_word_of(point));
}

// ドラッグの途中で面が閉じた（ToggleExplorer・`:set noexplorer` など・follow_explorer が呼ぶ）。
// ドラッグは終わりで、幅は送らない（controller もドラッグの幅を捨て、設定は覚えた値のまま・
// Issue #1380 の設計席の決め）。捕まえを放すと WM_CAPTURECHANGED が lose_explorer_divider へ戻る
// ので、先に印を消す。境のカーソルの印も消す（面が無いので境も無い）。
void EditorWindow::end_hidden_explorer_drag()
{
    over_explorer_divider_ = false;
    if (!std::exchange(explorer_grab_offset_, std::nullopt).has_value())
    {
        return;
    }
    explorer_dragged_.reset();
    if (GetCapture() == window_)
    {
        ReleaseCapture();
    }
}

// 境のダブルクリックは既定の幅（今の式）へ戻す。境の上でなければ偽。
bool EditorWindow::reset_explorer_width(LPARAM data)
{
    if (controller_.command_palette_active() ||
        !explorer_divider_at(low_word_of(data), high_word_of(data)))
    {
        return false;
    }
    send(application::ResizeExplorer{application::ExplorerResizing::reset, 0});
    send(body_view());
    return true;
}

// WM_MOUSEMOVE の点が境に載ったか・外れたか。変わったときだけカーソルを置き直す（点はメッセージの
// 値から読み、OS のカーソルの位置は読まない・ARC-007）。ドラッグの間は捕まえているので変えない。
// ほかの要素を押している間（本文・全面プレビューの選択のドラッグ・面の行・帯）も、境を横切って
// カーソルを変えない（Issue #1380 の R-3）。
void EditorWindow::hover_explorer_divider(LPARAM data)
{
    if (explorer_grab_offset_.has_value() || split_grab_.has_value() || selecting_ ||
        preview_dragging_ || explorer_pressed_ || left_pressed_.has_value() ||
        minimap_grab_.has_value())
    {
        return;
    }
    const bool over = explorer_divider_under(data);
    if (over == std::exchange(over_explorer_divider_, over))
    {
        return;
    }
    SetCursor(LoadCursorW(nullptr, over ? IDC_SIZEWE : IDC_ARROW));
}

// WM_SETCURSOR。client の上で最後の WM_MOUSEMOVE が境に載っていれば左右の矢印を保つ（ドラッグの
// 間は捕まえているので WM_SETCURSOR は来ない）。ほかは偽（DefWindowProcW が窓の class のカーソルを
// 置く）。
bool EditorWindow::explorer_divider_cursor(LPARAM data) const
{
    if (LOWORD(data) != HTCLIENT || !over_explorer_divider_)
    {
        return false;
    }
    SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
    return true;
}

bool EditorWindow::over_explorer(LPARAM data) const
{
    // WM_MOUSEWHEEL の位置は画面の座標なので、クライアントの座標に直してから見る。
    POINT point{low_word_of(data), high_word_of(data)};
    ScreenToClient(window_, &point);
    const auto panel = explorer_frame().panel;
    return panel.has_value() && core::contains(panel.value(), point.x, point.y);
}
} // namespace nenenib::ui::win32
