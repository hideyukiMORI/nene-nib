#pragma once

#include "ContextMenuNeed.hpp"
#include "ContextMenuSlot.hpp"
#include "EditorOperation.hpp"
#include "OperationText.hpp"
#include "UiMessage.hpp"

#include <array>

namespace nenenib::core
{
// 操作の名前・説明・短い名前の表（ADR 0078 の決定 5・ADR 0123 の追補 2026-11-13 の決定 6）。
// 文は文の表の名前で持ち、画面の言語の文は ui_text が引く。EditorOperation の順に全値を 1 回ずつ
// 持つ（OperationTexts.cpp の static_assert が守る）。鍵の表示名はここに書かず key_chord_label で
// 作る。読み（ひらがな）は画面に出ない検索の鍵なので operation_readings（OperationReadings.hpp）。
inline constexpr std::array<OperationText, 91> operation_texts{{
    {EditorOperation::open_file, UiMessage::operation_open_file_name,
     UiMessage::operation_open_file_description},
    // 保存・名前を付けて保存・タブを閉じるはタブのメニューにも載る（列 tab_menu・追補 #1790）。
    {EditorOperation::save, UiMessage::operation_save_name, UiMessage::operation_save_description,
     std::nullopt, std::nullopt, "", "", ContextMenuSlot{1, 0, ContextMenuNeed::loaded}},
    {EditorOperation::save_as, UiMessage::operation_save_as_name,
     UiMessage::operation_save_as_description, std::nullopt, std::nullopt, "", "",
     ContextMenuSlot{1, 1, ContextMenuNeed::loaded}},
    {EditorOperation::new_tab, UiMessage::operation_new_tab_name,
     UiMessage::operation_new_tab_description},
    {EditorOperation::close_tab, UiMessage::operation_close_tab_name,
     UiMessage::operation_close_tab_description, std::nullopt, std::nullopt, "", "",
     ContextMenuSlot{2, 0, ContextMenuNeed::nothing}},
    {EditorOperation::recent_tab, UiMessage::operation_recent_tab_name,
     UiMessage::operation_recent_tab_description},
    {EditorOperation::recent_tab_back, UiMessage::operation_recent_tab_back_name,
     UiMessage::operation_recent_tab_back_description},
    {EditorOperation::list_files, UiMessage::operation_list_files_name,
     UiMessage::operation_list_files_description, UiMessage::operation_list_files_short_name},
    {EditorOperation::list_operations, UiMessage::operation_list_operations_name,
     UiMessage::operation_list_operations_description,
     UiMessage::operation_list_operations_short_name},
    {EditorOperation::toggle_bookmark, UiMessage::operation_toggle_bookmark_name,
     UiMessage::operation_toggle_bookmark_description},
    {EditorOperation::undo, UiMessage::operation_undo_name, UiMessage::operation_undo_description},
    {EditorOperation::redo, UiMessage::operation_redo_name, UiMessage::operation_redo_description},
    {EditorOperation::font_larger, UiMessage::operation_font_larger_name,
     UiMessage::operation_font_larger_description},
    {EditorOperation::font_smaller, UiMessage::operation_font_smaller_name,
     UiMessage::operation_font_smaller_description},
    {EditorOperation::font_reset, UiMessage::operation_font_reset_name,
     UiMessage::operation_font_reset_description},
    {EditorOperation::toggle_mode, UiMessage::operation_toggle_mode_name,
     UiMessage::operation_toggle_mode_description},
    {EditorOperation::split_vertical, UiMessage::operation_split_vertical_name,
     UiMessage::operation_split_vertical_description},
    {EditorOperation::split_horizontal, UiMessage::operation_split_horizontal_name,
     UiMessage::operation_split_horizontal_description},
    {EditorOperation::next_pane, UiMessage::operation_next_pane_name,
     UiMessage::operation_next_pane_description},
    {EditorOperation::close_pane, UiMessage::operation_close_pane_name,
     UiMessage::operation_close_pane_description},
    {EditorOperation::toggle_preview, UiMessage::operation_toggle_preview_name,
     UiMessage::operation_toggle_preview_description},
    {EditorOperation::paste_plain, UiMessage::operation_paste_plain_name,
     UiMessage::operation_paste_plain_description},
    {EditorOperation::paste_html, UiMessage::operation_paste_html_name,
     UiMessage::operation_paste_html_description},
    {EditorOperation::toggle_explorer, UiMessage::operation_toggle_explorer_name,
     UiMessage::operation_toggle_explorer_description},
    {EditorOperation::choose_explorer_root, UiMessage::operation_choose_explorer_root_name,
     UiMessage::operation_choose_explorer_root_description},
    {EditorOperation::insert_date_time, UiMessage::operation_insert_date_time_name,
     UiMessage::operation_insert_date_time_description},
    {EditorOperation::choose_encoding, UiMessage::operation_choose_encoding_name,
     UiMessage::operation_choose_encoding_description},
    {EditorOperation::choose_line_ending, UiMessage::operation_choose_line_ending_name,
     UiMessage::operation_choose_line_ending_description},
    {EditorOperation::find, UiMessage::operation_find_name, UiMessage::operation_find_description,
     std::nullopt, ContextMenuSlot{2, 0, ContextMenuNeed::nothing}, "/", "/"},
    {EditorOperation::find_next, UiMessage::operation_find_next_name,
     UiMessage::operation_find_next_description},
    {EditorOperation::find_previous, UiMessage::operation_find_previous_name,
     UiMessage::operation_find_previous_description},
    {EditorOperation::replace, UiMessage::operation_replace_name,
     UiMessage::operation_replace_description, std::nullopt,
     ContextMenuSlot{2, 1, ContextMenuNeed::nothing}, ":%s/", ":s"},
    {EditorOperation::go_to_line, UiMessage::operation_go_to_line_name,
     UiMessage::operation_go_to_line_description},
    {EditorOperation::preview_full, UiMessage::operation_preview_full_name,
     UiMessage::operation_preview_full_description},
    {EditorOperation::print, UiMessage::operation_print_name,
     UiMessage::operation_print_description},
    {EditorOperation::register_shell, UiMessage::operation_register_shell_name,
     UiMessage::operation_register_shell_description},
    {EditorOperation::unregister_shell, UiMessage::operation_unregister_shell_name,
     UiMessage::operation_unregister_shell_description},
    {EditorOperation::choose_language, UiMessage::operation_choose_language_name,
     UiMessage::operation_choose_language_description},
    {EditorOperation::show_version, UiMessage::operation_show_version_name,
     UiMessage::operation_show_version_description},
    {EditorOperation::search_project, UiMessage::operation_search_project_name,
     UiMessage::operation_search_project_description},
    // 本文の右クリックのメニューの 5 つ（ADR 0078 の追補 #1051）。Vim の鍵の列は NORMAL・VISUAL の
    // 順で、クリップボードの 3 つは `"+` のレジスタ（controller が vim_step の直前に写す・ADR
    // 0051）。
    {EditorOperation::cut, UiMessage::operation_cut_name, UiMessage::operation_cut_description,
     std::nullopt, ContextMenuSlot{0, 0, ContextMenuNeed::editable_selection}, "", "\"+d"},
    {EditorOperation::copy, UiMessage::operation_copy_name, UiMessage::operation_copy_description,
     std::nullopt, ContextMenuSlot{0, 1, ContextMenuNeed::selection}, "", "\"+y"},
    {EditorOperation::paste, UiMessage::operation_paste_name,
     UiMessage::operation_paste_description, std::nullopt,
     ContextMenuSlot{0, 2, ContextMenuNeed::editable}, "\"+p", "\"+p"},
    {EditorOperation::delete_selection, UiMessage::operation_delete_selection_name,
     UiMessage::operation_delete_selection_description, std::nullopt,
     ContextMenuSlot{0, 3, ContextMenuNeed::editable_selection}, "x", "d"},
    {EditorOperation::select_all, UiMessage::operation_select_all_name,
     UiMessage::operation_select_all_description, std::nullopt,
     ContextMenuSlot{1, 0, ContextMenuNeed::editable}, "ggVG", "<Esc>ggVG"},
    {EditorOperation::cycle_finder_preview, UiMessage::operation_cycle_finder_preview_name,
     UiMessage::operation_cycle_finder_preview_description},
    {EditorOperation::complete, UiMessage::operation_complete_name,
     UiMessage::operation_complete_description},
    {EditorOperation::go_to_definition, UiMessage::operation_go_to_definition_name,
     UiMessage::operation_go_to_definition_description},
    {EditorOperation::show_information, UiMessage::operation_show_information_name,
     UiMessage::operation_show_information_description},
    {EditorOperation::open_settings, UiMessage::operation_open_settings_name,
     UiMessage::operation_open_settings_description},
    // タブの右クリックのメニューの 5 つ（ADR 0078 の追補 #1790・施主決定 D98 の順: エクスプローラー
    // で場所を開く・パスをコピー・ファイル名をコピー｜保存・名前を付けて保存｜閉じる・ほかのタブを
    // 閉じる・右のタブを閉じる）。本文のメニューには載らない。
    {EditorOperation::reveal_in_explorer, UiMessage::operation_reveal_in_explorer_name,
     UiMessage::operation_reveal_in_explorer_description, std::nullopt, std::nullopt, "", "",
     ContextMenuSlot{0, 0, ContextMenuNeed::named}},
    {EditorOperation::copy_path, UiMessage::operation_copy_path_name,
     UiMessage::operation_copy_path_description, std::nullopt, std::nullopt, "", "",
     ContextMenuSlot{0, 1, ContextMenuNeed::named}},
    {EditorOperation::copy_file_name, UiMessage::operation_copy_file_name_name,
     UiMessage::operation_copy_file_name_description, std::nullopt, std::nullopt, "", "",
     ContextMenuSlot{0, 2, ContextMenuNeed::named}},
    {EditorOperation::close_other_tabs, UiMessage::operation_close_other_tabs_name,
     UiMessage::operation_close_other_tabs_description, std::nullopt, std::nullopt, "", "",
     ContextMenuSlot{2, 1, ContextMenuNeed::other_tabs}},
    {EditorOperation::close_right_tabs, UiMessage::operation_close_right_tabs_name,
     UiMessage::operation_close_right_tabs_description, std::nullopt, std::nullopt, "", "",
     ContextMenuSlot{2, 2, ContextMenuNeed::right_tabs}},
    // 診断の 4 つ（#1939）。
    {EditorOperation::next_diagnostic, UiMessage::operation_next_diagnostic_name,
     UiMessage::operation_next_diagnostic_description},
    {EditorOperation::previous_diagnostic, UiMessage::operation_previous_diagnostic_name,
     UiMessage::operation_previous_diagnostic_description},
    {EditorOperation::show_diagnostic, UiMessage::operation_show_diagnostic_name,
     UiMessage::operation_show_diagnostic_description},
    {EditorOperation::list_diagnostics, UiMessage::operation_list_diagnostics_name,
     UiMessage::operation_list_diagnostics_description},
    {EditorOperation::widen_pane, UiMessage::operation_widen_pane_name,
     UiMessage::operation_widen_pane_description},
    {EditorOperation::narrow_pane, UiMessage::operation_narrow_pane_name,
     UiMessage::operation_narrow_pane_description},
    {EditorOperation::even_panes, UiMessage::operation_even_panes_name,
     UiMessage::operation_even_panes_description},
    {EditorOperation::open_language_server_log, UiMessage::operation_open_language_server_log_name,
     UiMessage::operation_open_language_server_log_description},
    // 参照の一覧（#1947）。
    {EditorOperation::list_references, UiMessage::operation_list_references_name,
     UiMessage::operation_list_references_description},
    // 記号の一覧（#1955）。
    {EditorOperation::list_symbols, UiMessage::operation_list_symbols_name,
     UiMessage::operation_list_symbols_description},
    // 引数の情報を表示（#1959）。
    {EditorOperation::show_signature_help, UiMessage::operation_show_signature_help_name,
     UiMessage::operation_show_signature_help_description},
    // 文書を整形・選択範囲を整形（#1993）。
    {EditorOperation::format_document, UiMessage::operation_format_document_name,
     UiMessage::operation_format_document_description},
    {EditorOperation::format_selection, UiMessage::operation_format_selection_name,
     UiMessage::operation_format_selection_description},
    // 名前を変更（#2004）。
    {EditorOperation::rename_symbol, UiMessage::operation_rename_symbol_name,
     UiMessage::operation_rename_symbol_description},
    // クイックフィックス（#2005）。
    {EditorOperation::quick_fix, UiMessage::operation_quick_fix_name,
     UiMessage::operation_quick_fix_description},
    // 今のフォルダのブックマーク（#1978 の段 R1）。
    {EditorOperation::toggle_root_bookmark, UiMessage::operation_toggle_root_bookmark_name,
     UiMessage::operation_toggle_root_bookmark_description},
    // Emmet の省略記法を展開（#2138）。
    {EditorOperation::expand_abbreviation, UiMessage::operation_expand_abbreviation_name,
     UiMessage::operation_expand_abbreviation_description},
    // 窓の位置と大きさを覚える（#2108）。
    {EditorOperation::toggle_restore_window, UiMessage::operation_toggle_restore_window_name,
     UiMessage::operation_toggle_restore_window_description},
    // 読み直す（#2166）。
    {EditorOperation::reload_document, UiMessage::operation_reload_document_name,
     UiMessage::operation_reload_document_description},
    // エクスプローラーを読み直す（#2226）。
    {EditorOperation::refresh_explorer, UiMessage::operation_refresh_explorer_name,
     UiMessage::operation_refresh_explorer_description},
    // エクスプローラーのファイル操作（#1014）。
    {EditorOperation::explorer_open, UiMessage::operation_explorer_open_name,
     UiMessage::operation_explorer_open_description, std::nullopt, std::nullopt, "", "",
     std::nullopt, ContextMenuSlot{0, 0, ContextMenuNeed::entry}},
    {EditorOperation::explorer_new_file, UiMessage::operation_explorer_new_file_name,
     UiMessage::operation_explorer_new_file_description, std::nullopt, std::nullopt, "", "",
     std::nullopt, ContextMenuSlot{1, 0, ContextMenuNeed::nothing}},
    {EditorOperation::explorer_new_folder, UiMessage::operation_explorer_new_folder_name,
     UiMessage::operation_explorer_new_folder_description, std::nullopt, std::nullopt, "", "",
     std::nullopt, ContextMenuSlot{1, 1, ContextMenuNeed::nothing}},
    {EditorOperation::explorer_rename, UiMessage::operation_explorer_rename_name,
     UiMessage::operation_explorer_rename_description, std::nullopt, std::nullopt, "", "",
     std::nullopt, ContextMenuSlot{2, 0, ContextMenuNeed::entry}},
    {EditorOperation::explorer_trash, UiMessage::operation_explorer_trash_name,
     UiMessage::operation_explorer_trash_description, std::nullopt, std::nullopt, "", "",
     std::nullopt, ContextMenuSlot{2, 1, ContextMenuNeed::entry}},
    // 行コメントの切り替え（#2150）。
    {EditorOperation::toggle_comment, UiMessage::operation_toggle_comment_name,
     UiMessage::operation_toggle_comment_description},
    // 全画面表示の切り替え（#2234）。
    {EditorOperation::toggle_fullscreen, UiMessage::operation_toggle_fullscreen_name,
     UiMessage::operation_toggle_fullscreen_description},
    // 字下げを空白にする・Tab にする（#2231）。
    {EditorOperation::indent_to_spaces, UiMessage::operation_indent_to_spaces_name,
     UiMessage::operation_indent_to_spaces_description},
    {EditorOperation::indent_to_tabs, UiMessage::operation_indent_to_tabs_name,
     UiMessage::operation_indent_to_tabs_description},
    // スニペットのフォルダを開く・読み直す（#2264）。
    {EditorOperation::open_snippet_folder, UiMessage::operation_open_snippet_folder_name,
     UiMessage::operation_open_snippet_folder_description},
    {EditorOperation::reload_snippets, UiMessage::operation_reload_snippets_name,
     UiMessage::operation_reload_snippets_description},
    // 外の変更を確かめる（#2327）。
    {EditorOperation::check_outside_changes, UiMessage::operation_check_outside_changes_name,
     UiMessage::operation_check_outside_changes_description},
    // すべて保存（#2202）。タブのメニューの保存の群の 3
    // つ目（どのタブで開いても全部のタブに効く）。
    {EditorOperation::save_all, UiMessage::operation_save_all_name,
     UiMessage::operation_save_all_description, std::nullopt, std::nullopt, "", "",
     ContextMenuSlot{1, 2, ContextMenuNeed::nothing}},
    // Zen の切り替え（#2322）。
    {EditorOperation::toggle_zen, UiMessage::operation_toggle_zen_name,
     UiMessage::operation_toggle_zen_description},
    // カスタマイズを開く（#2443）。
    {EditorOperation::open_customization, UiMessage::operation_open_customization_name,
     UiMessage::operation_open_customization_description},
    // Emmet で包む（#2473）。
    {EditorOperation::wrap_abbreviation, UiMessage::operation_wrap_abbreviation_name,
     UiMessage::operation_wrap_abbreviation_description},
}};

// 操作の文字の行。switch ではなく表を引く。
[[nodiscard]] const OperationText &operation_text(EditorOperation operation) noexcept;
} // namespace nenenib::core
