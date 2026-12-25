#include "EditorWindow.hpp"
#include "EditorWindowDetail.hpp"

#include "BookmarkKey.hpp"
#include "CaretMotion.hpp"
#include "ClipboardAction.hpp"
#include "ClipboardKeys.hpp"
#include "CloseCompletion.hpp"
#include "CompletionStep.hpp"
#include "EditMode.hpp"
#include "EditorIntent.hpp"
#include "EditorOperation.hpp"
#include "IndentShiftKey.hpp"
#include "KeyChord.hpp"
#include "KeyMotion.hpp"
#include "KeyVimSpecial.hpp"
#include "Milestone.hpp"
#include "NewTab.hpp"
#include "Offset.hpp"
#include "OpenCommandPalette.hpp"
#include "OperationBindings.hpp"
#include "OperationShortcut.hpp"
#include "SearchHop.hpp"
#include "SelectionAnchoring.hpp"
#include "SettleRecentTab.hpp"
#include "ShiftIndent.hpp"
#include "StepCompletion.hpp"
#include "TabCommand.hpp"
#include "TabKeyTable.hpp"
#include "TabShortcut.hpp"
#include "TabStep.hpp"
#include "ToggleBookmark.hpp"
#include "Utf16.hpp"
#include "Utf8.hpp"
#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimSearchDirection.hpp"
#include "VimSpecialKey.hpp"
#include "VimSpecialKeys.hpp"
#include "WalkRecentTab.hpp"
#include "WindowActivated.hpp"
#include "WindowDeactivated.hpp"
#include "WindowsTab.hpp"
#include "WordDeletionKey.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace nenenib::ui::win32
{
using detail::held;

namespace
{
constexpr wchar_t first_high_surrogate = 0xD800;
constexpr wchar_t first_low_surrogate = 0xDC00;
constexpr wchar_t last_low_surrogate = 0xDFFF;
constexpr wchar_t first_printable = 0x20;
constexpr wchar_t delete_character = 0x7F;

// キー → キャレットの移動は表で引く（CPP-012）。Ctrl の有無は表そのものを分けて表す。
constexpr std::array<KeyMotion, 8> plain_motions{{{VK_LEFT, core::CaretMotion::previous_character},
                                                  {VK_RIGHT, core::CaretMotion::next_character},
                                                  {VK_UP, core::CaretMotion::previous_line},
                                                  {VK_DOWN, core::CaretMotion::next_line},
                                                  {VK_HOME, core::CaretMotion::line_start},
                                                  {VK_END, core::CaretMotion::line_end},
                                                  {VK_PRIOR, core::CaretMotion::page_up},
                                                  {VK_NEXT, core::CaretMotion::page_down}}};
constexpr std::array<KeyMotion, 4> control_motions{{{VK_LEFT, core::CaretMotion::previous_word},
                                                    {VK_RIGHT, core::CaretMotion::next_word},
                                                    {VK_HOME, core::CaretMotion::document_start},
                                                    {VK_END, core::CaretMotion::document_end}}};
// Ctrl+W は Vim の窓の命令の入口（ADR 0148 の決定 7）。INSERT でも engine へ流し、engine
// が語を消す（#1040）。Ctrl+O はジャンプの戻り（#1037・D71）で、INSERT では engine が無視する。
constexpr std::array<KeyVimSpecial, 6> vim_control_specials{
    {{'D', core::VimSpecialKey::control_d},
     {'U', core::VimSpecialKey::control_u},
     {'F', core::VimSpecialKey::control_f},
     {'B', core::VimSpecialKey::control_b},
     {'W', core::VimSpecialKey::control_w},
     {'O', core::VimSpecialKey::control_o}}};
constexpr char32_t tab_character = U'\t';

// いま押されている修飾と仮想キー → 操作の鍵。Alt と組んだ鍵は写さない（ADR 0078 の決定 2）。
[[nodiscard]] std::optional<core::KeyChord> held_chord(WPARAM word)
{
    if (held(VK_MENU))
    {
        return std::nullopt;
    }
    return operation_chord(word, held(VK_CONTROL), held(VK_SHIFT));
}

[[nodiscard]] std::optional<core::CaretMotion> motion_for(std::span<const KeyMotion> table,
                                                          WPARAM key) noexcept
{
    for (const KeyMotion entry : table)
    {
        if (entry.key == key)
        {
            return entry.motion;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<core::VimSpecialKey> vim_control_special_for(WPARAM key) noexcept
{
    for (const KeyVimSpecial entry : vim_control_specials)
    {
        if (entry.key == key)
        {
            return entry.special;
        }
    }
    return std::nullopt;
}

[[nodiscard]] core::SelectionAnchoring anchoring_now() noexcept
{
    return held(VK_SHIFT) ? core::SelectionAnchoring::extend : core::SelectionAnchoring::collapse;
}

// Vim モードで Ctrl と一緒に押された鍵（ADR 0019 / ADR 0035 の決定 9）。表に無い鍵と、
// INSERT の Ctrl+V（OS の貼付）・Ctrl+A・Ctrl+X・Ctrl+E・Ctrl+Y は空を返し、呼ぶ側の通常モードの
// 表へ落ちる。Ctrl+A / Ctrl+X は NORMAL と VISUAL で数の増減（ADR 0015 の決定 14）、Ctrl+E /
// Ctrl+Y は窓を 1 行ずつ送る（ADR 0019 の追補 #1232・通常モードの Ctrl+Y のやり直しは変えない）。
[[nodiscard]] std::optional<core::VimSpecialKey> vim_control_key(WPARAM word,
                                                                 core::VimMode vim) noexcept
{
    // Ctrl+Q は Ctrl+V と同じ矩形の選択（Vim の別名・ADR 0210 の決定 3・どちらの答えでも同じ）。
    constexpr std::array<KeyVimSpecial, 6> command_keys{{{'V', core::VimSpecialKey::control_v},
                                                         {'Q', core::VimSpecialKey::control_v},
                                                         {'A', core::VimSpecialKey::control_a},
                                                         {'X', core::VimSpecialKey::control_x},
                                                         {'E', core::VimSpecialKey::control_e},
                                                         {'Y', core::VimSpecialKey::control_y}}};
    const auto special = vim_control_special_for(word);
    // Ctrl+V を矩形の鍵として送るのは、OS の貼り付けをしないモード（INSERT は OS の貼付に譲る）。
    if (special.has_value() || takes_os_clipboard_keys(core::EditMode::vim, vim))
    {
        return special;
    }
    const auto command = std::ranges::find(command_keys, word, &KeyVimSpecial::key);
    return command == command_keys.end() ? std::nullopt : std::optional{command->special};
}

// Vim の NORMAL / VISUAL で Ctrl と一緒に押された鍵のうち、engine へ制御文字のまま渡す鍵（#2191）。
// Ctrl+6 は `Ctrl-^`（Vim の文書の「多くの鍵盤では CTRL-6」）、Ctrl+G は `Ctrl-G`（ファイルの
// 1 行・#2193 の段 2）。INSERT と通常モードでは渡さない（通常モードの鍵は変えない・D82）。
constexpr std::array<std::pair<WPARAM, char32_t>, 2> vim_control_characters{{
    {'6', 0x1E},
    {'G', 0x07},
}};

[[nodiscard]] std::optional<char32_t> vim_control_character(WPARAM word, core::VimMode vim) noexcept
{
    if (takes_os_clipboard_keys(core::EditMode::vim, vim))
    {
        return std::nullopt;
    }
    for (const auto &[key, character] : vim_control_characters)
    {
        if (key == word)
        {
            return character;
        }
    }
    return std::nullopt;
}
} // namespace

// 窓が焦点を失ったとき（WM_KILLFOCUS）の片付け。
void EditorWindow::lose_focus()
{
    end_selection_drag();
    // 帯のタブのドラッグはその時点の位置で終える（ADR 0056 の 2026-12-22 の追補）。
    lose_tab_drag();
    settle_tab_walk();
    // 窓が非アクティブになったら帯の hover を外し、タブの札を消す（#1789）。マウスが戻れば
    // WM_MOUSEMOVE が載せ直す。
    hover(std::nullopt);
    // 補完の面も閉じる（ADR 0190 の決定 5）。
    close_completion_outside();
    // hover の札も消す（ADR 0190 の決定 6）。使う人の操作ではない知らせで、札が無ければ何も
    // 変えない。
    send(application::WindowDeactivated{});
    // よそで Ctrl を離すと WM_KEYUP は来ないので、ここでも残りを捨てる（#1048）。
    zoom_wheel_remainder_ = 0;
}

// ほかのアプリから Nib へアクティブが移ったとき（WM_ACTIVATEAPP の wParam が真・ADR 0202 の決定
// 3）。 使う人の操作ではない合図で、開いていて読み込み済みのエクスプローラーのフォルダを読み直すか
// （#2226 の段 1・届いていないフォルダには重ねて頼まない）と、開いているタブのファイルの外の変更を
// 確かめるかは controller が決める。WM_ACTIVATE と WM_SETFOCUS は使わない: Nib 自身の TaskDialog・
// MessageBox・ファイルの箱を閉じたときにも本窓へ届き、問いを閉じた瞬間に次の確かめが走る。
void EditorWindow::activate_window(WPARAM word)
{
    if (word != FALSE)
    {
        send(application::WindowActivated{});
    }
}

// 開いている面が先に受ける鍵と文字（受けたら真・key_message の複雑さの上限のため分けた）。
// - Vim のモードの鍵の問いの面が開いている間の鍵と文字は面へ（設定の面の上にも重なる・ADR 0210）。
// - 右クリックのメニューが開いている間の鍵と文字はメニューへ（#1051）。
// - 設定の面が開いている間の鍵と文字は面へ（本文へ通さない・#1836）。
// - 補完の面が見えている間の上下・Enter・Tab・Esc は面へ（ADR 0190 の決定 5）。ほかの鍵と文字は
//   本文へ通す。設定の面と補完の面は同時に開かない。
// - プレビューのリンクの札が出ている間の Enter・Esc・Ctrl+C は札へ（#1869 の段 L2）。ほかの鍵は
//   本文へ通し、controller がその意図の前に札を閉じる。札とほかの面は同時に開かない。
bool EditorWindow::take_face_key(UINT message, WPARAM word, LPARAM data)
{
    return take_vim_keys_key(message, word, data) || take_link_card_key(message, word, data) ||
           take_context_menu_key(message, word) || take_settings_key(message, word, data) ||
           take_completion_key(message, word);
}

LRESULT EditorWindow::key_message(UINT message, WPARAM word, LPARAM data)
{
    if (take_face_key(message, word, data))
    {
        return 0;
    }
    // 鍵の 3 通とフォーカスを失ったとき。Ctrl を離したとき・フォーカスを失ったときは、歩いて
    // いれば使った順を確定してから OS の既定処理へ渡す（ADR 0058 の決定 4）。
    switch (message)
    {
    case WM_KEYDOWN:
        // 押し続けの Esc は Zen を出る数に入れない（前の状態のビット・ADR 0208 の決定 7）。
        controller_.hold_zen_escape(word == VK_ESCAPE && (data & (LPARAM{1} << 30)) != 0);
        // 面の幅のドラッグ中の Esc は押す前の幅へ戻すだけ（Issue #1413）。ミニマップのドラッグ中の
        // Esc はドラッグを終えるだけ（ADR 0171 の決定 5 の追補）。文字を掴んでいる間の Ctrl と
        // Shift は掴みを続ける（#2186 の段 1）。
        if (take_drag_key(word, data))
        {
            return 0;
        }
        end_selection_drag();
        timing_.mark(core::Milestone::input_received);
        if (!press_bookmark_key(word, data) && !press_function_key(word, data) &&
            !press_mode_key(word, data) && !swallow_repeated_settings_key(word, data))
        {
            press_key(word);
        }
        return 0;
    case WM_CHAR:
        end_selection_drag();
        timing_.mark(core::Milestone::input_received);
        type_character(word);
        return 0;
    case WM_KEYUP:
        if (word == VK_CONTROL)
        {
            release_control();
        }
        break;
    case WM_KILLFOCUS:
        lose_focus();
        break;
    case WM_ACTIVATEAPP:
        // ほかのアプリから戻った知らせを送ってから既定処理へ渡す（#2226 の段 1・ADR 0202 の決定
        // 3）。
        activate_window(word);
        break;
    default:
        break;
    }
    return DefWindowProcW(window_, message, word, data);
}

// ドラッグ中の Esc（面の幅とミニマップ）を受けたか。
bool EditorWindow::take_drag_escape(WPARAM word, LPARAM data)
{
    return word == VK_ESCAPE &&
           (take_explorer_escape(data) || take_minimap_escape(data) || take_split_escape(data) ||
            take_text_drag_escape(data) || take_tab_drag_escape(data));
}

// ドラッグ中の鍵を受けたか（Esc と、文字を掴んでいる間の Ctrl・Shift・key_message の複雑さの上限
// のため分けた）。
bool EditorWindow::take_drag_key(WPARAM word, LPARAM data)
{
    return take_drag_escape(word, data) || (selecting_ && keeps_text_drag(word, data));
}

// Ctrl の離し（key_message の複雑さの上限のため分けた）。
void EditorWindow::release_control()
{
    // 掴んだ後の Ctrl の離しは印の種類を移動へ戻す（#2186 の段 1）。
    if (selecting_)
    {
        static_cast<void>(keeps_text_drag(VK_CONTROL, LPARAM{0}));
    }
    settle_tab_walk();
    // Ctrl を離したら字の大きさのホイールの残りを捨てる（ADR 0150 の追補・#1048）。
    zoom_wheel_remainder_ = 0;
}

// 歩いていないときは意図を送らない（Ctrl+C などのたびに描き直さない・決定 4）。
void EditorWindow::settle_tab_walk()
{
    if (controller_.tab_walking())
    {
        send(application::SettleRecentTab{});
    }
}

void EditorWindow::type_character(WPARAM word)
{
    // 面に焦点がある間の文字は面の鍵の表の文字の行（g G n N / ?）だけで、本文へ入れない（ADR 0162
    // の決定 4・#2119 の段 1）。入力行（面の `/` `?`・Ctrl+P の面）が開いていれば入力行へ入れる
    // （press_key と同じく入力行が先・type_explorer_character が偽を返す）。
    if ((held(VK_CONTROL) && !held(VK_MENU)) || type_explorer_character(word))
    {
        return;
    }
    const auto unit = static_cast<wchar_t>(word);
    if (unit >= first_high_surrogate && unit < first_low_surrogate)
    {
        pending_high_surrogate_ = unit;
        return;
    }
    const wchar_t pending = std::exchange(pending_high_surrogate_, 0);
    const bool low = unit >= first_low_surrogate && unit <= last_low_surrogate;
    // 制御文字は WM_KEYDOWN が扱う。対になっていない下位サロゲートと一緒にここで捨てる。
    if (unit < first_printable || unit == delete_character || (low && pending == 0))
    {
        return;
    }
    std::wstring wide;
    if (low)
    {
        wide.push_back(pending);
    }
    wide.push_back(unit);
    // 合成した 1 文字を UTF-8 の意図へ（CPP-014 / ADR 0009 の決定 2）。変換は core::to_utf8
    // ただ 1 本で、対にならないサロゲートはここまでに捨ててあるので空にはならない（Issue #13）。
    type_text(core::to_utf8(wide).value_or(std::string{}));
}

void EditorWindow::type_text(std::string utf8)
{
    if (controller_.command_line_active())
    {
        send(application::CommandText{std::move(utf8)});
        return;
    }
    switch (mode_)
    {
    case core::EditMode::vim:
        send(application::VimKeyPress{
            core::VimKey{core::VimCharacter{core::code_point_at(utf8, core::Offset{0})}}});
        return;
    case core::EditMode::ordinary:
        break;
    }
    send(application::InsertText{std::move(utf8)});
}

// Ctrl+Dの意味はcoreの表の1本。長押しの反復は登録を付け外ししない（D36・ADR 0063）。
bool EditorWindow::press_bookmark_key(WPARAM word, LPARAM data)
{
    if (word != 'D' || !held(VK_CONTROL) || held(VK_MENU))
    {
        return false;
    }
    const auto key =
        held(VK_SHIFT) ? core::BookmarkKey::control_shift_d : core::BookmarkKey::control_d;
    if (!core::toggles_bookmark(key, mode_))
    {
        return false;
    }
    constexpr LPARAM repeated_key_bit = LPARAM{1} << 30;
    if ((data & repeated_key_bit) == 0 && !controller_.is_composing())
    {
        send(application::ToggleBookmark{});
    }
    return true;
}

// F1 は入力行や面が開いていても効く（ADR 0078 の決定 9）。F5 の日時の挿入も同じで、入力行へ
// 入れるかは controller が決める（ADR 0175 の決定 3）。長押しの反復では送らない（ブックマークの
// 鍵と同じ守り）。変換中の守りは controller にある。F11 の全画面表示の切り替えも同じ道で、入力行・
// Ctrl+P の面・F1 の一覧・補完の面の間も効き、長押しで出入りを繰り返さない。設定の面と右クリックの
// メニューの間は F1 と同じく take_face_key が先に飲む。controller を通らないので変換中の守りは
// 掛からない（ADR 0199 の 2026-12-10 の追補の限界・#2234）。
bool EditorWindow::press_function_key(WPARAM word, LPARAM data)
{
    const auto chord = held_chord(word);
    if (!chord.has_value() || (chord.value().key != core::OperationKey::f1 &&
                               chord.value().key != core::OperationKey::f5 &&
                               chord.value().key != core::OperationKey::f11))
    {
        return false;
    }
    const auto operation = core::operation_for(chord.value(), mode_);
    if (!operation.has_value())
    {
        return false;
    }
    constexpr LPARAM repeated_key_bit = LPARAM{1} << 30;
    if ((data & repeated_key_bit) == 0)
    {
        run_operation(operation.value());
    }
    return true;
}

// 通常 / Vim の切り替えの鍵（Ctrl+Shift+Space・D61）は押した最初の 1 回だけ。長押しの反復では
// 切り替えない（ブックマークの鍵と同じ守り）。入力行が開いていれば入力行の鍵のまま（press_key）。
bool EditorWindow::press_mode_key(WPARAM word, LPARAM data)
{
    if (controller_.command_line_active())
    {
        return false;
    }
    const auto chord = held_chord(word);
    const auto operation =
        chord.has_value() ? core::operation_for(chord.value(), mode_) : std::nullopt;
    if (operation != core::EditorOperation::toggle_mode)
    {
        return false;
    }
    constexpr LPARAM repeated_key_bit = LPARAM{1} << 30;
    if ((data & repeated_key_bit) == 0)
    {
        run_operation(core::EditorOperation::toggle_mode);
    }
    return true;
}

// 面の外で Ctrl+, を押し続けたときの反復は捨てる（開いて、すぐ面の鍵が閉じて…を繰り返さない）。
bool EditorWindow::swallow_repeated_settings_key(WPARAM word, LPARAM data) const
{
    constexpr LPARAM repeated_key_bit = LPARAM{1} << 30;
    if ((data & repeated_key_bit) == 0)
    {
        return false;
    }
    const auto chord = held_chord(word);
    return chord.has_value() && core::operation_for(chord.value(), mode_) ==
                                    std::optional{core::EditorOperation::open_settings};
}

void EditorWindow::press_key(WPARAM word)
{
    if (controller_.command_line_active())
    {
        press_command_key(word);
        return;
    }
    // Vim の INSERT の補完の鍵は操作の表（Ctrl+P の一覧）より先に引く（#1845）。INSERT の字下げの
    // Ctrl+T はタブの鍵（新しいタブ）より先に引く（#2194）。面に焦点があるときの F2 も操作の鍵より
    // 先に面へ（#1014・面の鍵の表の印の 1 行）。重なる鍵を Windows の側に合わせた Vim
    // のモードの鍵は、 Vim の表が先に取る 4 つだけをここで先に引く（ADR 0210）。
    if (press_windows_key(word) || press_vim_insert_key(word) || press_tab_key(word) ||
        press_vim_completion_key(word) || press_explorer_first(word))
    {
        return;
    }
    // 操作の鍵は core の表の 1 本で引き、run_operation の 1 本で実行する（ADR 0078 の決定 13）。
    const auto chord = held_chord(word);
    const auto operation = chord.has_value() ? core::operation_for(chord.value(), mode_,
                                                                   controller_.vim_keys_in_effect())
                                             : std::nullopt;
    // 鍵の口で今は何もしない操作（対象でない言語の Ctrl+E・#2366）は表に無い鍵と同じに後ろへ流す。
    // 決めるのは controller の問いの 1 本。
    if (operation.has_value() && !keeps_block_key(operation.value()) &&
        controller_.takes_operation_key(operation.value()))
    {
        run_operation(operation.value());
        return;
    }
    // 面に焦点があれば、操作の鍵のほかは面の鍵の表だけを通す（Vim の表と `map` の表を通さない・
    // ADR 0162 の決定 4）。
    if (controller_.explorer_focused())
    {
        press_explorer_key(word);
        return;
    }
    // Ctrl+Insert / Shift+Insert / Shift+Delete は Ctrl+C / V / X と同じ規則（D82・#1395）。
    const auto clipboard = clipboard_key_for(word, held(VK_CONTROL), held(VK_SHIFT),
                                             takes_os_clipboard_keys(mode_, vim_mode_));
    if (clipboard.has_value())
    {
        send(application::ClipboardAction{clipboard.value()});
        return;
    }
    if (held(VK_CONTROL))
    {
        press_control_key(word);
        return;
    }
    switch (mode_)
    {
    case core::EditMode::vim:
        press_vim_key(word);
        return;
    case core::EditMode::ordinary:
        break;
    }
    press_plain_key(word);
}

// 重なる鍵を Windows の側に合わせた Vim のモードで、下の共通の表より前に Vim の表が取る鍵（NORMAL
// と VISUAL の Ctrl+X / V / A と、INSERT の補完の Ctrl+Y・ADR 0210 の決定 1）。効くかは core の表の
// windows_operation_for が決める。ほかの 3 つ（Ctrl+O / F / W）は共通の表の道で引く。扱ったら
// true。
bool EditorWindow::press_windows_key(WPARAM word)
{
    constexpr std::array<std::pair<WPARAM, core::OperationKey>, 4> first_keys{{
        {'X', core::OperationKey::x},
        {'V', core::OperationKey::v},
        {'A', core::OperationKey::a},
        {'Y', core::OperationKey::y},
    }};
    if (!held(VK_CONTROL) || held(VK_MENU))
    {
        return false;
    }
    const auto found =
        std::ranges::find(first_keys, word, &std::pair<WPARAM, core::OperationKey>::first);
    if (found == first_keys.end())
    {
        return false;
    }
    const auto operation = core::windows_operation_for(
        core::KeyChord{true, held(VK_SHIFT), found->second}, controller_.vim_keys_in_effect());
    if (!operation.has_value())
    {
        return false;
    }
    run_operation(operation.value());
    return true;
}

// Vim の INSERT の補完の鍵（#1845・ADR 0169 の決定 3）。どの鍵を engine へ渡すかは表の関数
// vim_completion_key が決め、何が起きるかは engine が決める。扱ったら true。
bool EditorWindow::press_vim_completion_key(WPARAM word)
{
    const bool inserting = mode_ == core::EditMode::vim && vim_mode_ == core::VimMode::insert &&
                           !controller_.explorer_focused();
    const auto key = vim_completion_key(word, held(VK_CONTROL) && !held(VK_SHIFT) && !held(VK_MENU),
                                        inserting, controller_.completion_active());
    if (!key.has_value())
    {
        return false;
    }
    send(application::VimKeyPress{core::VimKey{key.value()}});
    return true;
}

// Vim の INSERT の字下げの鍵（#2194）。どの鍵を engine へ渡すかは表の関数 vim_insert_key が決め、
// 何が起きるかは engine が決める。扱ったら true。
bool EditorWindow::press_vim_insert_key(WPARAM word)
{
    const bool inserting = mode_ == core::EditMode::vim && vim_mode_ == core::VimMode::insert &&
                           !controller_.explorer_focused();
    const auto key =
        vim_insert_key(word, held(VK_CONTROL) && !held(VK_SHIFT) && !held(VK_MENU), inserting);
    if (!key.has_value())
    {
        return false;
    }
    // 変換中は本文の字下げを動かさない（ブックマークの鍵と同じ守り・#2194 のレビュー n4）。
    if (!controller_.is_composing())
    {
        send(application::VimKeyPress{core::VimKey{key.value()}});
    }
    return true;
}

// Vim の NORMAL / VISUAL の Ctrl+Shift+V は今までどおり矩形の入口（ADR 0035 の決定 9）。表の
// paste_plain（ADR 0157 の決定 2）より先に、Vim の Ctrl の表へ流す。
bool EditorWindow::keeps_block_key(core::EditorOperation operation) const noexcept
{
    // 通常モードは takes_os_clipboard_keys が真なので、偽は Vim の NORMAL / VISUAL だけ。
    return operation == core::EditorOperation::paste_plain &&
           !takes_os_clipboard_keys(mode_, vim_mode_);
}

// タブの鍵は Vim の Ctrl の表より先に引く。扱ったら true。値なしの鍵（Vim の Ctrl+W）は false で
// 後ろの表へ流し、Vim の Ctrl の表が engine の `Ctrl-w` に写す（ADR 0148 の決定 7）。IME の変換中も
// 効く（切り替えが変換中を捨てる・ADR 0056 の決定 4・10）。
bool EditorWindow::press_tab_key(WPARAM word)
{
    if (!held(VK_CONTROL) || held(VK_MENU))
    {
        return false;
    }
    const auto key = tab_shortcut(word, held(VK_SHIFT));
    if (!key.has_value())
    {
        return false;
    }
    const auto command =
        core::tab_command_for(key.value(), mode_, controller_.vim_keys_in_effect());
    if (!command.has_value())
    {
        return false;
    }
    run_tab_command(command.value());
    return true;
}

void EditorWindow::run_tab_command(core::TabCommand command)
{
    switch (command)
    {
    case core::TabCommand::open:
        send(application::NewTab{});
        return;
    case core::TabCommand::next:
        send(application::WalkRecentTab{core::TabStep::next});
        return;
    case core::TabCommand::previous:
        send(application::WalkRecentTab{core::TabStep::previous});
        return;
    case core::TabCommand::close:
    {
        // 閉じるのはアクティブのタブ。位置は状態から読む（表示値を作らない・決定 9）。
        RECT client{};
        GetClientRect(window_, &client);
        close_tab(controller_.title_bar_input(client.right, dpi_).active);
        return;
    }
    }
    std::unreachable();
}

namespace
{
// Vim の `:` `/` `?` の行だけで効く Ctrl の鍵（c_CTRL-U / c_CTRL-W・#1550、c_CTRL-R（レジスタの
// 名前を待つ）とその後の Ctrl-A（WORD）・c_CTRL-B / c_CTRL-E（行頭・行末）・c_<C-Left>
// c_<C-Right>（空白で切る語の左右）・ #2192）。ほかの入力行と面では controller
// が何もしない（D82）。
constexpr std::array<std::pair<WPARAM, core::CommandEdit>, 8> vim_line_control_edits{{
    {'U', core::CommandEdit::erase_to_start},
    {'W', core::CommandEdit::erase_word},
    {'R', core::CommandEdit::register_paste},
    {'A', core::CommandEdit::cursor_big_word},
    {'B', core::CommandEdit::line_start},
    {'E', core::CommandEdit::line_end},
    {VK_LEFT, core::CommandEdit::word_left},
    {VK_RIGHT, core::CommandEdit::word_right},
}};
} // namespace

bool EditorWindow::press_vim_line_control_key(WPARAM word)
{
    for (const auto &[key, edit] : vim_line_control_edits)
    {
        if (key == word)
        {
            send(application::EditCommand{edit});
            return true;
        }
    }
    // c_<NL>（Ctrl-J は Enter と同じ・#1696）。ほかの入力行では何もしない（D82）。
    if (word == 'J')
    {
        if (controller_.vim_command_line_active())
        {
            send(application::SubmitCommand{});
        }
        return true;
    }
    return false;
}

void EditorWindow::press_command_control_key(WPARAM word)
{
    if (press_vim_line_control_key(word))
    {
        return;
    }
    switch (word)
    {
    case 'V':
        send(application::PasteCommand{});
        return;
    case 'C':
        send(application::CancelCommand{});
        return;
    // 面が開いていれば Ctrl+P は前の候補（ADR 0150 の決定 2）、Ctrl+Shift+P はプレビュー欄の置き方
    // を次へ（ADR 0189 の決定 3・操作の 1 本 run_operation）。Vim の `:` `/` `?` の行では Vim の
    // c_CTRL-P（接頭辞で絞らない履歴の前・D71 の「被る鍵は Vim を優先」・#2192）。ほかの入力行
    // （通常モードの「検索: 」など）では今までどおり面を開く（D82）。
    case 'P':
        press_command_control_p();
        return;
    // 面の外の Ctrl+N は Vim の c_CTRL-N（接頭辞で絞らない履歴の次・Vim の行だけ・#2192）。
    case 'N':
        send_palette_or(core::CommandEdit::complete_next,
                        application::EditCommand{core::CommandEdit::history_newer});
        return;
    case VK_HOME:
        send_palette_or(core::CommandEdit::list_first, std::nullopt);
        return;
    case VK_END:
        send_palette_or(core::CommandEdit::list_last, std::nullopt);
        return;
    // incsearch の次・前の当たり（ADR 0043 の決定 4）。検索の入力行でなければ controller が
    // 何もしない（Ex と設定一覧は今までどおり素通り）。
    case 'G':
        send(application::SearchHop{core::VimSearchDirection::forward});
        return;
    case 'T':
        send(application::SearchHop{core::VimSearchDirection::backward});
        return;
    // 通常モードの「置換後: 」の全件（ADR 0174 の決定 3・7）。ほかの入力行では controller が
    // 何もしない。
    case VK_RETURN:
        send(application::SubmitCommand{true});
        return;
    default:
        break;
    }
}

void EditorWindow::press_command_control_p()
{
    if (held(VK_SHIFT) && controller_.command_palette_active())
    {
        run_operation(core::EditorOperation::cycle_finder_preview);
        return;
    }
    if (!held(VK_SHIFT) && controller_.vim_command_line_active())
    {
        send(application::EditCommand{core::CommandEdit::history_older});
        return;
    }
    send_palette_or(core::CommandEdit::complete_previous, application::OpenCommandPalette{});
}

void EditorWindow::send_palette_or(core::CommandEdit edit,
                                   const std::optional<application::EditorIntent> &otherwise)
{
    if (controller_.command_palette_active())
    {
        send(application::EditCommand{edit});
        return;
    }
    if (otherwise.has_value())
    {
        send(otherwise.value());
    }
}

// 面だけの鍵（ADR 0150 の決定 2）。上下は前・次（回り込む）、PgUp / PgDn は 1 画面（端で止まる）。
// `:` と検索の行では素通りして下の表へ（PgUp / PgDn は何もしない）。
bool EditorWindow::press_palette_key(WPARAM word)
{
    if (!controller_.command_palette_active())
    {
        return false;
    }
    switch (word)
    {
    case VK_UP:
        send(application::EditCommand{core::CommandEdit::complete_previous});
        return true;
    case VK_DOWN:
        send(application::EditCommand{core::CommandEdit::complete_next});
        return true;
    case VK_PRIOR:
        send(application::EditCommand{core::CommandEdit::page_previous});
        return true;
    case VK_NEXT:
        send(application::EditCommand{core::CommandEdit::page_next});
        return true;
    default:
        return false;
    }
}

// 「検索: 」の F3 / Shift+F3 は Enter と同じく次・前の当たりへ（ADR 0174 の決定 6）。
// ほかの入力行（Vim の `/` を含む）では今までどおり何もしない。
bool EditorWindow::press_find_key(WPARAM word)
{
    if (word != VK_F3 || !controller_.find_line_active())
    {
        return false;
    }
    send(application::SearchHop{held(VK_SHIFT) ? core::VimSearchDirection::backward
                                               : core::VimSearchDirection::forward});
    return true;
}

// Vim の行の Shift+← / Shift+→ は c_<S-Left> c_<S-Right>（空白で切る語の左右・#2192）。ほかの
// 入力行は下の表の 1 文字のまま（D82）。
bool EditorWindow::press_vim_word_arrow(WPARAM word)
{
    if ((word != VK_LEFT && word != VK_RIGHT) || !held(VK_SHIFT) ||
        !controller_.vim_command_line_active())
    {
        return false;
    }
    send(application::EditCommand{word == VK_LEFT ? core::CommandEdit::word_left
                                                  : core::CommandEdit::word_right});
    return true;
}

void EditorWindow::press_command_key(WPARAM word)
{
    if (held(VK_CONTROL) && !held(VK_MENU))
    {
        press_command_control_key(word);
        return;
    }
    if (press_palette_key(word) || press_find_key(word) || press_vim_word_arrow(word))
    {
        return;
    }
    switch (word)
    {
    case VK_RETURN:
        send(application::SubmitCommand{});
        return;
    case VK_ESCAPE:
        send(application::CancelCommand{});
        return;
    case VK_LEFT:
        send(application::EditCommand{core::CommandEdit::left});
        return;
    case VK_RIGHT:
        send(application::EditCommand{core::CommandEdit::right});
        return;
    case VK_HOME:
        send(application::EditCommand{core::CommandEdit::home});
        return;
    case VK_END:
        send(application::EditCommand{core::CommandEdit::end});
        return;
    case VK_BACK:
        send(application::EditCommand{core::CommandEdit::backspace});
        return;
    case VK_DELETE:
        send(application::EditCommand{core::CommandEdit::erase});
        return;
    case VK_TAB:
        send(application::EditCommand{held(VK_SHIFT) ? core::CommandEdit::complete_previous
                                                     : core::CommandEdit::complete_next});
        return;
    // `:` と検索の行の上下は履歴（#725）。面の上下は上の press_palette_key が先に受ける。
    case VK_UP:
        send(application::EditCommand{core::CommandEdit::history_previous});
        return;
    case VK_DOWN:
        send(application::EditCommand{core::CommandEdit::history_next});
        return;
    default:
        break;
    }
}

// Vim モードの窓は鍵を写すだけで、何が起きるかは知らない（ARC-011 / ADR 0012 の決定 4）。
// Tab は INSERT の水平タブとして文字の鍵で渡す（WM_CHAR の 0x09 は制御文字として捨てられる）。
void EditorWindow::press_vim_key(WPARAM word)
{
    // 全面プレビューの Shift+矢印は Vim でも選択の鍵（ADR 0155 の改訂 18）。行き先は controller の
    // 入口の振り分けが決める。
    if (held(VK_SHIFT) && full_previewing())
    {
        const auto motion = motion_for(std::span<const KeyMotion>(plain_motions), word);
        if (motion.has_value())
        {
            send(application::MoveCaret{motion.value(), core::SelectionAnchoring::extend});
            return;
        }
    }
    if (word == VK_TAB)
    {
        press_vim_tab();
        return;
    }
    // 補完の面が見えている INSERT の ↑↓・PageUp / PageDown は面の行を選ぶ（#2024・map より先）。
    const auto step = vim_completion_step_for(word, held(VK_SHIFT));
    if (step.has_value() && controller_.completion_takes_arrows())
    {
        send(application::StepCompletion{step.value()});
        return;
    }
    const auto special = vim_special_for(word, held(VK_SHIFT));
    if (special)
    {
        send(application::VimKeyPress{core::VimKey{special.value()}});
    }
}

// Vim モードの Tab / Shift+Tab。Shift+Tab は自動で開いた面を確定しない（#1971）ので、先に面を閉じて
// から Tab の文字を渡す。穴埋めの途中の Shift+Tab は前の場所（#2258・取るかは controller の
// snippet_tab_took）。
void EditorWindow::press_vim_tab()
{
    if (tab_closes_completion(held(VK_SHIFT), controller_.completion_open()))
    {
        send(application::CloseCompletion{});
    }
    if (held(VK_SHIFT) && controller_.snippet_active())
    {
        send(application::ShiftIndent{tab_indent_shift(true)});
        return;
    }
    // Windows の側に合わせた NORMAL と VISUAL の Tab は行の字下げ（ADR 0210 の決定 4）。
    if (core::windows_tab_shifts(vim_mode_, controller_.vim_keys_in_effect()))
    {
        send(application::ShiftIndent{tab_indent_shift(held(VK_SHIFT))});
        return;
    }
    send(application::VimKeyPress{core::VimKey{core::VimCharacter{tab_character}}});
}

void EditorWindow::press_plain_key(WPARAM word)
{
    const auto motion = motion_for(std::span<const KeyMotion>(plain_motions), word);
    if (motion)
    {
        send(application::MoveCaret{motion.value(), anchoring_now()});
        return;
    }
    // OS の仮想キーは開いた集合なので、既定分岐を書いてよい唯一の場所（CPP-017）。
    switch (word)
    {
    case VK_BACK:
        send(application::DeleteText{core::DeleteDirection::backward, core::DeleteUnit::character});
        return;
    case VK_DELETE:
        run_operation(core::EditorOperation::delete_selection);
        return;
    case VK_RETURN:
        send(application::NewLine{});
        return;
    // Tab と Shift+Tab は字下げの鍵（#2250・VS Code に合わせる）。何をするか（Tab の 1 文字・次の
    // 字下げの位置までの空白・選んだ行を 1 段動かす）は controller が決める。
    case VK_TAB:
        send(application::ShiftIndent{tab_indent_shift(held(VK_SHIFT))});
        return;
    case VK_ESCAPE:
        // Esc は窓を閉じない。通常モードでは選択を解くだけ（Issue #7）。
        send(application::CancelSelection{});
        return;
    default:
        break;
    }
}

void EditorWindow::press_control_key(WPARAM word)
{
    if (mode_ == core::EditMode::vim)
    {
        const auto special = vim_control_key(word, vim_mode_);
        if (special.has_value())
        {
            send(application::VimKeyPress{core::VimKey{special.value()}});
            return;
        }
        const auto character = vim_control_character(word, vim_mode_);
        if (character.has_value())
        {
            send(application::VimKeyPress{core::VimKey{core::VimCharacter{character.value()}}});
            return;
        }
    }
    const auto motion = motion_for(std::span<const KeyMotion>(control_motions), word);
    if (motion)
    {
        send(application::MoveCaret{motion.value(), anchoring_now()});
        return;
    }
    switch (word)
    {
    // 表の操作（#1051）。鍵は operation_chord が写さず、ここで受けて run_operation の 1 本へ渡す
    // （Vim の Ctrl の表とエクスプローラーの焦点より後ろの順を変えない）。
    case 'A':
        run_operation(core::EditorOperation::select_all);
        return;
    case 'C':
        run_operation(core::EditorOperation::copy);
        return;
    case 'X':
        run_operation(core::EditorOperation::cut);
        return;
    case 'V':
        run_operation(core::EditorOperation::paste);
        return;
    case 'R':
        send_vim_redo();
        return;
    case VK_BACK:
    case VK_DELETE:
        send_word_deletion(word);
        return;
    default:
        break;
    }
}

// 通常モードの Ctrl+Backspace / Ctrl+Delete は語の削除（ADR 0009 の追補 #1394）。Vim のモードと
// Ctrl+Shift+Backspace / Ctrl+Shift+Delete は何もしない（word_deletion_for）。
void EditorWindow::send_word_deletion(WPARAM word)
{
    const auto direction = word_deletion_for(word, held(VK_SHIFT), mode_);
    if (direction.has_value())
    {
        send(application::DeleteText{direction.value(), core::DeleteUnit::word});
    }
}

// 鍵（Ctrl+Tab）は Ctrl を離したときに確定する。一覧から（Ctrl を押していない）は 1 歩で確定する
// （ADR 0078 の決定 10）。
void EditorWindow::walk_recent_tab(core::TabCommand command)
{
    run_tab_command(command);
    if (!held(VK_CONTROL))
    {
        send(application::SettleRecentTab{});
    }
}

// Vim のモードで何の鍵にするか（`u` と `Ctrl-R`・#2188）は controller が決める。
void EditorWindow::send_history(core::HistoryDirection direction)
{
    send(application::HistoryAction{direction});
}

void EditorWindow::send_vim_redo()
{
    switch (mode_)
    {
    case core::EditMode::ordinary:
        return;
    case core::EditMode::vim:
        break;
    }
    send(application::VimKeyPress{core::VimKey{core::VimSpecialKey::control_r}});
}
} // namespace nenenib::ui::win32
