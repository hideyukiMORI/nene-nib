// Issue #303 / ADR 0078。操作の割り当ての表・文字の表・鍵の表示名だけを測る。時計・ファイル・乱数を
// 使わない。
#include "CommandChoice.hpp"
#include "CommandChoiceKind.hpp"
#include "ContextMenuMode.hpp"
#include "DisplayLanguage.hpp"
#include "Distribution.hpp"
#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "KeyChord.hpp"
#include "OperationBindings.hpp"
#include "OperationKey.hpp"
#include "OperationModes.hpp"
#include "OperationReadings.hpp"
#include "OperationTexts.hpp"
#include "PaletteMode.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "UiTexts.hpp"
#include "VimKeysChoice.hpp"
#include "VimMode.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
using nenenib::core::EditMode;
using nenenib::core::EditorOperation;
using nenenib::core::KeyChord;
using nenenib::core::OperationKey;
using Operation = std::optional<EditorOperation>;

constexpr KeyChord ctrl(OperationKey key)
{
    return KeyChord{true, false, key};
}

constexpr KeyChord ctrl_shift(OperationKey key)
{
    return KeyChord{true, true, key};
}

// 鍵 → 通常モードの操作・Vim の操作。表の全行の鍵と、表に無い鍵の組み合わせ。
using ChordRow = std::tuple<KeyChord, Operation, Operation>;
constexpr std::array<ChordRow, 74> chord_rows{{
    // Vim の Ctrl+O はジャンプの戻り（D71・#1037）。Vim の開くは Ctrl+Shift+O。
    {ctrl(OperationKey::o), EditorOperation::open_file, std::nullopt},
    {ctrl(OperationKey::s), EditorOperation::save, EditorOperation::save},
    {ctrl_shift(OperationKey::s), EditorOperation::save_as, EditorOperation::save_as},
    {ctrl(OperationKey::t), EditorOperation::new_tab, EditorOperation::new_tab},
    {ctrl(OperationKey::w), EditorOperation::close_tab, std::nullopt},
    {ctrl(OperationKey::f4), EditorOperation::close_tab, EditorOperation::close_tab},
    {ctrl(OperationKey::tab), EditorOperation::recent_tab, EditorOperation::recent_tab},
    {ctrl_shift(OperationKey::tab), EditorOperation::recent_tab_back,
     EditorOperation::recent_tab_back},
    {ctrl(OperationKey::p), EditorOperation::list_files, EditorOperation::list_files},
    {KeyChord{false, false, OperationKey::f1}, EditorOperation::list_operations,
     EditorOperation::list_operations},
    {ctrl(OperationKey::d), EditorOperation::toggle_bookmark, std::nullopt},
    {ctrl_shift(OperationKey::d), std::nullopt, EditorOperation::toggle_bookmark},
    // Vim の Ctrl+Z は `u`（D162 の (1)・#2188）。Ctrl+Y は Vim の窓の送りのまま（表の外）。
    {ctrl(OperationKey::z), EditorOperation::undo, EditorOperation::undo},
    {ctrl(OperationKey::y), EditorOperation::redo, std::nullopt},
    {ctrl(OperationKey::plus), EditorOperation::font_larger, EditorOperation::font_larger},
    {ctrl(OperationKey::minus), EditorOperation::font_smaller, EditorOperation::font_smaller},
    {ctrl(OperationKey::zero), EditorOperation::font_reset, EditorOperation::font_reset},
    {ctrl_shift(OperationKey::space), EditorOperation::toggle_mode, EditorOperation::toggle_mode},
    // Ctrl+Space（Shift なし）は通常モードだけ補完の面（ADR 0190 の決定 5）。Vim では INSERT の
    // Ctrl-@ に残すので割り当てない（D61）。
    {ctrl(OperationKey::space), EditorOperation::complete, std::nullopt},
    // 補完の 2 つ目の鍵 Ctrl+I（施主決定 D104）。通常モードだけで、Vim と Ctrl+Shift+I は
    // 値なし。
    {ctrl(OperationKey::i), EditorOperation::complete, std::nullopt},
    {ctrl_shift(OperationKey::i), std::nullopt, std::nullopt},
    // Shift を見ていなかった今の振る舞いを保つ行（Vim の Ctrl+Shift+Y は値なし）。
    {ctrl_shift(OperationKey::o), EditorOperation::open_file, EditorOperation::open_file},
    {ctrl_shift(OperationKey::p), EditorOperation::list_files, EditorOperation::list_files},
    // Ctrl+Shift+Z はやり直す（D82・#1395）。Vim でも `Ctrl-R` と同じ（D162 の (1)・#2188）。
    {ctrl_shift(OperationKey::z), EditorOperation::redo, EditorOperation::redo},
    {ctrl_shift(OperationKey::y), EditorOperation::redo, std::nullopt},
    {ctrl_shift(OperationKey::plus), EditorOperation::font_larger, EditorOperation::font_larger},
    {ctrl_shift(OperationKey::minus), EditorOperation::font_smaller, EditorOperation::font_smaller},
    {ctrl_shift(OperationKey::zero), EditorOperation::font_reset, EditorOperation::font_reset},
    {KeyChord{false, false, OperationKey::o}, std::nullopt, std::nullopt},
    {ctrl(OperationKey::f1), std::nullopt, std::nullopt},
    {ctrl_shift(OperationKey::w), std::nullopt, std::nullopt},
    {ctrl_shift(OperationKey::t), std::nullopt, std::nullopt},
    // 枠の操作（ADR 0148 の決定 6）。Ctrl+Shift+F4 は枠を閉じ、Ctrl+F4 はタブを閉じたまま。
    {ctrl(OperationKey::backslash), EditorOperation::split_vertical,
     EditorOperation::split_vertical},
    {ctrl_shift(OperationKey::backslash), EditorOperation::split_horizontal,
     EditorOperation::split_horizontal},
    {KeyChord{false, false, OperationKey::f6}, EditorOperation::next_pane,
     EditorOperation::next_pane},
    {KeyChord{false, true, OperationKey::f6}, EditorOperation::next_pane,
     EditorOperation::next_pane},
    {ctrl_shift(OperationKey::f4), EditorOperation::close_pane, EditorOperation::close_pane},
    {ctrl(OperationKey::f6), std::nullopt, std::nullopt},
    {KeyChord{false, false, OperationKey::backslash}, std::nullopt, std::nullopt},
    // Markdown のプレビュー（ADR 0155 の決定 3）。Ctrl+M（Shift なし）は割り当てない。
    {ctrl_shift(OperationKey::m), EditorOperation::toggle_preview, EditorOperation::toggle_preview},
    {ctrl(OperationKey::m), std::nullopt, std::nullopt},
    // 文字だけの貼り付け（ADR 0157 の決定 2）。Ctrl+V（Shift なし）は表の外（ui の貼り付けの道）。
    {ctrl_shift(OperationKey::v), EditorOperation::paste_plain, EditorOperation::paste_plain},
    // Shift なしの Ctrl+V は通常モードの貼り付け（#1051・ui は写さず今の道で受ける）。
    {ctrl(OperationKey::v), EditorOperation::paste, std::nullopt},
    // エクスプローラー（ADR 0162 の決定 7）。Ctrl+E（Shift なし）は通常モードだけ Emmet の展開
    // （#2366）で、Vim は画面の送りのまま。
    {ctrl_shift(OperationKey::e), EditorOperation::toggle_explorer,
     EditorOperation::toggle_explorer},
    {ctrl(OperationKey::e), EditorOperation::expand_abbreviation, std::nullopt},
    // 日時の挿入（ADR 0175 の決定 3）。修飾なしの F5 だけ・両モード。
    {KeyChord{false, false, OperationKey::f5}, EditorOperation::insert_date_time,
     EditorOperation::insert_date_time},
    {KeyChord{false, true, OperationKey::f5}, std::nullopt, std::nullopt},
    {ctrl(OperationKey::f5), std::nullopt, std::nullopt},
    // 検索・置換・行へ移動（ADR 0174 の決定 1）。鍵は通常モードだけで、Vim の
    // Ctrl+F / H / G と F3 は表の外（Vim の鍵のまま・D71）。
    {ctrl(OperationKey::f), EditorOperation::find, std::nullopt},
    {KeyChord{false, false, OperationKey::f3}, EditorOperation::find_next, std::nullopt},
    {KeyChord{false, true, OperationKey::f3}, EditorOperation::find_previous, std::nullopt},
    {ctrl(OperationKey::h), EditorOperation::replace, std::nullopt},
    {ctrl(OperationKey::g), EditorOperation::go_to_line, std::nullopt},
    // プロジェクトの全文検索 Ctrl+Shift+F は両モード（ADR 0167 の決定 1）。
    {ctrl_shift(OperationKey::f), EditorOperation::search_project, EditorOperation::search_project},
    {ctrl_shift(OperationKey::g), std::nullopt, std::nullopt},
    {ctrl(OperationKey::f3), std::nullopt, std::nullopt},
    // 定義へ移動の F12 は両モード（ADR 0190 の決定 8）。Shift+F12 は参照の一覧（#1947）。Ctrl
    // つきは
    // 値なし。
    {KeyChord{false, false, OperationKey::f12}, EditorOperation::go_to_definition,
     EditorOperation::go_to_definition},
    {KeyChord{false, true, OperationKey::f12}, EditorOperation::list_references,
     EditorOperation::list_references},
    {ctrl(OperationKey::f12), std::nullopt, std::nullopt},
    // 名前を変更の F2 は両モード（#2004・ADR 0194 の決定 7）。
    {KeyChord{false, false, OperationKey::f2}, EditorOperation::rename_symbol,
     EditorOperation::rename_symbol},
    // クイックフィックスの Ctrl+. は両モード（#2005・ADR 0194 の決定 8）。
    {ctrl(OperationKey::period), EditorOperation::quick_fix, EditorOperation::quick_fix},
    // メモ帳の新しいタブ Ctrl+N（D82・#1395）。通常モードだけで、Vim と Ctrl+Shift+N は値なし。
    {ctrl(OperationKey::n), EditorOperation::new_tab, std::nullopt},
    {ctrl_shift(OperationKey::n), std::nullopt, std::nullopt},
    // ルートのフォルダを選ぶ Ctrl+Shift+R（#1495）。Ctrl+R（Shift なし）は Vim の redo とレジスタの
    // 挿入に残すので割り当てない。
    {ctrl_shift(OperationKey::r), EditorOperation::choose_explorer_root,
     EditorOperation::choose_explorer_root},
    {ctrl(OperationKey::r), std::nullopt, std::nullopt},
    // 切り取り・コピー・削除・すべて選択（#1051）。通常モードだけで、Vim は鍵の無い行。
    {ctrl(OperationKey::x), EditorOperation::cut, std::nullopt},
    {ctrl(OperationKey::c), EditorOperation::copy, std::nullopt},
    {KeyChord{false, false, OperationKey::delete_key}, EditorOperation::delete_selection,
     std::nullopt},
    {ctrl(OperationKey::a), EditorOperation::select_all, std::nullopt},
    // 行コメントの切り替え Ctrl+/（#2150・ADR 0165 の追補 A4）。通常モードだけで、Vim と
    // Ctrl+Shift+/ は値なし。
    {ctrl(OperationKey::slash), EditorOperation::toggle_comment, std::nullopt},
    {ctrl_shift(OperationKey::slash), std::nullopt, std::nullopt},
    // 全画面表示の切り替えの F11 は両モード（#2234・ADR 0199 の 2026-12-10 の追補）。Shift と Ctrl
    // つきは値なし。
    {KeyChord{false, false, OperationKey::f11}, EditorOperation::toggle_fullscreen,
     EditorOperation::toggle_fullscreen},
    {KeyChord{false, true, OperationKey::f11}, std::nullopt, std::nullopt},
    {ctrl(OperationKey::f11), std::nullopt, std::nullopt},
}};

