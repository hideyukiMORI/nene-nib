#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>

namespace nenenib::core
{
// 画面に出る文の名前（ADR 0123 の追補 2026-11-13 の決定 4・#1019）。値ごとに 3 つの言語の列
// （UiTextsJapanese.hpp・UiTextsEnglish.hpp・UiTextsSimplifiedChinese.hpp）が 1 行ずつ文を持ち、
// 読む口は ui_text と ui_text_filled の 1 本（UiTexts.hpp）。名前は場面の接頭辞 ＋ 意味（operation_
// app_error_ notice_ shell_ palette_ label_（2 つ以上の場面の同じ語）status_ tab_ default_ preview_
// prompt_ guide_ explorer_ dialog_ os_ start_ link_card_）。
// 差し込む値は文の中の置き場 {0} {1} で受ける。足し方（5 行）:
// 1. 同じ場面の群の中に 1 値足す（最後の値の後ろに足したら ui_message_count の名指しも移す）。
// 2. 3 つの列のファイルの、enum と同じ位置に 1 行ずつ足す（並び・空でない・UTF-8・置き場は
// UiTexts.cpp の static_assert、列挙子の数・最後の値・3 列の行の数と順は eng/conformance.py の
// CNF-016 が照合する。C++ は列挙子を数えられないので、行の無い値は static_assert を通る）。
// 3. 日本語は製品の今の文と 1 文字も違わない文にする。数や名前は置き場にし、3
// 列で同じ置き場の集合。
// 4. 中国語は日本語の文の意味から訳す（用語は docs/i18n/REVIEW.md）。
// 5. 値を消すときは呼び出し元と 3 列を同時に消す。
enum class UiMessage : std::uint16_t
{
    operation_open_file_name,
    operation_open_file_description,
    operation_save_name,
    operation_save_description,
    operation_save_as_name,
    operation_save_as_description,
    operation_new_tab_name,
    operation_new_tab_description,
    operation_close_tab_name,
    operation_close_tab_description,
    operation_recent_tab_name,
    operation_recent_tab_description,
    operation_recent_tab_back_name,
    operation_recent_tab_back_description,
    operation_list_files_name,
    operation_list_files_description,
    operation_list_files_short_name,
    operation_list_operations_name,
    operation_list_operations_description,
    operation_list_operations_short_name,
    operation_toggle_bookmark_name,
    operation_toggle_bookmark_description,
    operation_undo_name,
    operation_undo_description,
    operation_redo_name,
    operation_redo_description,
    operation_font_larger_name,
    operation_font_larger_description,
    operation_font_smaller_name,
    operation_font_smaller_description,
    operation_font_reset_name,
    operation_font_reset_description,
    operation_toggle_mode_name,
    operation_toggle_mode_description,
    operation_split_vertical_name,
    operation_split_vertical_description,
    operation_split_horizontal_name,
    operation_split_horizontal_description,
    operation_next_pane_name,
    operation_next_pane_description,
    operation_close_pane_name,
    operation_close_pane_description,
    operation_toggle_preview_name,
    operation_toggle_preview_description,
    operation_paste_plain_name,
    operation_paste_plain_description,
    operation_paste_html_name,
    operation_paste_html_description,
    operation_toggle_explorer_name,
    operation_toggle_explorer_description,
    operation_choose_explorer_root_name,
    operation_choose_explorer_root_description,
    operation_insert_date_time_name,
    operation_insert_date_time_description,
    operation_choose_encoding_name,
    operation_choose_encoding_description,
    operation_choose_line_ending_name,
    operation_choose_line_ending_description,
    operation_find_name,
    operation_find_description,
    operation_find_next_name,
    operation_find_next_description,
    operation_find_previous_name,
    operation_find_previous_description,
    operation_replace_name,
    operation_replace_description,
    operation_go_to_line_name,
    operation_go_to_line_description,
    operation_preview_full_name,
    operation_preview_full_description,
    operation_print_name,
    operation_print_description,
    operation_register_shell_name,
    operation_register_shell_description,
    operation_unregister_shell_name,
    operation_unregister_shell_description,
    operation_choose_language_name,
    operation_choose_language_description,
    operation_show_version_name,
    operation_show_version_description,
    operation_search_project_name,
    operation_search_project_description,
    operation_cut_name,
    operation_cut_description,
    operation_copy_name,
    operation_copy_description,
    operation_paste_name,
    operation_paste_description,
    operation_delete_selection_name,
    operation_delete_selection_description,
    operation_select_all_name,
    operation_select_all_description,
    operation_cycle_finder_preview_name,
    operation_cycle_finder_preview_description,
    operation_complete_name,
    operation_complete_description,
    // 言語サーバーへの問いの 2 つの操作（ADR 0190 の決定 8・9）。
    operation_go_to_definition_name,
    operation_go_to_definition_description,
    operation_show_information_name,
    operation_show_information_description,
    operation_open_settings_name,
    operation_open_settings_description,
    operation_reveal_in_explorer_name,
    operation_reveal_in_explorer_description,
    operation_copy_path_name,
    operation_copy_path_description,
    operation_copy_file_name_name,
    operation_copy_file_name_description,
    operation_close_other_tabs_name,
    operation_close_other_tabs_description,
    operation_close_right_tabs_name,
    operation_close_right_tabs_description,
    // 診断の 4 つの操作（#1939・操作の文は enum の頭の群に表の順で並ぶ）。
    operation_next_diagnostic_name,
    operation_next_diagnostic_description,
    operation_previous_diagnostic_name,
    operation_previous_diagnostic_description,
    operation_show_diagnostic_name,
    operation_show_diagnostic_description,
    operation_list_diagnostics_name,
    operation_list_diagnostics_description,
    operation_widen_pane_name,
    operation_widen_pane_description,
    operation_narrow_pane_name,
    operation_narrow_pane_description,
    operation_even_panes_name,
    operation_even_panes_description,
    operation_open_language_server_log_name,
    operation_open_language_server_log_description,
    // 参照の一覧の操作（#1947・ADR 0191 の決定 4）。
    operation_list_references_name,
    operation_list_references_description,
    // 記号の一覧の操作（#1955・ADR 0191 の決定 5）。
    operation_list_symbols_name,
    operation_list_symbols_description,
    // 引数の情報を表示の操作（#1959・ADR 0191 の決定 6）。
    operation_show_signature_help_name,
    operation_show_signature_help_description,
    // 文書を整形・選択範囲を整形の操作（#1993・ADR 0191 の決定 7）。
    operation_format_document_name,
    operation_format_document_description,
    operation_format_selection_name,
    operation_format_selection_description,
    // 名前を変更の操作（#2004・ADR 0194 の決定 7）。
    operation_rename_symbol_name,
    operation_rename_symbol_description,
    // クイックフィックス（#2005・ADR 0194 の決定 8）。
    operation_quick_fix_name,
    operation_quick_fix_description,
    // root のブックマーク（#1978 の段 R1・ADR 0198 の決定 3）。
    operation_toggle_root_bookmark_name,
    operation_toggle_root_bookmark_description,
    // Emmet の省略記法の展開（#2138・ADR 0201 の決定 6）。
    operation_expand_abbreviation_name,
    operation_expand_abbreviation_description,
    // 窓の位置と大きさを覚える（#2108・ADR 0199 の決定 10）。
    operation_toggle_restore_window_name,
    operation_toggle_restore_window_description,
    operation_reload_document_name,
    operation_reload_document_description,
    // エクスプローラーを読み直す（#2226 の段 1）。
    operation_refresh_explorer_name,
    operation_refresh_explorer_description,
    // エクスプローラーのファイル操作（#1014・ADR 0204 の決定 4）。
    operation_explorer_open_name,
    operation_explorer_open_description,
    operation_explorer_new_file_name,
    operation_explorer_new_file_description,
    operation_explorer_new_folder_name,
    operation_explorer_new_folder_description,
    operation_explorer_rename_name,
    operation_explorer_rename_description,
    operation_explorer_trash_name,
    operation_explorer_trash_description,
    // 行コメントの切り替え（#2150・ADR 0165 の追補 A4）。
    operation_toggle_comment_name,
    operation_toggle_comment_description,
    // 全画面表示の切り替え（#2234・ADR 0199 の 2026-12-10 の追補）。
    operation_toggle_fullscreen_name,
    operation_toggle_fullscreen_description,
    // 字下げを空白にする・Tab にする（#2231・ADR 0196 の 2026-12-09 の追補）。
    operation_indent_to_spaces_name,
    operation_indent_to_spaces_description,
    operation_indent_to_tabs_name,
    operation_indent_to_tabs_description,
    // 自分で登録するスニペットのフォルダを開く・読み直す（#2264・ADR 0205 の決定 2・5）。
    operation_open_snippet_folder_name,
    operation_open_snippet_folder_description,
    operation_reload_snippets_name,
    operation_reload_snippets_description,
    // 外の変更を確かめる（#2327・ADR 0202 の決定 8・`:checktime`）。
    operation_check_outside_changes_name,
    operation_check_outside_changes_description,
    // すべて保存（#2202・施主決定 D160 の 4）。
    operation_save_all_name,
    operation_save_all_description,
    // Zen の切り替え（#2322・ADR 0208 の決定 11）。
    operation_toggle_zen_name,
    operation_toggle_zen_description,
    // カスタマイズを開く（#2443・ADR 0206・#2200 の段 3a）。
    operation_open_customization_name,
    operation_open_customization_description,
    // Emmet で包む（#2473・ADR 0201 の 2026-12-25 の追補）。
    operation_wrap_abbreviation_name,
    operation_wrap_abbreviation_description,
    app_error_window_class,
    app_error_window_create,
    app_error_rendering_start,
    app_error_com_initialize,
    notice_folder_truncated,
    notice_autosave_failed,
    notice_autosave_too_large,
    notice_autosave_unrestored,
    notice_others,
    notice_go_to_line_invalid,
    notice_replace_too_large,
    notice_open_failed,
    notice_reading,
    notice_session_unreadable,
    notice_print_too_large,
    notice_print_no_printer,
    notice_print_dialog_failed,
    notice_print_render_failed,
    notice_clipboard_unwritten,
    notice_clipboard_unreadable,
    notice_map_list_unsupported,
    notice_tab_untitled,
    notice_reveal_not_found,
    notice_reveal_failed,
    notice_date_time_insert_only,
    notice_paste_no_html,
    notice_paste_html_unconverted,
    notice_language_server_not_started,
    notice_language_server_ended,
    notice_language_server_silent,
    notice_language_server_given_up,
    notice_bookmarks_unreadable,
    notice_bookmark_needs_saved_file,
    notice_bookmark_limit,
    notice_bookmarks_unsaved,
    notice_bookmark_removed,
    notice_bookmark_added,
    notice_preview_too_large,
    notice_preview_parse_failed,
    notice_preview_out_of_memory,
    notice_preview_task_stale,
    notice_preview_full_read_only,
    notice_preview_no_task,
    notice_shell_registered,
    notice_shell_replaced,
    notice_shell_unregistered,
    notice_shell_absent,
    notice_shell_register_failed,
    notice_shell_unregister_failed,
    notice_shell_access_denied,
    notice_shell_registry_failed,
    notice_shell_empty_path,
    notice_shell_quote_in_path,
    notice_shell_packaged,
    notice_pane_already_split,
    notice_pane_preview_unreachable,
    notice_layout_inconsistent,
    notice_replay_limit,
    shell_verb_open,
    shell_prog_id_description,
    palette_origin_tab,
    palette_origin_bookmarked_tab,
    label_bookmarks,
    label_history,
    palette_origin_folder,
    palette_origin_document_format,
    palette_current_format,
    palette_mark_tabs,
    palette_mark_folder,
    palette_mark_settings,
    palette_mark_operations,
    palette_mark_project,
    palette_project_prompt,
    palette_project_searching,
    palette_project_complete,
    palette_project_truncated,
    palette_project_failed,
    palette_project_no_root,
    palette_preview_line,
    palette_preview_too_large,
    palette_preview_binary,
    palette_preview_unreadable,
    palette_preview_not_local,
    palette_mark_separator,
    language_choice_system,
    palette_no_candidates,
    palette_footer_hint,
    status_mode_basic,
    status_line_column,
    tab_untitled,
    default_file_name,
    preview_image_alt,
    prompt_find,
    prompt_go_to_line,
    prompt_replace_with,
    prompt_replace_with_pattern,
    prompt_jump_character,
    guide_note_disappears,
    explorer_no_root,
    explorer_folder_unreadable,
    // 面の `/` `?` `n` `N` で見えている行に当たりが無い（#2119 の段 1・{0} は語）。
    explorer_search_not_found,
    // エクスプローラーのファイル操作の入力行・問い・知らせ（#1014・ADR 0204 の決定 3・9・11）。
    // {0} は名前（explorer_trashed_* の {1} {2} は閉じたタブと残したタブの数）。
    prompt_new_file,
    prompt_new_folder,
    explorer_trash_file_question,
    explorer_trash_folder_question,
    explorer_choose_row,
    explorer_no_place,
    explorer_entry_reading,
    explorer_folder_created,
    explorer_renamed,
    explorer_trashed,
    explorer_trashed_closed,
    explorer_trashed_kept,
    explorer_trashed_closed_kept,
    entry_already_exists,
    entry_access_denied,
    entry_not_found,
    entry_invalid_name,
    entry_in_use,
    entry_not_recyclable,
    entry_recycled_permanently,
    entry_failed,
    entry_name_forbidden,
    entry_name_trailing,
    entry_name_reserved,
    entry_name_too_long,
    dialog_save_question,
    dialog_save_question_rendering_lost,
    dialog_save_button_save,
    dialog_save_button_discard,
    dialog_save_button_cancel,
    dialog_autosave_restore_question,
    dialog_giant_line_question,
    // 格子表示の問いの 2 つのボタン（D204・#2553）。アクセスキーの `&` を付けない。
    dialog_giant_line_button_grid,
    dialog_giant_line_button_text,
    dialog_file_not_found,
    dialog_file_access_denied,
    dialog_file_unreadable,
    dialog_file_unwritable,
    dialog_file_exists,
    dialog_file_too_large,
    dialog_file_too_large_to_decode,
    dialog_file_undetected_encoding,
    dialog_file_utf32,
    dialog_file_unencodable,
    dialog_file_out_of_memory,
    dialog_unencodable_save_utf8,
    dialog_settings_location_unavailable,
    dialog_settings_unreadable,
    dialog_settings_too_large,
    dialog_settings_malformed,
    dialog_settings_unsupported_version,
    dialog_settings_unknown_theme,
    dialog_settings_invalid_font_family,
    dialog_settings_invalid_font_size,
    dialog_settings_unwritable,
    dialog_settings_changed_elsewhere,
    dialog_settings_not_loaded,
    dialog_settings_theme_kept,
    os_shutdown_block_reason,
    os_filter_supported_files,
    os_filter_all_files,
    start_recent_files,
    start_get_started,
    start_shortcuts,
    start_no_history,
    start_new_file,
    start_new_file_detail,
    start_open_folder,
    start_open_folder_detail,
    notice_completion_none,
    // 補完の説明の欄の最後の 1 行（#2337）。{0}
    // は確定で一緒に足す追加の編集（`additionalTextEdits`）の文。
    completion_note_addition,
    // 自分で登録するスニペットを読んだときの知らせ（#2264・ADR 0205 の決定 4・5）。{0} はファイルの
    // 名前、too_large の {1} は上限の大きさ、skipped_items の {1} は飛ばした項目の数、
    // too_many_files と too_many の {1} は上限の数。more は 2 つ目からの数（{0} は最初の知らせ・{1}
    // は残りの数）。reloaded の {0} は読んだスニペットの数。folder_failed
    // はフォルダを開けなかった。
    notice_snippet_unreadable,
    notice_snippet_too_large,
    notice_snippet_not_json,
    notice_snippet_not_object,
    notice_snippet_skipped_items,
    notice_snippet_too_many_files,
    notice_snippet_too_many,
    notice_snippet_more,
    notice_snippets_reloaded,
    notice_snippet_folder_failed,
    // 言語サーバーへの問いの知らせ（ADR 0190 の決定 9）。
    notice_language_server_not_running,
    notice_definition_not_found,
    notice_definition_first_of,
    notice_definition_not_a_file,
    notice_information_not_found,
    settings_title,
    settings_section_display,
    settings_section_text,
    settings_section_editing,
    settings_section_panes,
    settings_section_features,
    settings_section_language_server,
    settings_theme_name,
    settings_theme_description,
    settings_language_name,
    settings_language_description,
    settings_font_family_name,
    settings_font_family_description,
    settings_font_size_name,
    settings_font_size_description,
    settings_finder_preview_name,
    settings_finder_preview_description,
    settings_wrap_name,
    settings_wrap_description,
    settings_guide_name,
    settings_guide_description,
    settings_autoindent_name,
    settings_autoindent_description,
    settings_matchparen_name,
    settings_matchparen_description,
    settings_easymotion_name,
    settings_easymotion_description,
    settings_explorer_name,
    settings_explorer_description,
    settings_minimap_name,
    settings_minimap_description,
    settings_start_screen_name,
    settings_start_screen_description,
    settings_lsp_name,
    settings_lsp_description,
    settings_syntax_name,
    settings_syntax_description,
    settings_tier_none,
    settings_tier_low,
    settings_tier_medium,
    settings_tier_high,
    settings_tier_background,
    settings_always_on,
    settings_preset_speed_first,
    settings_preset_recommended,
    settings_preset_all_on,
    settings_summary_estimate,
    settings_summary_quiet,
    settings_summary_heavy,
    settings_saved_on_close,
    settings_search,
    settings_revert,
    settings_close,
    settings_unsaved,
    // 設定の面の画面（#1836）: 当たる行が無いときの 1 行・名前を並べる区切り（操作の名前と説明は
    // 操作の群の最後）。
    settings_no_match,
    settings_list_joiner,
    // 設定の面の画面の直し（#1836 の差し戻し）: 要約の内訳（段ごとの数・合計）・段の決め方の
    // 1 行・探す面のプレビューの値の名前・言語サーバーのコマンドが無いときの 1 行。
    settings_summary_term,
    settings_summary_total,
    settings_tier_note,
    settings_finder_preview_automatic,
    settings_finder_preview_right,
    settings_finder_preview_below,
    settings_finder_preview_off,
    // プレビューのリンクの札（施主決定 D105・D106・#1869 の段 L2）: 種類ごとの題・開き方の 1 行・
    // ボタンの名前・鍵の案内（鍵の名前は訳さない）と、開けなかった・写した知らせ。
    link_card_title_web,
    link_card_title_mail,
    link_card_title_document,
    link_card_title_refused,
    link_card_way_web,
    link_card_way_mail,
    link_card_way_document,
    link_card_way_refused,
    link_card_open,
    link_card_write,
    link_card_cancel,
    link_card_close,
    link_card_copy,
    link_card_hint,
    link_card_hint_refused,
    notice_link_open_failed,
    notice_link_copied,
    notice_heading_not_found,
    notice_language_server_not_found,
    notice_language_server_not_absolute,
    notice_language_server_script,
    // 診断の札の記号と知らせ（#1939）。
    palette_mark_diagnostics,
    notice_no_diagnostics,
    notice_no_diagnostic_here,
    // 設定の「言語サーバー」の節（LSP 段 S4・#1945）:
    // 行の状態の語・押す物・見つからないときの案内・止めた理由・畳みの 1 行。
    settings_lsp_state_running,
    settings_lsp_state_starting,
    settings_lsp_state_stopped,
    settings_lsp_state_configured,
    settings_lsp_state_found,
    settings_lsp_state_missing,
    settings_lsp_state_searching,
    settings_lsp_use,
    settings_lsp_remove,
    settings_lsp_install_hint,
    settings_lsp_stopped_reason,
    settings_lsp_more,
    notice_language_server_log_empty,
    status_language_server_starting,
    // キャレットの動き（ADR 0192・#1933）の設定の画面の行。
    settings_caret_motion_name,
    settings_caret_motion_description,
    settings_caret_motion_time_name,
    settings_caret_motion_time_description,
    // 参照の一覧の記号と知らせ（#1947・ADR 0191 の決定 2・4）。
    palette_mark_references,
    notice_references_not_found,
    notice_references_not_supported,
    // 参照の答えを上限で切った知らせ（#1954 のレビュー L2・{0} は出した件数・{1} は答えの件数）。
    notice_references_first_of,
    // 記号の一覧の記号と知らせ（#1955・ADR 0191 の決定 2・5）。
    palette_mark_symbols,
    notice_symbols_not_found,
    notice_symbols_not_supported,
    // 記号の答えを上限で切った知らせ（#1958 のレビュー L1・{0} は出した件数・{1} は答えの件数）。
    notice_symbols_first_of,
    // 言語サーバーの出どころ（^ & %）の候補が 0 のときの一覧の中の 1 行（#1958・ADR 0060 の追補）。
    // references は {0} 通常モードの鍵・{1} Vim の鍵、symbols は {0} Vim の鍵・{1} 操作の一覧の鍵・
    // {2} 操作の名前。
    palette_empty_language_server_off,
    palette_empty_references,
    palette_empty_symbols,
    // 参照の一覧が何を頼んだ答えか（#1958・{0} は頼んだ所の「相対パス:行」）。
    palette_references_subject,
    // 引数の情報の知らせ（#1959・ADR 0191 の決定 2・6）。
    notice_signature_not_found,
    notice_signature_not_supported,
    // 打ったときの粒（ADR 0192 の追補・#1979）の設定の画面の行。
    settings_caret_sparks_name,
    settings_caret_sparks_description,
    // インデントガイド（ADR 0193 の決定 4・#1975）の設定の画面の行と値の語。
    settings_indent_guides_name,
    settings_indent_guides_description,
    settings_indent_guide_style_name,
    settings_indent_guide_style_description,
    settings_indent_guide_style_rainbow,
    settings_indent_guide_style_plain,
    settings_indent_guide_color_count_name,
    settings_indent_guide_color_count_description,
    settings_indent_guide_highlight_current_name,
    settings_indent_guide_highlight_current_description,
    settings_indent_guide_highlight_current_on,
    settings_indent_guide_highlight_current_off,
    settings_indent_guide_width_name,
    settings_indent_guide_width_description,
    // 枠の「広げる / 狭める」の 1 回分と、Vim の回数なしの Ctrl-w がそれに従うかの設定の画面の行
    // （ADR 0148 の 2026-11-23 の追補・#1972）。single と follows は後ろの行の 2 つの値。
    settings_pane_resize_step_name,
    settings_pane_resize_step_description,
    settings_pane_resize_step_vim_name,
    settings_pane_resize_step_vim_description,
    settings_pane_resize_step_vim_single,
    settings_pane_resize_step_vim_follows,
    // 整形の知らせ（#1993・ADR 0191 の決定 2・7）。
    notice_formatting_not_supported,
    notice_range_formatting_not_supported,
    notice_formatting_stale,
    notice_formatting_unreadable,
    // 入力の途中に届いた整形の答え（#1997 のレビュー L5）。
    notice_formatting_busy,
    // Vim の INSERT で頼んだ整形を頼まずに断る 1 行（#1997 の 2 回目のレビュー F1）。
    notice_formatting_in_insert,
    // 名前の変更と、言語サーバーの編集（WorkspaceEdit）を当てる知らせ（#2004・ADR 0194 の決定
    // 3〜7）。
    notice_rename_not_supported,
    notice_rename_in_insert,
    prompt_rename,
    notice_rename_refused,
    notice_rename_not_found,
    notice_server_edit_stale,
    notice_server_edit_busy,
    notice_server_edit_unreadable,
    notice_server_edit_repeated_file,
    notice_server_edit_resource_operation,
    notice_server_edit_needs_confirmation,
    notice_server_edit_too_many_files,
    notice_server_edit_not_a_file,
    notice_server_edit_unreachable,
    notice_server_edit_giant_line,
    notice_server_edit_applied,
    notice_server_edit_applied_files,
    // 頼んだ席が開いていない未保存のタブ・UTF-8 でないファイルへの編集を断る 1 行（#2011 のレビュー
    // M1・R2）。
    notice_server_edit_unsent,
    notice_server_edit_not_utf8,
    // クイックフィックス（#2005・ADR 0194 の決定 8・9）。Ctrl+P の一覧の記号 `=`
    // の名前・能力の無い席・ Vim の INSERT で断る 1 行・空の答え・頼む前の空の一覧の 1 行（{0}
    // は鍵・{1} は Vim の鍵）。
    palette_mark_code_actions,
    notice_code_action_not_supported,
    notice_code_action_in_insert,
    notice_code_actions_not_found,
    palette_empty_code_actions,
    // 前の直しの命令の答えを待つ間に選んだ項目を断る 1 行（#2022 のレビュー R1）。
    notice_code_action_waiting,
    // 不可視文字の設定の行（ADR 0193 の決定 4・#1977）。全体のスイッチ・種類ごとの 4 つの行・2 つの
    // 選択肢（出す / 出さない）・空白の 3 つの選択肢。
    settings_list_name,
    settings_list_description,
    settings_list_eol_name,
    settings_list_eol_description,
    settings_list_tab_name,
    settings_list_tab_description,
    settings_list_wide_space_name,
    settings_list_wide_space_description,
    settings_list_space_name,
    settings_list_space_description,
    settings_list_mark_shown,
    settings_list_mark_hidden,
    settings_list_space_none,
    settings_list_space_trail,
    settings_list_space_all,
    // Vim の字下げの既定の行（ADR 0196 の 2026-12-09 の追補・#1991・settings.v8）。
    settings_shift_width_name,
    settings_shift_width_description,
    settings_expand_tab_name,
    settings_expand_tab_description,
    settings_expand_tab_spaces,
    settings_expand_tab_tabs,
    // クリップボードの共有の行（ADR 0051 の 2026-12-09 の追補・#2232・「編集」の節の最後）。
    settings_clipboard_name,
    settings_clipboard_description,
    // 括弧の色分けの設定の行（ADR 0193 の決定 3・#2093）。
    settings_bracket_colors_name,
    settings_bracket_colors_description,
    // ゴーストテキストの設定の行（ADR 0200 の決定 8・#2137）。
    settings_ghost_text_name,
    settings_ghost_text_description,
    // Vim のマークの一覧（#1932・ADR 0197 の決定 1・4）。Ctrl+P の一覧の記号 `'`
    // の名前と、一覧の上の Ctrl+D / Ctrl+Shift+D でマークを消した 1 行（{0} はマークの字）。
    palette_mark_marks,
    notice_mark_deleted,
    // root のブックマーク（#1978 の段 R1・ADR 0198 の決定 2・3・5）。`*` のフォルダの候補の
    // 補足・root が空・付けた・外した・無いフォルダ（{0} はフォルダ）。操作の名前と説明は
    // 操作の群（operation_quick_fix_description の後ろ）。
    palette_origin_folder_bookmark,
    // `:e` に渡した、まだ無い名前の候補の補足（#2538・ADR 0064 の 2026-12-29 の追補）。
    palette_origin_new_file,
    notice_root_bookmark_needs_root,
    notice_folder_bookmark_added,
    notice_folder_bookmark_removed,
    notice_folder_bookmark_missing,
    // 絶対パスでない root は登録できない（{0} は root・ADR 0198 の 2026-12-02 の追補）。
    notice_root_bookmark_not_absolute,
    // Emmet の省略記法の展開（#2138・ADR 0201 の決定 6・7）。対象でない言語・キャレットの左に
    // 展開できる省略記法が無い（読めない・大きすぎるも同じ文）・選択がある・Vim の INSERT でない。
    // 操作の名前と説明は操作の群（operation_toggle_root_bookmark_description の後ろ）。
    notice_emmet_language,
    notice_emmet_unreadable,
    notice_emmet_selection,
    notice_emmet_insert_only,
    // Vim のマクロの録画中は `Ctrl+Y ,` で広げない（#2321 の段 2c・ADR 0201 の 2026-12-17 の追補
    // 4）。
    notice_emmet_recording,
    // Emmet で包む（#2473・ADR 0201 の 2026-12-25 の追補）。入力行のプロンプトと、包めないときの 1
    // 行 3 つ: 選んだ所に包む字が無い・矩形・読めない省略記法か大きすぎる本文。
    prompt_wrap_abbreviation,
    notice_wrap_selection,
    notice_wrap_block,
    notice_wrap_unreadable,
    // 外で書き換わったファイル（#2166・ADR 0202 の決定 5・6）。保存の前の問い 2 つ（{0}
    // はファイル名） とボタン 4 つ（キャンセルは dialog_save_button_cancel）・`:e!`
    // の変更を捨てる問い・読み直しの 知らせ 3 つ・操作「読み直す」の名前と説明。
    dialog_outside_changed_question,
    dialog_outside_missing_question,
    // まだ書いていない名前で、外に先に同じ名前のファイルが出来ていた（{0} はファイル名・D198）。
    dialog_outside_created_question,
    dialog_outside_button_save_elsewhere,
    dialog_outside_button_overwrite,
    dialog_outside_button_reload,
    dialog_outside_button_recreate,
    dialog_reload_discard_question,
    notice_reloaded,
    notice_reload_untitled,
    notice_reload_too_large,
    // `:r {file}` の読みが裏へ回る大きさ（#2320・`:e!` の読み直しと同じ 64 MiB）。
    notice_read_too_large,
    notice_outside_tab_changed,
    // 窓が前面に戻った後の確かめの知らせ（#2327・ADR 0202 の決定 4・5・段 2）。聞かずに読み直した・
    // 未保存の変更があるので読み直さなかった（autoread
    // がオフで未保存の変更が無いときも同じ文）・外で 消えた（{0}
    // はファイル名）・消えたファイルが戻った（{0} はファイル名）。
    notice_outside_reloaded,
    notice_outside_diverged,
    notice_outside_missing,
    notice_outside_returned,
    // 名前だけの文書（1 度も書いていない）へ開く道が着地したとき、外で先にファイルが出来ていて、
    // 打った後なので読まなかった（{0} はファイル名・#2251）。
    notice_outside_created,
    // すべてのタブを書く道（#2202・ADR 0056 の 2026-12-08 の追補）の知らせ。書いたタブの数（{0}・F1
    // の操作「すべて保存」の成功）・書くタブが無い・外で変わったので書かなかったタブ（{0} は
    // ファイル名・書けなかった最初のタブの文で、後ろに notice_others が付く）。F1 とタブのメニュー
    // から来たときの、名前の無いタブ（{0} は帯の 1 始まりの番号）・書けなかったタブ・今の文字コード
    // で書けない字があるタブ（{0} はファイル名・`:wa` は Vim の報せの形のまま）。
    notice_tabs_written,
    notice_tabs_none_unsaved,
    notice_tab_outside_kept,
    notice_tab_untitled_kept,
    notice_tab_unwritten,
    notice_tab_unencodable,
    // 起動画面を放置したときの遊びの演出の設定の行（ADR 0203 の決定 7.1・#2205）。
    settings_idle_play_name,
    settings_idle_play_description,
    // 演出の案ごとの行（ADR 0203 の決定 7.1・#2205 段 2）。
    settings_idle_play_ink_name,
    settings_idle_play_ink_description,
    settings_idle_play_pen_name,
    settings_idle_play_pen_description,
    settings_idle_play_unravel_name,
    settings_idle_play_unravel_description,
    // 選んだ文字をマウスで掴んで動かすの設定の行（#2186 の段 1・`features=dragdrop`）。
    settings_drag_drop_name,
    settings_drag_drop_description,
    // 補完のスニペットの穴埋めの設定の行（#2258・`features=snippets`）。
    settings_snippets_name,
    settings_snippets_description,
    // 名前の打ち始めで補完の面を開くの設定の行（ADR 0200 の決定 8・段 2・#2257・通常モードと Vim の
    // INSERT の 2 つ）。
    settings_quick_suggest_name,
    settings_quick_suggest_description,
    settings_quick_suggest_vim_name,
    settings_quick_suggest_vim_description,
    // 自分で登録するスニペットの prefix ＋ Tab の設定の行（#2264・`features=snippettab` と
    // `features=snippettabvim`）。
    settings_snippet_tab_name,
    settings_snippet_tab_description,
    settings_snippet_tab_vim_name,
    settings_snippet_tab_vim_description,
    // 補完の確定の自動の import の設定の行（#2266・`features=autoimport`）。
    settings_auto_import_name,
    settings_auto_import_description,
    // 外で変わったファイルの読み直しの設定の行（#2327・ADR 0202 の決定 8・`features=autoread`）。
    settings_autoread_name,
    settings_autoread_description,
    // showcmd の設定の行（#2356・`features=showcmd`・`:set showcmd`）。
    settings_show_command_name,
    settings_show_command_description,
    // Emmet の鍵の設定の行（#2366・ADR 0201 の 2026-12-18 の追補・`features=emmet` `emmettab`
    // `emmetmarkdown` `emmetstrict` `emmetfirst`）。
    settings_emmet_name,
    settings_emmet_description,
    settings_emmet_tab_name,
    settings_emmet_tab_description,
    settings_emmet_markdown_name,
    settings_emmet_markdown_description,
    settings_emmet_strict_name,
    settings_emmet_strict_description,
    settings_emmet_first_name,
    settings_emmet_first_description,
    // 閉じタグの自動挿入の設定の行（#2419・ADR 0209 の決定 7・`features=closetag`）。
    settings_close_tag_name,
    settings_close_tag_description,
    // Emmet の鍵で広げる文書の設定の行（#2321 の段 2f・`emmetjsx` `emmetvue` `emmetsvelte`）。
    settings_emmet_jsx_name,
    settings_emmet_jsx_description,
    settings_emmet_vue_name,
    settings_emmet_vue_description,
    settings_emmet_svelte_name,
    settings_emmet_svelte_description,
    // 行コメントの記号の無い言語（plain と JSON）でコメントを切り替えようとした（#2150・ADR 0165 の
    // 追補 A4-3）。操作の名前と説明は操作の群（operation_refresh_explorer_description の後ろ）。
    notice_comment_language,
    // 通常モードの Ctrl+/ の結果が文書の上限を越える（#2150 のレビュー m1・ADR 0165 の追補 A7）。
    // {0} は上限の大きさ。
    notice_comment_too_large,
    // 選んだ文字を落とした（複写した）結果が文書の上限を越える（#2186・edits_fit の 1 本）。{0} は
    // 上限の大きさ。
    notice_text_drop_too_large,
    // 字下げを空白にする・Tab にする（#2231）の知らせ。変えた行の数（{0}）・変える行
    // が無い・変えた後の文書が上限（{0}）を超える。操作の名前と説明は操作の群（
    // operation_explorer_trash_description の後ろ）。
    notice_retab_changed,
    notice_retab_unchanged,
    notice_retab_too_large,
    // 状態を見るだけの Vim の一覧（#2193 の段 2）。Ctrl+P の一覧の記号 `"` `<` `>` `|` の名前
    // （`:reg` `:ju` `:changes` `:mes`）と、`:pwd` に答えるフォルダが無い（無題で root も無い）1
    // 行。
    palette_mark_registers,
    palette_mark_jumps,
    palette_mark_changes,
    palette_mark_messages,
    notice_no_working_folder,
    // 手で書くカスタマイズのファイル `.nibrc` の行の問題（ADR 0206 の決定 6・#2326）。文は
    // nibrc_problem_text が NibrcProblemKind ごとに選び、{0} {1} に打った名前・候補・上限・行を
    // 差し込む。
    nibrc_too_large,
    nibrc_hash_comment,
    nibrc_line_too_long,
    nibrc_invalid_text,
    nibrc_unknown_option,
    nibrc_unknown_option_candidate,
    nibrc_invalid_value,
    nibrc_unknown_theme,
    nibrc_unknown_theme_candidate,
    nibrc_unknown_key,
    nibrc_unknown_key_candidate,
    nibrc_long_lhs,
    nibrc_bad_leader,
    nibrc_empty_keys,
    nibrc_unwritable_mapping,
    nibrc_no_such_mapping,
    nibrc_document_value,
    nibrc_question,
    nibrc_syntax_command,
    nibrc_command,
    nibrc_range,
    nibrc_ex_failure,
    nibrc_overridden,
    nibrc_moving_value,
    nibrc_inert_option,
    nibrc_reserved_option,
    nibrc_refused_option,
    nibrc_fixed_option,
    nibrc_window_value,
    // 起動で `.nibrc` を読んだ後の 1 行（ADR 0206 の決定 6・#2373）。{0} は最初の誤りの行、{1} は
    // その行の文（nibrc_problem_text）か、ほかに飛ばした行の数（{2} がその行の文）。
    nibrc_skipped,
    nibrc_skipped_more,
    // 誤りが上限を超えて数だけ数えた側にしか無いとき（{0} は飛ばした行の数・#2373）。
    nibrc_skipped_count,
    // 在るのに読めない・UTF-16 か UTF-32 の BOM で始まる（#2373）。
    nibrc_unreadable,
    nibrc_wide_encoding,
    // 「カスタマイズを開く」の雛形の説明の 2 行（行の頭の `"` は nibrc_template が足す・#2443）と、
    // ホームのフォルダが分からず開けないときの 1 行。
    nibrc_template_intro,
    nibrc_template_comment,
    nibrc_no_place,
    // 誤りがあるので `.nibrc` の保存を断ったときの 1 行（#2472・ADR 0206 の 2026-12-25 の追補）。
    // {0} は誤りの数、{1} は行の番号の並び、{2} は最初の誤りの文。
    nibrc_refused,
    // 行の番号を持たない誤りだけのとき（{0} は誤りの数）と、ファイル全体の問題（{0} はその文）。
    nibrc_refused_count,
    nibrc_refused_file,
    // すべてのタブを書く道で残したタブ（{0} はファイル名）。
    notice_tab_nibrc_errors,
    // 誤りが残ったタブを閉じるときの問い（D175 の (5)・{0} はファイル名）とボタンの 2 つ。
    dialog_nibrc_errors_question,
    dialog_nibrc_button_fix,
    dialog_nibrc_button_discard,
    // 描画を失って閉じるとき、誤りが残った `.nibrc` を自動退避にも残せなかった（{0}
    // はファイル名）。
    dialog_nibrc_lost_question,
    // 変えた値を決めている `.nibrc` の行（{0}）を書き直せなかった・`.nibrc` を読めない・`:unmap` で
    // 外す割り当てを `.nibrc` の行（{0}）が決めている（#2200 の段 4）。
    nibrc_rewrite_kept,
    nibrc_rewrite_unreadable,
    nibrc_mapping_decided,
    // Zen の下の 1 行の行（#2322・ADR 0208 の決定 7・{0} は 1 から数えた行）。
    status_zen_line,
    // Zen の下の 1 行の右の字数（#2322・ADR 0208 の決定 7・{0} は改行を除くコードポイントの数）。
    status_zen_characters,
    // 同じファイルを別の綴りで開いた（#2352・ADR 0056 の 2026-12-18 の追補・{0} は既に開いている
    // タブの経路）。
    notice_same_file_open,
    // 設定の面の「Tab の幅」の行（#2463・settings.v9 の `tabstop`）。
    settings_tab_stop_name,
    settings_tab_stop_description,
    // 設定の面の「Vim のモードの鍵」の 2 行（#2476・settings.v9 の `vim_keys`）。Vim と Windows の
    // 2 つの名前は、問いの面のボタンと同じ文。
    settings_vim_keys_name,
    settings_vim_keys_description,
    settings_vim_keys_vim,
    settings_vim_keys_windows,
    settings_vim_keys_list_name,
    settings_vim_keys_list_description,
    settings_vim_keys_list_open,
    // Vim のモードを初めてオンにしたときの問いの面（#2476・ADR 0210）。表の行は
    // core::vim_key_rows の順で、鍵の名前は key_chord_label（訳さない）。
    vim_keys_title,
    vim_keys_description,
    vim_keys_column_key,
    vim_keys_column_vim,
    vim_keys_column_windows,
    vim_keys_lost,
    vim_keys_escape_asks,
    vim_keys_escape_keeps,
    vim_keys_ime,
    vim_keys_cut_vim,
    vim_keys_cut_windows,
    vim_keys_paste_vim,
    vim_keys_paste_windows,
    vim_keys_all_vim,
    vim_keys_all_windows,
    vim_keys_redo_vim,
    vim_keys_redo_windows,
    vim_keys_find_vim,
    vim_keys_find_windows,
    vim_keys_open_vim,
    vim_keys_open_windows,
    vim_keys_close_vim,
    vim_keys_close_windows,
    vim_keys_tab_vim,
    vim_keys_tab_windows,
    vim_keys_ime_vim,
    vim_keys_ime_windows,
    notice_ime_ignored,
    // タイプライターの音（ADR 0211・#2249）。設定の「編集」の節の 2 行・種類の 3
    // つの名前・音の入って いないビルドで `:set typewriter`
    // を打ったときと、音を鳴らす機器を開けなかったときの知らせ。
    settings_typewriter_name,
    settings_typewriter_description,
    settings_typing_sound_kind_name,
    settings_typing_sound_kind_description,
    settings_typing_sound_portable,
    settings_typing_sound_office,
    settings_typing_sound_electric,
    notice_typing_sound_absent,
    notice_typing_sound_unheard,
};

// 値の数（最後の値から数える・足し方の 1）。列の大きさはこの数で、static_assert
// が埋まりを守る。
inline constexpr std::size_t ui_message_count =
    std::to_underlying(UiMessage::notice_typing_sound_unheard) + 1U;
} // namespace nenenib::core
