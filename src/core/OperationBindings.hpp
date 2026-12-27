#pragma once

#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "KeyChord.hpp"
#include "OperationBinding.hpp"
#include "OperationKey.hpp"
#include "OperationModes.hpp"
#include "VimKeysChoice.hpp"
#include "VimMode.hpp"

#include <array>
#include <optional>

namespace nenenib::core
{
// 操作の割り当ての表（ADR 0078 の決定 3）。鍵 → 操作と、一覧に見せる鍵の正本はこの 1 つ。
// 上から見て最初に当たる行が勝つ。Ctrl+W は通常モードでだけ閉じる（ADR 0056 の決定 10）。
// ブックマークは通常 Ctrl+D / Vim Ctrl+Shift+D（ADR 0063）。元に戻す・やり直すの Vim の鍵は
// Ctrl+Z と Ctrl+Shift+Z だけ（`u` と `Ctrl-r` と同じ・Ctrl+Y
// は窓の送りに残す・D162・#2188）。開くの Ctrl+O は通常モードだけで、Vim では Ctrl+Shift+O（Vim の
// Ctrl-o は ジャンプの戻り・D71・ADR 0152 の追補 #1037）。通常 / Vim の切り替えは Ctrl+Shift+Space
// で両モード（D61）。Ctrl+Space（Shift なし）は通常モードだけ補完の面（ADR 0190 の決定 5）で、Vim
// では INSERT の Ctrl-@ に残すので行を置かない。
// 「Shift を見ていなかった今の振る舞いを保つ行」は Shift なしの行のすぐ後ろに置く。見せる鍵は
// そのモードで最初に当たる行なので、一覧に見える鍵は Shift なしのまま（Vim の開くは
// Ctrl+Shift+O）。
// 通常モードの Windows の標準の鍵（施主決定 D82・#1395・ADR 0009 の追補）: Ctrl+N も新しいタブ、
// Ctrl+Shift+Z はやり直す。どちらも見せる鍵は今までどおり Ctrl+T と Ctrl+Y（先の行）。
// vim_windows の 7 行は、Vim のモードで重なる鍵を Windows の側に合わせると答えた人だけの行（ADR
// 0210 の決定 1）。同じ操作の Vim の行より前に置く（見せる鍵が通常モードと同じになる）。
inline constexpr std::array<OperationBinding, 124> operation_bindings{{
    {EditorOperation::open_file, OperationModes::ordinary, KeyChord{true, false, OperationKey::o}},
    {EditorOperation::open_file, OperationModes::vim_windows,
     KeyChord{true, false, OperationKey::o}},
    // 通常モードでは Shift を見ていなかった今の振る舞いを保つ行で、Vim では開くの鍵（D71）。
    {EditorOperation::open_file, OperationModes::both, KeyChord{true, true, OperationKey::o}},
    {EditorOperation::save, OperationModes::both, KeyChord{true, false, OperationKey::s}},
    {EditorOperation::save_as, OperationModes::both, KeyChord{true, true, OperationKey::s}},
    {EditorOperation::new_tab, OperationModes::both, KeyChord{true, false, OperationKey::t}},
    // メモ帳の新しいタブ（D82）。Vim の Ctrl-n は譲らない（D71）ので通常モードだけ。
    {EditorOperation::new_tab, OperationModes::ordinary, KeyChord{true, false, OperationKey::n}},
    // 枠の操作（ADR 0148 の決定 6）。Ctrl+Shift+F4 の枠を閉じる行は Ctrl+F4 のタブを閉じる行より
    // 前に置く（鍵は Shift の有無まで照合するので当たりは変わらないが、表の上から読む人が F4 の
    // 2 行を取り違えないように）。
    {EditorOperation::split_vertical, OperationModes::both,
     KeyChord{true, false, OperationKey::backslash}},
    {EditorOperation::split_horizontal, OperationModes::both,
     KeyChord{true, true, OperationKey::backslash}},
    {EditorOperation::next_pane, OperationModes::both, KeyChord{false, false, OperationKey::f6}},
    // Shift を見ていなかった今の振る舞いを保つ行。
    {EditorOperation::next_pane, OperationModes::both, KeyChord{false, true, OperationKey::f6}},
    {EditorOperation::close_pane, OperationModes::both, KeyChord{true, true, OperationKey::f4}},
    // Markdown のプレビュー（ADR 0155 の決定 3）。
    {EditorOperation::toggle_preview, OperationModes::both, KeyChord{true, true, OperationKey::m}},
    {EditorOperation::close_tab, OperationModes::ordinary, KeyChord{true, false, OperationKey::w}},
    {EditorOperation::close_tab, OperationModes::vim_windows,
     KeyChord{true, false, OperationKey::w}},
    {EditorOperation::close_tab, OperationModes::both, KeyChord{true, false, OperationKey::f4}},
    {EditorOperation::recent_tab, OperationModes::both, KeyChord{true, false, OperationKey::tab}},
    {EditorOperation::recent_tab_back, OperationModes::both,
     KeyChord{true, true, OperationKey::tab}},
    {EditorOperation::list_files, OperationModes::both, KeyChord{true, false, OperationKey::p}},
    // Shift を見ていなかった今の振る舞いを保つ行。
    {EditorOperation::list_files, OperationModes::both, KeyChord{true, true, OperationKey::p}},
    {EditorOperation::list_operations, OperationModes::both,
     KeyChord{false, false, OperationKey::f1}},
    {EditorOperation::toggle_bookmark, OperationModes::ordinary,
     KeyChord{true, false, OperationKey::d}},
    {EditorOperation::toggle_bookmark, OperationModes::vim, KeyChord{true, true, OperationKey::d}},
    {EditorOperation::undo, OperationModes::ordinary, KeyChord{true, false, OperationKey::z}},
    {EditorOperation::redo, OperationModes::ordinary, KeyChord{true, false, OperationKey::y}},
    // Shift を見ていなかった今の振る舞いを保つ行。
    {EditorOperation::redo, OperationModes::ordinary, KeyChord{true, true, OperationKey::y}},
    // Ctrl+Shift+Z はやり直す（ブラウザの入力欄と VS Code・D82・#1395）。以前は Shift を
    // 見ていなかった元に戻すの行だった。
    {EditorOperation::redo, OperationModes::ordinary, KeyChord{true, true, OperationKey::z}},
    {EditorOperation::redo, OperationModes::vim_windows, KeyChord{true, false, OperationKey::y}},
    // Vim のモードの元に戻す・やり直す（D162 の (1)・#2188・gVim の mswin.vim）。
    {EditorOperation::undo, OperationModes::vim, KeyChord{true, false, OperationKey::z}},
    {EditorOperation::redo, OperationModes::vim, KeyChord{true, true, OperationKey::z}},
    {EditorOperation::font_larger, OperationModes::both, KeyChord{true, false, OperationKey::plus}},
    // Shift を見ていなかった今の振る舞いを保つ行。
    {EditorOperation::font_larger, OperationModes::both, KeyChord{true, true, OperationKey::plus}},
    {EditorOperation::font_smaller, OperationModes::both,
     KeyChord{true, false, OperationKey::minus}},
    // Shift を見ていなかった今の振る舞いを保つ行。
    {EditorOperation::font_smaller, OperationModes::both,
     KeyChord{true, true, OperationKey::minus}},
    {EditorOperation::font_reset, OperationModes::both, KeyChord{true, false, OperationKey::zero}},
    // Shift を見ていなかった今の振る舞いを保つ行。
    {EditorOperation::font_reset, OperationModes::both, KeyChord{true, true, OperationKey::zero}},
    {EditorOperation::toggle_mode, OperationModes::both, KeyChord{true, true, OperationKey::space}},
    // 貼り付け（ADR 0157 の決定 2・3）。Ctrl+Shift+V は文字だけ（Vim は INSERT だけで効く）。
    // 「HTML のまま貼り付け」は KeyChord に Alt が無いので鍵なしで、F1 の一覧からだけ。
    {EditorOperation::paste_plain, OperationModes::both, KeyChord{true, true, OperationKey::v}},
    {EditorOperation::paste_html, OperationModes::both, std::nullopt},
    // エクスプローラー（ADR 0162 の決定 7）。ルートのフォルダを選ぶのは Ctrl+Shift+R で両モード
    // （施主決定 2026-11-11・#1495）。Shift なしの Ctrl+R は Vim の redo とレジスタの挿入に残す。
    {EditorOperation::toggle_explorer, OperationModes::both, KeyChord{true, true, OperationKey::e}},
    {EditorOperation::choose_explorer_root, OperationModes::both,
     KeyChord{true, true, OperationKey::r}},
    // 日時の挿入（ADR 0175 の決定 3）。Vim の NORMAL / VISUAL では controller が知らせだけを出す。
    {EditorOperation::insert_date_time, OperationModes::both,
     KeyChord{false, false, OperationKey::f5}},
    // 保存の形を選ぶ（ADR 0010 の追補 #1049 の決定 2 の (c)）。鍵なしで F1 の一覧から。
    {EditorOperation::choose_encoding, OperationModes::both, std::nullopt},
    {EditorOperation::choose_line_ending, OperationModes::both, std::nullopt},
    // 検索・置換・行へ移動（ADR 0174 の決定 1・2）。鍵は通常モードだけ（Vim の
    // Ctrl+F は半画面送り・Ctrl+H は <BS>・Ctrl+G は Vim のまま・D71）。Vim は鍵の
    // 無い行で F1 の一覧に載り、選ぶと `/` と `:` の入力行（`find_next` /
    // `find_previous` は `n` / `N` と同じ 1 本）。
    {EditorOperation::find, OperationModes::ordinary, KeyChord{true, false, OperationKey::f}},
    {EditorOperation::find, OperationModes::vim_windows, KeyChord{true, false, OperationKey::f}},
    {EditorOperation::find, OperationModes::vim, std::nullopt},
    {EditorOperation::find_next, OperationModes::ordinary,
     KeyChord{false, false, OperationKey::f3}},
    {EditorOperation::find_next, OperationModes::vim, std::nullopt},
    {EditorOperation::find_previous, OperationModes::ordinary,
     KeyChord{false, true, OperationKey::f3}},
    {EditorOperation::find_previous, OperationModes::vim, std::nullopt},
    {EditorOperation::replace, OperationModes::ordinary, KeyChord{true, false, OperationKey::h}},
    {EditorOperation::replace, OperationModes::vim, std::nullopt},
    {EditorOperation::go_to_line, OperationModes::ordinary, KeyChord{true, false, OperationKey::g}},
    {EditorOperation::go_to_line, OperationModes::vim, std::nullopt},
    // 全面の Markdown プレビュー（ADR 0155 の改訂 16）。鍵なしで F1 の一覧から。
    {EditorOperation::preview_full, OperationModes::both, std::nullopt},
    // 印刷（ADR 0177 の決定 1）。鍵は無く F1 の一覧から（Ctrl+P は面の鍵・D71 の代替）。
    {EditorOperation::print, OperationModes::both, std::nullopt},
    // エクスプローラーへの登録（ADR 0178 の決定 3）。鍵なしで F1 の一覧から。
    {EditorOperation::register_shell, OperationModes::both, std::nullopt},
    {EditorOperation::unregister_shell, OperationModes::both, std::nullopt},
    // 表示言語を選ぶ（ADR 0123 の追補 2026-11-13 の決定 8）。鍵なしで F1 の一覧から。
    {EditorOperation::choose_language, OperationModes::both, std::nullopt},
    // バージョン情報（施主決定 D90）。鍵なしで F1 の一覧と Vim の `:version` から。
    {EditorOperation::show_version, OperationModes::both, std::nullopt},
    // プロジェクトの全文検索（ADR 0167 の決定 1）。Ctrl+Shift+F で両モード。Shift なしの Ctrl+F
    // は通常モードの検索の行のまま（Vim の Ctrl-f は半画面送りに残す）。
    {EditorOperation::search_project, OperationModes::both, KeyChord{true, true, OperationKey::f}},
    // 切り取り・コピー・貼り付け・削除・すべて選択（ADR 0078 の追補 #1051）。鍵は通常モードの行
    // だけで、ui は鍵を写さず今の道のまま受ける（行は一覧とメニューの鍵の表示）。Vim は鍵の無い行で
    // 一覧とメニューに載る（メニューの鍵の表示は operation_texts の vim_hint）。
    {EditorOperation::cut, OperationModes::ordinary, KeyChord{true, false, OperationKey::x}},
    {EditorOperation::cut, OperationModes::vim_windows, KeyChord{true, false, OperationKey::x}},
    {EditorOperation::cut, OperationModes::vim, std::nullopt},
    {EditorOperation::copy, OperationModes::ordinary, KeyChord{true, false, OperationKey::c}},
    {EditorOperation::copy, OperationModes::vim, std::nullopt},
    {EditorOperation::paste, OperationModes::ordinary, KeyChord{true, false, OperationKey::v}},
    {EditorOperation::paste, OperationModes::vim_windows, KeyChord{true, false, OperationKey::v}},
    {EditorOperation::paste, OperationModes::vim, std::nullopt},
    {EditorOperation::delete_selection, OperationModes::ordinary,
     KeyChord{false, false, OperationKey::delete_key}},
    {EditorOperation::delete_selection, OperationModes::vim, std::nullopt},
    {EditorOperation::select_all, OperationModes::ordinary, KeyChord{true, false, OperationKey::a}},
    {EditorOperation::select_all, OperationModes::vim_windows,
     KeyChord{true, false, OperationKey::a}},
    {EditorOperation::select_all, OperationModes::vim, std::nullopt},
    // プレビュー欄の置き方を次へ（ADR 0189 の決定 3）。面が開いている間の Ctrl+Shift+P は ui の
    // 入力行の鍵（面が閉じているときの Ctrl+Shift+P は上の list_files
    // の行）なので、表の行は鍵なしで F1 の一覧から。
    {EditorOperation::cycle_finder_preview, OperationModes::both, std::nullopt},
    // 補完の面（ADR 0190 の決定 5）。通常モードだけ（Vim の INSERT の Ctrl-@ に譲る）。
    {EditorOperation::complete, OperationModes::ordinary,
     KeyChord{true, false, OperationKey::space}},
    // 2 つ目の鍵 Ctrl+I（施主決定 D104・IME が Ctrl+Space を取る環境の逃げ道・VS Code と同じ
    // 鍵）。一覧と案内に出る鍵は上の行の Ctrl+Space のまま。Vim には置かない。
    {EditorOperation::complete, OperationModes::ordinary, KeyChord{true, false, OperationKey::i}},
    // 定義へ移動（ADR 0190 の決定 8）。F12 で両モード（Visual Studio・VS Code
    // と同じ）。情報を表示は 鍵なしで F1 の一覧から（鍵は試用の後に決める）。
    {EditorOperation::go_to_definition, OperationModes::both,
     KeyChord{false, false, OperationKey::f12}},
    {EditorOperation::show_information, OperationModes::both, std::nullopt},
    // 設定の面を開く（施主決定 D102・#1836）。Ctrl+, で両モード。
    {EditorOperation::open_settings, OperationModes::both,
     KeyChord{true, false, OperationKey::comma}},
    // タブの右クリックのメニューの 5 つ（ADR 0078 の追補 #1790）。鍵なしで両方のモードの F1 の
    // 一覧から（アクティブなタブに効く）。
    {EditorOperation::reveal_in_explorer, OperationModes::both, std::nullopt},
    {EditorOperation::copy_path, OperationModes::both, std::nullopt},
    {EditorOperation::copy_file_name, OperationModes::both, std::nullopt},
    {EditorOperation::close_other_tabs, OperationModes::both, std::nullopt},
    {EditorOperation::close_right_tabs, OperationModes::both, std::nullopt},
    // 診断の 4 つ（#1939）。F8 / Shift+F8 は両モード（VS Code と Visual Studio の「次の問題へ」・
    // Vim の NORMAL は `]d` `[d` も同じ跳び）。表示と一覧は鍵なしで F1 の一覧から。
    {EditorOperation::next_diagnostic, OperationModes::both,
     KeyChord{false, false, OperationKey::f8}},
    {EditorOperation::previous_diagnostic, OperationModes::both,
     KeyChord{false, true, OperationKey::f8}},
    {EditorOperation::show_diagnostic, OperationModes::both, std::nullopt},
    {EditorOperation::list_diagnostics, OperationModes::both, std::nullopt},
    // 枠の大きさの 3 つ（ADR 0148 の 2026-11-22 の追補）。鍵なしで両方のモードの F1 の一覧から。
    {EditorOperation::widen_pane, OperationModes::both, std::nullopt},
    {EditorOperation::narrow_pane, OperationModes::both, std::nullopt},
    {EditorOperation::even_panes, OperationModes::both, std::nullopt},
    {EditorOperation::open_language_server_log, OperationModes::both, std::nullopt},
    // 参照の一覧（#1947・ADR 0191 の決定 4）。Shift+F12 で両モード（VS Code と同じ）。
    {EditorOperation::list_references, OperationModes::both,
     KeyChord{false, true, OperationKey::f12}},
    // 記号の一覧（#1955・ADR 0191 の決定 5）。鍵なし。
    {EditorOperation::list_symbols, OperationModes::both, std::nullopt},
    // 引数の情報を表示（#1959・ADR 0191 の決定 6）。鍵なし。
    {EditorOperation::show_signature_help, OperationModes::both, std::nullopt},
    // 文書を整形・選択範囲を整形（#1993・ADR 0191 の決定 7）。鍵なし。
    {EditorOperation::format_document, OperationModes::both, std::nullopt},
    {EditorOperation::format_selection, OperationModes::both, std::nullopt},
    // 名前を変更（#2004・ADR 0194 の決定 7）。F2 で両モード（VS Code と同じ・hide に決めてほしい
    // こと 5 の仮の決め）。
    {EditorOperation::rename_symbol, OperationModes::both,
     KeyChord{false, false, OperationKey::f2}},
    // クイックフィックス（#2005・ADR 0194 の決定 8）。Ctrl+. で両モード（VS Code と同じ・hide に
    // 決めてほしいこと 5 の仮の決め）。
    {EditorOperation::quick_fix, OperationModes::both, KeyChord{true, false, OperationKey::period}},
    // 今のフォルダのブックマーク（#1978 の段 R1・ADR 0198 の決定 3）。鍵なし。
    {EditorOperation::toggle_root_bookmark, OperationModes::both, std::nullopt},
    // Emmet の省略記法を展開（#2138・ADR 0201 の決定 6）。通常モードは Ctrl+E（D133 の (1)・#2366）
    // で、鍵で広げる言語でスイッチ emmet がオンのときだけ広げる（ほかは何もしない・controller の
    // accept(ExpandAbbreviation) の 1 か所）。Vim の Ctrl+E は画面の送りのまま。
    // INSERT だけは、重なるキーを Windows の側に合わせた人の展開のキー（D189・#2507・ADR 0210
    // の追補）。
    {EditorOperation::expand_abbreviation, OperationModes::ordinary,
     KeyChord{true, false, OperationKey::e}},
    {EditorOperation::expand_abbreviation, OperationModes::vim_windows_insert,
     KeyChord{true, false, OperationKey::e}},
    {EditorOperation::expand_abbreviation, OperationModes::both, std::nullopt},
    // 窓の位置と大きさを覚える（#2108・ADR 0199 の決定 10）。鍵なし。
    {EditorOperation::toggle_restore_window, OperationModes::both, std::nullopt},
    // 読み直す（#2166・ADR 0202 の決定 8）。鍵なし。
    {EditorOperation::reload_document, OperationModes::both, std::nullopt},
    // エクスプローラーを読み直す（#2226 の段 1）。F5 は日時の挿入の行が持つので鍵なし。
    {EditorOperation::refresh_explorer, OperationModes::both, std::nullopt},
    // エクスプローラーのファイル操作（#1014・ADR 0204 の決定
    // 4）。鍵は面の表（窓）が持つので鍵なし。
    {EditorOperation::explorer_open, OperationModes::both, std::nullopt},
    {EditorOperation::explorer_new_file, OperationModes::both, std::nullopt},
    {EditorOperation::explorer_new_folder, OperationModes::both, std::nullopt},
    {EditorOperation::explorer_rename, OperationModes::both, std::nullopt},
    {EditorOperation::explorer_trash, OperationModes::both, std::nullopt},
    // 行コメントの切り替え（#2150・ADR 0165 の追補 A4）。通常モードの Ctrl+/（VS Code
    // と同じ）だけで、 Vim の行は置かない（Vim は
    // `gc`）。鍵が届かない配列では、この行の鍵を替える。
    {EditorOperation::toggle_comment, OperationModes::ordinary,
     KeyChord{true, false, OperationKey::slash}},
    // 全画面表示の切り替え（#2234・ADR 0199 の 2026-12-10 の追補）。修飾なしの F11 で両モード。
    {EditorOperation::toggle_fullscreen, OperationModes::both,
     KeyChord{false, false, OperationKey::f11}},
    // 字下げを空白にする・Tab にする（#2231）。鍵なし。
    {EditorOperation::indent_to_spaces, OperationModes::both, std::nullopt},
    {EditorOperation::indent_to_tabs, OperationModes::both, std::nullopt},
    // スニペットのフォルダを開く・読み直す（#2264・ADR 0205）。鍵なし。
    {EditorOperation::open_snippet_folder, OperationModes::both, std::nullopt},
    {EditorOperation::reload_snippets, OperationModes::both, std::nullopt},
    // 外の変更を確かめる（#2327・ADR 0202 の決定 8）。鍵なし。
    {EditorOperation::check_outside_changes, OperationModes::both, std::nullopt},
    // すべて保存（#2202・D160 の 4）。鍵なし。
    {EditorOperation::save_all, OperationModes::both, std::nullopt},
    // Zen の切り替え（#2322・ADR 0208）。鍵なし。
    {EditorOperation::toggle_zen, OperationModes::both, std::nullopt},
    // カスタマイズを開く（#2443・ADR 0206）。鍵なし。
    {EditorOperation::open_customization, OperationModes::both, std::nullopt},
    // Emmet で包む（#2473・ADR 0201）。鍵なし。
    {EditorOperation::wrap_abbreviation, OperationModes::both, std::nullopt},
}};

// 鍵とモード → 操作。表を上から見て、鍵が同じでモードに効く最初の行。値なしは「割り当てが無い」。
// keys は重なるキーの答え（ADR 0210）。省くと今までの Vim の側なので、製品のキーの道は必ず渡す。vim
// は Vim のモードの中のモードで、INSERT だけの行（vim_windows_insert）を引く所が渡す。
[[nodiscard]] std::optional<EditorOperation> operation_for(KeyChord chord, EditMode mode,
                                                           VimKeysChoice keys = VimKeysChoice::vim,
                                                           VimMode vim = VimMode::normal) noexcept;

// 操作とモード → 一覧に見せる鍵。その操作の、モードに効く最初の行の鍵。鍵の無い行なら値なし。
[[nodiscard]] std::optional<KeyChord> shown_chord(EditorOperation operation, EditMode mode,
                                                  VimKeysChoice keys = VimKeysChoice::vim,
                                                  VimMode vim = VimMode::normal) noexcept;

// Windows の側に合わせた Vim のモードだけの行（vim_windows）を引く 2 本（ADR 0210 の決定
// 1）。答えが Windows の側でなければ必ず値なし。windows_operation_for は、Vim の Ctrl の鍵の表と
// INSERT の補完の 鍵より先に引く所が使う。windows_chord は、メニューと F1 の一覧が Vim
// の鍵の列の代わりに見せる鍵。
[[nodiscard]] std::optional<EditorOperation> windows_operation_for(KeyChord chord,
                                                                   VimKeysChoice keys) noexcept;
[[nodiscard]] std::optional<KeyChord> windows_chord(EditorOperation operation,
                                                    VimKeysChoice keys) noexcept;

// 操作がそのモードで使えるか（モードに効く行が 1 つでもあるか）。
[[nodiscard]] bool operation_available(EditorOperation operation, EditMode mode) noexcept;
} // namespace nenenib::core