// 操作 → 通常モードで見せる鍵・Vim で見せる鍵（空は鍵なし）・通常で使えるか・Vim で使えるか。
// EditorOperation の順。
using ShownRow = std::tuple<EditorOperation, std::string_view, std::string_view, bool, bool>;
constexpr std::array<ShownRow, 91> shown_rows{{
    {EditorOperation::open_file, "Ctrl+O", "Ctrl+Shift+O", true, true},
    {EditorOperation::save, "Ctrl+S", "Ctrl+S", true, true},
    {EditorOperation::save_as, "Ctrl+Shift+S", "Ctrl+Shift+S", true, true},
    {EditorOperation::new_tab, "Ctrl+T", "Ctrl+T", true, true},
    {EditorOperation::close_tab, "Ctrl+W", "Ctrl+F4", true, true},
    {EditorOperation::recent_tab, "Ctrl+Tab", "Ctrl+Tab", true, true},
    {EditorOperation::recent_tab_back, "Ctrl+Shift+Tab", "Ctrl+Shift+Tab", true, true},
    {EditorOperation::list_files, "Ctrl+P", "Ctrl+P", true, true},
    {EditorOperation::list_operations, "F1", "F1", true, true},
    {EditorOperation::toggle_bookmark, "Ctrl+D", "Ctrl+Shift+D", true, true},
    {EditorOperation::undo, "Ctrl+Z", "Ctrl+Z", true, true},
    {EditorOperation::redo, "Ctrl+Y", "Ctrl+Shift+Z", true, true},
    {EditorOperation::font_larger, "Ctrl++", "Ctrl++", true, true},
    {EditorOperation::font_smaller, "Ctrl+-", "Ctrl+-", true, true},
    {EditorOperation::font_reset, "Ctrl+0", "Ctrl+0", true, true},
    {EditorOperation::toggle_mode, "Ctrl+Shift+Space", "Ctrl+Shift+Space", true, true},
    {EditorOperation::split_vertical, "Ctrl+\\", "Ctrl+\\", true, true},
    {EditorOperation::split_horizontal, "Ctrl+Shift+\\", "Ctrl+Shift+\\", true, true},
    {EditorOperation::next_pane, "F6", "F6", true, true},
    {EditorOperation::close_pane, "Ctrl+Shift+F4", "Ctrl+Shift+F4", true, true},
    {EditorOperation::toggle_preview, "Ctrl+Shift+M", "Ctrl+Shift+M", true, true},
    {EditorOperation::paste_plain, "Ctrl+Shift+V", "Ctrl+Shift+V", true, true},
    // 鍵なし（KeyChord に Alt が無い・ADR 0157 の決定 3）。一覧からだけ。
    {EditorOperation::paste_html, "", "", true, true},
    {EditorOperation::toggle_explorer, "Ctrl+Shift+E", "Ctrl+Shift+E", true, true},
    // 鍵なし。F1 の一覧からだけ（ADR 0162 の決定 7）。
    {EditorOperation::choose_explorer_root, "Ctrl+Shift+R", "Ctrl+Shift+R", true, true},
    // F5 の日時の挿入（ADR 0175 の決定 3）。
    {EditorOperation::insert_date_time, "F5", "F5", true, true},
    // 鍵なし。F1 の一覧からだけ（ADR 0010 の追補 #1049 の決定 2 の (c)）。
    {EditorOperation::choose_encoding, "", "", true, true},
    {EditorOperation::choose_line_ending, "", "", true, true},
    // 鍵は通常モードだけ。Vim は鍵の無い行で一覧に載る（ADR 0174 の決定 1・2）。
    {EditorOperation::find, "Ctrl+F", "", true, true},
    {EditorOperation::find_next, "F3", "", true, true},
    {EditorOperation::find_previous, "Shift+F3", "", true, true},
    {EditorOperation::replace, "Ctrl+H", "", true, true},
    {EditorOperation::go_to_line, "Ctrl+G", "", true, true},
    // 鍵なし。F1 の一覧からだけ（ADR 0155 の改訂 16）。
    {EditorOperation::preview_full, "", "", true, true},
    // 鍵なし。F1 の一覧と Vim の `:hardcopy` から（ADR 0177 の決定 1）。
    {EditorOperation::print, "", "", true, true},
    // 鍵なし。F1 の一覧からだけ（ADR 0178 の決定 3）。
    {EditorOperation::register_shell, "", "", true, true},
    {EditorOperation::unregister_shell, "", "", true, true},
    // 鍵なし。F1 の一覧からだけ（ADR 0123 の追補 2026-11-13 の決定 8）。
    {EditorOperation::choose_language, "", "", true, true},
    // 鍵なし。F1 の一覧と Vim の `:version` から（施主決定 D90）。
    {EditorOperation::show_version, "", "", true, true},
    // 両モードの Ctrl+Shift+F・F1 の一覧と Vim の `:grep` から（ADR 0167 の決定 1）。
    {EditorOperation::search_project, "Ctrl+Shift+F", "Ctrl+Shift+F", true, true},
    // 鍵は通常モードだけ。Vim は鍵の無い行で一覧とメニューに載る（ADR 0078 の追補 #1051）。
    {EditorOperation::cut, "Ctrl+X", "", true, true},
    {EditorOperation::copy, "Ctrl+C", "", true, true},
    {EditorOperation::paste, "Ctrl+V", "", true, true},
    {EditorOperation::delete_selection, "Delete", "", true, true},
    {EditorOperation::select_all, "Ctrl+A", "", true, true},
    // 鍵なしの行。面が開いている間の Ctrl+Shift+P は ui の入力行の鍵（ADR 0189 の決定 3）。
    {EditorOperation::cycle_finder_preview, "", "", true, true},
    // 通常モードだけ（ADR 0190 の決定 5）。Vim の INSERT の Ctrl-@ に譲るので Vim には載らない。
    {EditorOperation::complete, "Ctrl+Space", "", true, false},
    // 両モードの F12 と、鍵なしの「情報を表示」（ADR 0190 の決定 8）。
    {EditorOperation::go_to_definition, "F12", "F12", true, true},
    {EditorOperation::show_information, "", "", true, true},
    // 設定の面は Ctrl+, で両モード（施主決定 D102・#1836）。
    {EditorOperation::open_settings, "Ctrl+,", "Ctrl+,", true, true},
    // 鍵なし。両方のモードの F1 の一覧から（アクティブなタブ）とタブの右クリックのメニュー
    // （ADR 0078 の追補 #1790）。
    {EditorOperation::reveal_in_explorer, "", "", true, true},
    {EditorOperation::copy_path, "", "", true, true},
    {EditorOperation::copy_file_name, "", "", true, true},
    {EditorOperation::close_other_tabs, "", "", true, true},
    {EditorOperation::close_right_tabs, "", "", true, true},
    // 診断の 4 つ（#1939）。F8 / Shift+F8 は両モード、表示と一覧は鍵なし。
    {EditorOperation::next_diagnostic, "F8", "F8", true, true},
    {EditorOperation::previous_diagnostic, "Shift+F8", "Shift+F8", true, true},
    {EditorOperation::show_diagnostic, "", "", true, true},
    {EditorOperation::list_diagnostics, "", "", true, true},
    // 枠の大きさの 3 つは鍵なしで両方のモード（ADR 0148 の 2026-11-22 の追補）。
    {EditorOperation::widen_pane, "", "", true, true},
    {EditorOperation::narrow_pane, "", "", true, true},
    {EditorOperation::even_panes, "", "", true, true},
    // 鍵なし。両方のモードの F1 の一覧から（ADR 0160 の 2026-11-22 の追補・`:LspLog`）。
    {EditorOperation::open_language_server_log, "", "", true, true},
    // 参照の一覧（#1947）。Shift+F12 で両モード。
    {EditorOperation::list_references, "Shift+F12", "Shift+F12", true, true},
    // 記号の一覧（#1955）。鍵なし。
    {EditorOperation::list_symbols, "", "", true, true},
    // 引数の情報を表示（#1959）。鍵なし。
    {EditorOperation::show_signature_help, "", "", true, true},
    // 文書を整形・選択範囲を整形（#1993）。鍵なし。
    {EditorOperation::format_document, "", "", true, true},
    {EditorOperation::format_selection, "", "", true, true},
    // 名前を変更（#2004）。F2 で両モード。
    {EditorOperation::rename_symbol, "F2", "F2", true, true},
    // クイックフィックス（#2005）。Ctrl+. で両モード。
    {EditorOperation::quick_fix, "Ctrl+.", "Ctrl+.", true, true},
    // 今のフォルダのブックマーク（#1978 の段 R1）。鍵なしで両方のモード。
    {EditorOperation::toggle_root_bookmark, "", "", true, true},
    // Emmet の省略記法を展開（#2138）。通常モードは Ctrl+E（#2366）、Vim は鍵なし。
    {EditorOperation::expand_abbreviation, "Ctrl+E", "", true, true},
    // 窓の位置と大きさを覚える（#2108）。鍵なしで両方のモード。
    {EditorOperation::toggle_restore_window, "", "", true, true},
    // 読み直す（#2166・ADR 0202 の決定 5）。鍵なしで両方のモード（`:e!` と同じ）。
    {EditorOperation::reload_document, "", "", true, true},
    // エクスプローラーを読み直す（#2226 の段 1）。F5 は日時の挿入なので鍵なしで両方のモード。
    {EditorOperation::refresh_explorer, "", "", true, true},
    // エクスプローラーのファイル操作（#1014・ADR 0204 の決定 4）。鍵は面の中の a A r d だけで、
    // 一覧の行は鍵なしで両方のモード。
    {EditorOperation::explorer_open, "", "", true, true},
    {EditorOperation::explorer_new_file, "", "", true, true},
    {EditorOperation::explorer_new_folder, "", "", true, true},
    {EditorOperation::explorer_rename, "", "", true, true},
    {EditorOperation::explorer_trash, "", "", true, true},
    // 行コメントの切り替え（#2150）。Ctrl+/ で通常モードだけ（Vim は `gc`）。
    {EditorOperation::toggle_comment, "Ctrl+/", "", true, false},
    // 全画面表示の切り替え（#2234）。F11 で両方のモード。
    {EditorOperation::toggle_fullscreen, "F11", "F11", true, true},
    // 字下げを空白にする・Tab にする（#2231）。鍵なしで両方のモード。
    {EditorOperation::indent_to_spaces, "", "", true, true},
    {EditorOperation::indent_to_tabs, "", "", true, true},
    // スニペットのフォルダを開く・読み直す（#2264・ADR 0205）。鍵なしで両方のモード。
    {EditorOperation::open_snippet_folder, "", "", true, true},
    {EditorOperation::reload_snippets, "", "", true, true},
    // 外の変更を確かめる（#2327・ADR 0202 の決定 8）。鍵なしで両方のモード。
    {EditorOperation::check_outside_changes, "", "", true, true},
    {EditorOperation::save_all, "", "", true, true},
    // Zen の切り替え（#2322・ADR 0208 の決定 11）。鍵なしで両方のモード。
    {EditorOperation::toggle_zen, "", "", true, true},
    // カスタマイズを開く（#2443・ADR 0206）。鍵なしで両方のモード。
    {EditorOperation::open_customization, "", "", true, true},
    // Emmet で包む（#2473・ADR 0201）。鍵なしで両方のモード。
    {EditorOperation::wrap_abbreviation, "", "", true, true},
}};

// 鍵の表示名。全 OperationKey と、Ctrl → Shift → 鍵の並び。
using LabelRow = std::pair<KeyChord, std::string_view>;
constexpr std::array<LabelRow, 44> label_rows{{
    {ctrl(OperationKey::o), "Ctrl+O"},
    {ctrl(OperationKey::s), "Ctrl+S"},
    {ctrl(OperationKey::t), "Ctrl+T"},
    {ctrl(OperationKey::w), "Ctrl+W"},
    {ctrl(OperationKey::p), "Ctrl+P"},
    {ctrl(OperationKey::d), "Ctrl+D"},
    {ctrl(OperationKey::z), "Ctrl+Z"},
    {ctrl(OperationKey::y), "Ctrl+Y"},
    {KeyChord{false, false, OperationKey::f1}, "F1"},
    {ctrl(OperationKey::f4), "Ctrl+F4"},
    {ctrl(OperationKey::tab), "Ctrl+Tab"},
    {ctrl(OperationKey::plus), "Ctrl++"},
    {ctrl(OperationKey::minus), "Ctrl+-"},
    {ctrl(OperationKey::zero), "Ctrl+0"},
    {ctrl_shift(OperationKey::s), "Ctrl+Shift+S"},
    {ctrl_shift(OperationKey::tab), "Ctrl+Shift+Tab"},
    {ctrl(OperationKey::space), "Ctrl+Space"},
    {ctrl_shift(OperationKey::space), "Ctrl+Shift+Space"},
    {KeyChord{false, true, OperationKey::f1}, "Shift+F1"},
    {KeyChord{false, false, OperationKey::f6}, "F6"},
    {ctrl(OperationKey::backslash), "Ctrl+\\"},
    {ctrl_shift(OperationKey::backslash), "Ctrl+Shift+\\"},
    {ctrl_shift(OperationKey::f4), "Ctrl+Shift+F4"},
    {ctrl_shift(OperationKey::m), "Ctrl+Shift+M"},
    {ctrl_shift(OperationKey::v), "Ctrl+Shift+V"},
    {ctrl_shift(OperationKey::e), "Ctrl+Shift+E"},
    {KeyChord{false, false, OperationKey::f5}, "F5"},
    {ctrl(OperationKey::f), "Ctrl+F"},
    {ctrl(OperationKey::h), "Ctrl+H"},
    {ctrl(OperationKey::g), "Ctrl+G"},
    {KeyChord{false, false, OperationKey::f3}, "F3"},
    {KeyChord{false, true, OperationKey::f3}, "Shift+F3"},
    {ctrl(OperationKey::n), "Ctrl+N"},
    {ctrl_shift(OperationKey::r), "Ctrl+Shift+R"},
    {ctrl(OperationKey::x), "Ctrl+X"},
    {ctrl(OperationKey::c), "Ctrl+C"},
    {ctrl(OperationKey::a), "Ctrl+A"},
    {KeyChord{false, false, OperationKey::delete_key}, "Delete"},
    {KeyChord{false, false, OperationKey::f12}, "F12"},
    {ctrl(OperationKey::i), "Ctrl+I"},
    {KeyChord{false, false, OperationKey::f2}, "F2"},
    {ctrl(OperationKey::period), "Ctrl+."},
    {ctrl(OperationKey::slash), "Ctrl+/"},
    {KeyChord{false, false, OperationKey::f11}, "F11"},
}};

std::string shown_label(EditorOperation operation, EditMode mode)
{
    const auto chord = nenenib::core::shown_chord(operation, mode);
    return chord.has_value() ? nenenib::core::key_chord_label(chord.value()) : std::string{};
}

void verify_operation_for()
{
    for (const auto &[chord, ordinary, vim] : chord_rows)
    {
        expect(nenenib::core::operation_for(chord, EditMode::ordinary) == ordinary,
               "a key in the ordinary mode maps to its operation from the table");
        expect(nenenib::core::operation_for(chord, EditMode::vim) == vim,
               "a key in the vim mode maps to its operation from the table");
    }
}

void verify_shown_and_available()
{
    expect(shown_rows.size() == nenenib::core::operation_texts.size(),
           "the expectations cover every operation");
    for (const auto &[operation, ordinary, vim, in_ordinary, in_vim] : shown_rows)
    {
        expect(shown_label(operation, EditMode::ordinary) == ordinary,
               "the ordinary mode shows the first key of the operation");
        expect(shown_label(operation, EditMode::vim) == vim,
               "the vim mode shows the first key of the operation");
        expect(nenenib::core::operation_available(operation, EditMode::ordinary) == in_ordinary,
               "an operation is available in the ordinary mode when a row covers it");
        expect(nenenib::core::operation_available(operation, EditMode::vim) == in_vim,
               "an operation is available in the vim mode when a row covers it");
    }
}

void verify_labels()
{
    for (const auto &[chord, label] : label_rows)
    {
        expect(nenenib::core::key_chord_label(chord) == label,
               "a key chord is labelled Ctrl, Shift and then the key");
    }
}

[[nodiscard]] bool rows_collide(const nenenib::core::OperationBinding &left,
                                const nenenib::core::OperationBinding &right)
{
    // 重なる鍵の答え（ADR 0210）はどちらでも、1 つの鍵は 1 つの操作。
    using nenenib::core::VimKeysChoice;
    using nenenib::core::VimMode;
    const auto both_cover = [&](EditMode mode, VimKeysChoice keys, VimMode vim = VimMode::normal)
    {
        return nenenib::core::modes_cover(left.modes, mode, keys, vim) &&
               nenenib::core::modes_cover(right.modes, mode, keys, vim);
    };
    const bool shared_mode = both_cover(EditMode::ordinary, VimKeysChoice::vim) ||
                             both_cover(EditMode::vim, VimKeysChoice::vim) ||
                             both_cover(EditMode::vim, VimKeysChoice::windows) ||
                             both_cover(EditMode::vim, VimKeysChoice::windows, VimMode::insert);
    return shared_mode && left.chord.has_value() && left.chord == right.chord;
}

void verify_no_shared_key()
{
    const auto &rows = nenenib::core::operation_bindings;
    for (std::size_t first = 0; first < rows.size(); ++first)
    {
        for (std::size_t second = first + 1; second < rows.size(); ++second)
        {
            expect(!rows_collide(rows.at(first), rows.at(second)),
                   "no two rows give one key in one mode to two operations");
        }
    }
}

void verify_texts()
{
    const auto &texts = nenenib::core::operation_texts;
    for (std::size_t index = 0; index < texts.size(); ++index)
    {
        const auto operation = static_cast<EditorOperation>(index);
        expect(std::ranges::count(texts, operation, &nenenib::core::OperationText::operation) == 1,
               "the text table holds every operation exactly once");
        const auto &text = nenenib::core::operation_text(operation);
        expect(text.operation == operation, "operation_text returns the row of the operation");
        expect(
            !nenenib::core::ui_text(text.name, nenenib::core::DisplayLanguage::japanese).empty() &&
                !nenenib::core::operation_reading(operation).empty() &&
                !nenenib::core::ui_text(text.description, nenenib::core::DisplayLanguage::japanese)
                     .empty(),
            "every operation has a name, a reading and a description");
        expect(std::ranges::any_of(nenenib::core::operation_bindings,
                                   [&](const nenenib::core::OperationBinding &row)
                                   { return row.operation == operation; }),
               "every operation has a row in the binding table");
    }
    expect(nenenib::core::operation_reading(EditorOperation::save) == "ほぞん",
           "the reading of save is hiragana");
}
[[nodiscard]] std::vector<Operation>
operations_of(const std::vector<nenenib::core::CommandChoice> &choices)
{
    std::vector<Operation> operations;
    for (const auto &choice : choices)
    {
        operations.push_back(choice.operation);
    }
    return operations;
}

// 日本語の表示の操作の一覧（#1019・今までの試験の言語）。
[[nodiscard]] std::vector<nenenib::core::CommandChoice> japanese_choices(std::string_view query,
                                                                         EditMode mode)
{
    return nenenib::core::operation_choices(query, mode, nenenib::core::DisplayLanguage::japanese);
}

// 空の入力の一覧で operation の行の「名前|説明|鍵」。行が無ければ "<missing>"。
[[nodiscard]] std::string row_text(EditorOperation operation, EditMode mode)
{
    for (const auto &choice : japanese_choices("", mode))
    {
        if (choice.operation == operation)
        {
            const auto detail = choice.detail.has_value() ? choice.detail.value().text() : "";
            return std::string(choice.label.text()) + "|" + std::string(detail) + "|" + choice.key;
        }
    }
    return "<missing>";
}

// 空の入力の一覧で operation の行の鍵の表示名。行が無ければ "<missing>"。
[[nodiscard]] std::string key_for(EditorOperation operation, EditMode mode)
{
    for (const auto &choice : japanese_choices("", mode))
    {
        if (choice.operation == operation)
        {
            return choice.key;
        }
    }
    return "<missing>";
}

// 操作の一覧の候補（ADR 0078 の決定 6・11）。空の入力は表の順でモードの使える操作だけ、入力は
// 名前・読み・鍵の表示名に当てて良い順、どれにも当たらなければ外す。
void verify_operation_choices()
{
    const auto ordinary = japanese_choices("", EditMode::ordinary);
    const auto vim = japanese_choices("", EditMode::vim);
    expect(ordinary.size() == 91 && vim.size() == 89,
           "an empty query lists every operation available in the mode");
    std::vector<Operation> in_order;
    for (const auto &text : nenenib::core::operation_texts)
    {
        in_order.emplace_back(text.operation);
    }
    expect(operations_of(ordinary) == in_order, "an empty query keeps the order of the table");
    expect(std::ranges::count_if(vim,
                                 [](const nenenib::core::CommandChoice &choice)
                                 {
                                     return choice.operation == EditorOperation::undo ||
                                            choice.operation == EditorOperation::redo;
                                 }) == 2,
           "the vim list has undo and redo on Ctrl+Z and Ctrl+Shift+Z (#2188)");
    expect(std::ranges::all_of(ordinary,
                               [](const nenenib::core::CommandChoice &choice)
                               {
                                   return choice.kind ==
                                              nenenib::core::CommandChoiceKind::operate &&
                                          choice.command.empty() && !choice.origin.has_value() &&
                                          choice.detail.has_value();
                               }),
           "every row operates, carries no command and no origin and shows the description");
    expect(row_text(EditorOperation::save, EditMode::ordinary) ==
               "保存|いまのファイルに上書きします|Ctrl+S",
           "a row shows the name, the description and the key label");
    const auto saved = japanese_choices("ほぞん", EditMode::ordinary);
    expect(operations_of(saved) == std::vector<Operation>{EditorOperation::save,
                                                          EditorOperation::save_all,
                                                          EditorOperation::save_as},
           "the reading finds save, save all and save as, the closer one first");
    const auto keyed = japanese_choices("ctrl+s", EditMode::ordinary);
    // Ctrl+Space（補完・ADR 0190 の決定 5）も ctrl+s に当たり、短い鍵なので間に入る。
    expect(keyed.size() >= 3 && keyed.at(0).operation == EditorOperation::save &&
               keyed.at(1).operation == EditorOperation::complete &&
               keyed.at(2).operation == EditorOperation::save_as,
           "the key label finds Ctrl+S before Ctrl+Shift+S");
    expect(operations_of(japanese_choices("f1", EditMode::vim)) ==
               std::vector<Operation>{
                   EditorOperation::list_operations, EditorOperation::go_to_definition,
                   EditorOperation::toggle_fullscreen, EditorOperation::list_references},
           "F1 finds the operation list first, then F12 and F11 that start with it and Shift+F12");
    expect(japanese_choices("qqq", EditMode::ordinary).empty(),
           "a query that hits nothing lists nothing");
    expect(japanese_choices("上書き", EditMode::ordinary).empty(),
           "the description is not matched");
    expect(key_for(EditorOperation::close_tab, EditMode::ordinary) == "Ctrl+W" &&
               key_for(EditorOperation::close_tab, EditMode::vim) == "Ctrl+F4",
           "close tab shows Ctrl+W in the ordinary mode and Ctrl+F4 in vim");
    expect(key_for(EditorOperation::toggle_mode, EditMode::ordinary) == "Ctrl+Shift+Space" &&
               key_for(EditorOperation::toggle_mode, EditMode::vim) == "Ctrl+Shift+Space",
           "the mode toggle shows Ctrl+Shift+Space in both modes");
    expect(key_for(EditorOperation::font_larger, EditMode::ordinary) == "Ctrl++",
           "a key kept with Shift is not the shown key");
}

// Store 版（パッケージ）の一覧は登録の 2 つを外し、ほかは ZIP 版と同じ順（ADR 0178 の追補 #1809）。
// 件数はパッケージの有無で 2 通り（通常・Vim の INSERT・NORMAL・VISUAL の各モード）。
void verify_packaged_operation_choices()
{
    using nenenib::core::ContextMenuMode;
    using nenenib::core::Distribution;
    using nenenib::core::PaletteMode;
    const auto sizes = [](Distribution distribution)
    {
        std::vector<std::size_t> counted;
        for (const PaletteMode mode :
             {PaletteMode{EditMode::ordinary, ContextMenuMode::ordinary, distribution},
              PaletteMode{EditMode::vim, ContextMenuMode::vim_insert, distribution},
              PaletteMode{EditMode::vim, ContextMenuMode::vim_normal, distribution},
              PaletteMode{EditMode::vim, ContextMenuMode::vim_visual, distribution}})
        {
            counted.push_back(
                nenenib::core::operation_choices("", mode, nenenib::core::DisplayLanguage::japanese)
                    .size());
        }
        return counted;
    };
    expect(sizes(Distribution::unpackaged) == std::vector<std::size_t>{91, 89, 87, 89} &&
               sizes(Distribution::packaged) == std::vector<std::size_t>{89, 87, 85, 87},
           "the packaged list has two rows fewer than the zip list in every mode");
    const auto packaged = nenenib::core::operation_choices(
        "", PaletteMode{EditMode::ordinary, ContextMenuMode::ordinary, Distribution::packaged},
        nenenib::core::DisplayLanguage::japanese);
    std::vector<Operation> expected;
    for (const auto &text : nenenib::core::operation_texts)
    {
        if (text.operation != EditorOperation::register_shell &&
            text.operation != EditorOperation::unregister_shell)
        {
            expected.emplace_back(text.operation);
        }
    }
    expect(operations_of(packaged) == expected,
           "the packaged list leaves out only the two registration rows and keeps the order");
    const auto searched = operations_of(nenenib::core::operation_choices(
        "とうろく", PaletteMode{EditMode::vim, ContextMenuMode::vim_insert, Distribution::packaged},
        nenenib::core::DisplayLanguage::japanese));
    expect(std::ranges::find(searched, Operation{EditorOperation::register_shell}) ==
                   searched.end() &&
               std::ranges::find(searched, Operation{EditorOperation::unregister_shell}) ==
                   searched.end(),
           "the reading of the registration does not find it in the packaged list");
}

// F5 の日時の挿入は F1 の一覧に表の行から載る（ADR 0175 の決定 3・ADR 0078）。
void verify_date_time_choice()
{
    expect(row_text(EditorOperation::insert_date_time, EditMode::ordinary) ==
                   "日時を挿入|" +
                       std::string(nenenib::core::ui_text(
                           nenenib::core::operation_text(EditorOperation::insert_date_time)
                               .description,
                           nenenib::core::DisplayLanguage::japanese)) +
                       "|F5" &&
               key_for(EditorOperation::insert_date_time, EditMode::vim) == "F5",
           "the operation list shows insert date and time with F5 in both modes");
    expect(operations_of(japanese_choices("f5", EditMode::ordinary)) ==
               std::vector<Operation>{EditorOperation::insert_date_time},
           "F5 finds insert date and time");
}

// 印刷は鍵なしで F1 の一覧に両モードとも載る（ADR 0177 の決定 1・ADR 0078）。
void verify_print_choice()
{
    expect(row_text(EditorOperation::print, EditMode::ordinary) ==
                   "印刷|いまの文書をプリンタを選んで印刷します|" &&
               row_text(EditorOperation::print, EditMode::vim) ==
                   "印刷|いまの文書をプリンタを選んで印刷します|",
           "the operation list shows print without a key in both modes");
    expect(operations_of(japanese_choices("いんさつ", EditMode::vim)) ==
               std::vector<Operation>{EditorOperation::print},
           "the reading finds print");
}
} // namespace

void verify_operations_scope()
{
    verify_operation_for();
    verify_shown_and_available();
    verify_labels();
    verify_no_shared_key();
    verify_texts();
    verify_operation_choices();
    verify_packaged_operation_choices();
    verify_date_time_choice();
    verify_print_choice();
}
} // namespace nenenib::tests
