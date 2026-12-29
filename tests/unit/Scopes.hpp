// 翻訳単位をまたいで呼ぶ検証の宣言（ADR 0042 決定 2）。scope の入口・契約・既定実行の入口と、
// 2 つの scope が共有する検証だけを置く。表は NibTests.cpp の 1 か所。
#pragma once

#include "../vim/VimFixture.hpp"

#include <string_view>

namespace nenenib::tests
{
void verify_body_layout_scope();
// GutterWidthTests.cpp（#1936・--body-layout から回す）
void verify_gutter_width_scope();
void verify_wrapped_view_scope();
void verify_edge_arrows_scope();
void verify_selection_arrows_scope();
void verify_vim_wrapped_scope();
void verify_vim_wrapped_contracts();
// UTF 検証と表示値/UTF-16の直接の境界（ADR 0086）。
void verify_utf8_scope();
// ADR 0122: 分割位置、EOF、未完列の所有と進捗の分岐。--utf8と既定実行が同じ契約を呼ぶ。
void verify_utf8_stream_contracts();

// ADR 0080: 判定済み所有値と、読み込み・改行索引の既存契約。
void verify_detected_text_contracts();
void verify_text_buffer_read_contracts();
void verify_document_read_contracts();

// Utf16Tests.cpp（長さの測定と既存変換の直接境界、ADR 0083）。
void verify_utf16_scope();
void verify_utf16_conversions();
// ADR 0085: 履歴の所有・単位の合成・分岐・保存境界。
void verify_edit_history_scope();

// ADR 0089: 記録した鍵列の所有・境界・snapshot 分岐。
void verify_vim_recorded_keys_scope();

// DisplayLineTests.cpp
void verify_display_line();
void verify_display_line_views();
void verify_display_line_scope();

// EditorDeliveryTests.cpp
void verify_delivery_contracts();

// TabsTests.cpp
void verify_tabs_contracts();
void verify_tabs_scope();
// タブとバッファの Ex と Ctrl-^ g<Tab>（#2191）。
void verify_tab_ex_contracts();
void verify_unwritten_document_contracts();
void verify_tab_drag_contracts();
// タブの札（#1789・ADR 0056 の #1789 の追補）。
void verify_tab_tip_contracts();
// TransientTabTests.cpp / TransientTabPropertyTests.cpp（#1397・ADR 0179 のプレビューのタブ）
void verify_transient_tab_contracts();
void verify_transient_tab_scope();
void verify_transient_tab_property_scope();
// SplitTests.cpp
void verify_split_contracts();
void verify_split_scope();
// SplitResizeTests.cpp
void verify_split_resize_contracts();
// PaneEmphasisTests.cpp（--split-resize が呼ぶ）
void verify_pane_emphasis_contracts();

// SessionTests.cpp
void verify_session_contracts();
void verify_session_scope();
// WindowPlacementTests.cpp（#2108・ADR 0199）。--session が呼ぶ。
void verify_window_placement_contracts();

// BookmarkTests.cpp
void verify_bookmarks_contracts();
void verify_bookmarks_scope();
// FolderBookmarkTests.cpp（#1978 の段 R1・ADR 0198）。候補と Ctrl+D は --command-palette、
// 付け外し・選ぶ・失敗・静かな道は --bookmarks が呼ぶ。
void verify_folder_bookmark_palette();
void verify_folder_bookmarks_contracts();
void verify_insert_completion_contracts();
void verify_insert_completion_scope();
// CompletionFaceTests.cpp（#1833・ADR 0190 の決定 5・補完の面の表と通常モードの道）
void verify_completion_face_contracts();
void verify_completion_face_scope();
// 契約 --completion-face の Vim の INSERT の側（#1845・VimInsertCompletionTests.cpp）。
void verify_vim_insert_completion();
// 契約 --completion-face の自動で開いた面の確定（#1971・CompletionConfirmTests.cpp）。
void verify_completion_confirm();
// SnippetStopsTests.cpp（#2258・補完のスニペットの穴埋め・--completion-face の中）
void verify_completion_snippets();
// 契約 --user-snippets（#2264・ADR 0205・UserSnippetReadTests.cpp の core の側と
// UserSnippetFlowTests.cpp の application の側）。
void verify_user_snippet_reading();
void verify_user_snippet_contracts();
// AdditionalEditsTests.cpp（#2266・補完の確定の追加の編集）。application の道は --completion-face、
// core の組み方（completion_edit_plan）は --lsp-answers の中。
void verify_completion_additional_edits();
void verify_completion_edit_plan();
// CompletionResolveTests.cpp（#2270・補完の確定の `completionItem/resolve`）。application の道は
// --completion-face、core の読みは --lsp-answers の中。
void verify_completion_resolve();
void verify_completion_resolve_reading();
// 契約 --completion-face のゴーストテキスト（#2137・GhostTextTests.cpp）。
void verify_ghost_text();
// ゴーストテキストの個別の場合（#2184 のレビュー 7・GhostTextCasesTests.cpp）。verify_ghost_text
// が呼ぶ。
void verify_ghost_text_cases();
// 契約 --completion-face の名前の打ち始めで開く面（#2257・QuickSuggestTests.cpp）。
void verify_quick_suggest();
// 契約 --completion-face のあいまいな絞り込み（#2328・CompletionFuzzyTests.cpp）。
void verify_completion_fuzzy();
// 契約 --completion-face の種類の印・当たった字・説明の欄（#2337・CompletionKindTests.cpp）。
void verify_completion_kinds();
// --lsp-answers の補完の項目の `documentation` の読み（#2337・CompletionKindTests.cpp）。
void verify_completion_documentation_reading();

// HistoryTests.cpp
void verify_history_contracts();
void verify_history_scope();

// DisplayTests.cpp（ADR 0140 の決定 2・3・5）
void verify_display_contracts();
void verify_display_scope();

// BackgroundWorkTests.cpp
void verify_background_work_contracts();
void verify_background_work_scope();
void verify_open_async_contracts();
void verify_open_async_scope();

// AutosaveTests.cpp
void verify_autosave_contracts();
void verify_autosave_scope();
// LastResortTests.cpp（#1625・最後の砦の計画と controller の口）
void verify_last_resort_contracts();
// AutosavePlanPropertyTests.cpp（#930・autosave_plan と clears_autosave の性質の試験）
void verify_autosave_plan_property_scope();
// AutosaveRestorePropertyTests.cpp（#1290・起動時の復元の性質の試験）
void verify_autosave_restore_property_scope();

// OperationsTests.cpp
void verify_operations_scope();
void verify_context_menu_scope();
// タブの右クリックのメニュー（#1790）。--context-menu の scope が続けて回す。
void verify_tab_menu_contracts();
// 表示言語の文の表と読む口（ADR 0123 の追補 2026-11-13・#1019 の T1a）。
void verify_ui_texts_scope();
// NibrcTests.cpp（手で書くカスタマイズのファイル `.nibrc` の段 1・#2326・ADR 0206）
void verify_nibrc_scope();
void verify_set_table_scope();
// NibrcRewriteTests.cpp（`.nibrc` の書き直しの契約と性質・--nibrc が続けて回す）
void verify_nibrc_rewrite_contracts();
void verify_nibrc_review_contracts();
// NibrcStartupTests.cpp（`.nibrc` の段 2・起動の 1 回の読み・#2373・--nibrc が続けて回す）
void verify_nibrc_startup_contracts();
// NibrcDiagnosticsTests.cpp（`.nibrc` の段 3a・開く操作とタブの診断・#2443・--nibrc が続けて回す）
void verify_nibrc_diagnostics_contracts();
// 保存の検査と断り・保存で効かせる（#2472・--nibrc が続けて回す）。
void verify_nibrc_save_contracts();
// 変えた値の行の書き直し（#2200 の段 4・--nibrc が続けて回す）。
void verify_nibrc_write_back_contracts();
// 表示言語の解決と切り替え（ADR 0123 の追補 2026-11-13・#1019 の T1b）。
void verify_ui_language_scope();
// FindReplaceTests.cpp
void verify_find_replace_scope();
// SubstitutePropertyTests.cpp（#1291・ADR 0174 の決定 7・置換の全件の性質）
void verify_substitute_property_scope();
// ExSubstituteTests.cpp（ADR 0168 の段 1・`:s` の族）
void verify_ex_substitute_scope();
void verify_substitute_confirm_scope();
void verify_ex_lines_scope();
// ExLinePlacesTests.cpp（#2320・`:k` `:ma` `:go` `:ce` `:le` `:ri` `:r`・`--ex-lines` の中で流す）
void verify_ex_line_places();
// ExSortTests.cpp（#2435・`:sort`・`--ex-lines` の中で流す）
void verify_ex_sort();
// ExAddressSearchTests.cpp（#2084・検索の番地・`--ex-lines` の中で流す）
void verify_ex_address_search();
// RetabTests.cpp（#2231・字下げを Tab ⇔ 空白に作り直す・`:retab`）
void verify_retab_scope();
// TabStopTests.cpp（#2463・Tab の幅と字下げの文書ごとの層）
void verify_tab_stop_scope();
void verify_vim_keys_question_scope();
// BlockPanesTests.cpp（#2243・2 枠で行をまたぐ編集のもう 1 つの枠）
void verify_block_panes_scope();
// OrdinaryIndentTests.cpp（#2250・通常モードの Tab / Shift+Tab / Backspace の字下げ）
void verify_ordinary_indent_scope();
// MatchParenTests.cpp（ADR 0164・matchparen）
void verify_matchparen_scope();
// MinimapTests.cpp（ADR 0171・ミニマップの段 1）
void verify_minimap_scope();
void verify_feature_costs_scope();
// CaretMotionTests.cpp（ADR 0192・#1933・キャレットの動きの純関数と設定）
void verify_caret_motion_scope();
// CaretSparkTests.cpp（ADR 0192 の追補・#1979・打ったときの粒・--caret-motion の中で回る）
void verify_caret_sparks_contracts();
void verify_indent_guides_scope();
// IndentGuidePathTests.cpp（ADR 0193・#1975 のレビュー・推し当ての道と窓の上限・--indent-guides
// の続き）
void verify_indent_guide_paths();
// InvisiblesTests.cpp（ADR 0193 の段 2・#1977・不可視文字の区間と印・`:set list`・設定の行・frame）
void verify_invisibles_scope();
// BracketColorsTests.cpp（ADR 0193 の段 3 の前半・#2093・括弧の深さ・遡りの相乗り・`:set
// bracketcolors`・設定の行・frame）
void verify_bracket_colors_scope();
// OutsideChangesTests.cpp（ADR 0202 の段 1・#2166・保存の前の確かめと読み直し）と
// ReloadSpanPropertyTests.cpp（読み直しの 1 区間の性質）。
void verify_outside_changes_scope();
// すべてのタブを書く `:wa` の族と操作「すべて保存」（#2202）。
void verify_write_tabs_scope();
void verify_same_file_scope();
// 段 2（#2327）。--outside-changes の中から呼ぶ。
void verify_outside_checks();
// 読み直しの仕上げ（#2537）。--outside-changes の中から呼ぶ。
void verify_reload_finish();
void verify_reload_span_property_scope();
// IdlePlayTests.cpp（ADR 0203 の段 1・#2205・起動画面を放置したときの遊びの演出）
void verify_idle_play_gate_scope();
void verify_idle_play_scene_scope();
void verify_idle_play_scope();
void verify_zen_scope();
void verify_settings_modal_scope();
void verify_settings_panel_scope();
// SettingsChoiceTests.cpp（#1926・選ぶ欄の一覧・`--settings-panel` から呼ぶ）
void verify_settings_choice_scope();
void verify_language_server_candidates_scope();
// MinimapPropertyTests.cpp（#1449・ミニマップを出したままの意図の列の性質の試験）
void verify_minimap_property_scope();
// MinimapPointerTests.cpp（#1371・ミニマップのクリックとドラッグ）
void verify_minimap_pointer_scope();

// GuideTests.cpp
void verify_guide_scope();
// ShowCommandTests.cpp（Vim の 'showcmd'・#2356・--showcmd）。
void verify_show_command_scope();

// LexerTests.cpp（#815・段 2 の ADR 0156 の決定 1〜6・lex_line）
void verify_lexer_scope();

// LexerPropertyTests.cpp（#868・ADR 0156 の決定 1〜6・14・字句器の不変量と生成した入力）
void verify_lexer_property_scope();
// TextBufferPropertyTests.cpp（#869・TextBuffer と EditHistory の std::string の模型との照合）
void verify_text_buffer_property_scope();
// EditHistoryPropertyTests.cpp（#1473・ADR 0180・履歴の塊の境と写す模型との照合）
void verify_edit_history_property_scope();
void verify_vim_change_mark_scope();
void verify_vim_insert_normal_scope();
void verify_vim_autoindent_scope();
void verify_saved_state_property_scope();
// ReplaySavePointTests.cpp（再生の中の :w の保存時点・ADR 0046 の追補）
void verify_fold_save_point_scope();

// VimPatternPropertyTests.cpp（#899・検索の pattern の parse と matched の性質の試験）
void verify_vim_pattern_property_scope();

// KeyMapTests.cpp（#1081・ADR 0176・Vim の map の表と設定の行の契約と性質）
void verify_key_map_scope();

// VimDeleteKeyTests.cpp（#1325・Vim モードの Delete キー `<Del>` の controller の道）
void verify_vim_delete_key_scope();

// JsonTests.cpp / JsonPropertyTests.cpp（#994・ADR 0160 の決定 4・core の JSON の契約と性質）
void verify_json_scope();
void verify_json_property_scope();
// LspFramesTests.cpp / LspMessagesTests.cpp（#994・ADR 0160 の決定 3・5・枠と JSON-RPC
// の対応と位置）
void verify_lsp_frames_scope();
void verify_lsp_messages_scope();
// LspFramesPropertyTests.cpp（#1291・ADR 0160 の決定 3・5・枠の分割と受信の性質）
void verify_lsp_frames_property_scope();
// LspDiagnosticsTests.cpp（#995・ADR 0161 の決定 2・3・4・8・診断の写しとずらしと行の区間）
void verify_lsp_diagnostics_scope();
void verify_diagnostic_jump_scope();
void verify_lsp_references_scope();
void verify_lsp_symbols_scope();
void verify_lsp_signature_scope();
void verify_lsp_formatting_scope();
// LspRenameTests.cpp（#2004・ADR 0194 の S7 a・WorkspaceEdit の土台と名前の変更）
void verify_lsp_rename_scope();
// LspCodeActionTests.cpp（#2005・ADR 0194 の S7 b・クイックフィックスと workspace/applyEdit）
void verify_lsp_code_action_scope();
// LspAnswersTests.cpp（#1825・ADR 0190 の決定 4・答えの読み 3 本と URI → パス）
void verify_lsp_answers_scope();
// LspSnippetTests.cpp（#2258・スニペットの文法と場所のずれ・--lsp-answers の中）
void verify_lsp_snippets();
void verify_lsp_sync_property_scope();
// LanguageServerTests.cpp（#994・controller の配線と寿命・`:set lsp`・替え玉のサーバー）
void verify_language_server_contracts();
// 席の部分（LanguageServerSlotTests.cpp・LSP 段 S2）。verify_language_server_contracts から呼ぶ。
void verify_language_server_slots();
// 席の共有の部分（LanguageServerShareTests.cpp・#1952）。verify_language_server_slots から呼ぶ。
void verify_language_server_shares();
// 記録と進み具合の部分（LanguageServerLogTests.cpp・LSP 段 S8）。verify_language_server_contracts
// から呼ぶ。
void verify_language_server_log();
void verify_language_server_scope();

// UtfPropertyTests.cpp / PrintPagesPropertyTests.cpp / ShellRegistrationPropertyTests.cpp（#1289・
// UTF の往復・印刷の改ページ・エクスプローラーへの登録の計画の性質の試験）
void verify_utf_property_contracts();
void verify_utf_property_scope();
void verify_print_pages_property_scope();
void verify_shell_registration_property_scope();

// TitleBarLayoutPropertyTests.cpp（#929・タブの帯の配置と hit test の一致の性質の試験）
void verify_title_bar_layout_property_scope();

// GridCellsPropertyTests.cpp（#936・格子の升と GridCells の素朴な歩きとの照合の性質の試験）
void verify_grid_cells_property_scope();
// TabsPropertyTests.cpp（#935・複数タブの状態と使った順と行き先の性質の試験）
void verify_tabs_property_scope();
// ExplorerTreeTests.cpp / ExplorerLayoutTests.cpp（ADR 0162 の決定 1・2・9）。
void verify_explorer_tree_scope();
void verify_explorer_layout_scope();
void verify_explorer_contracts();
void verify_explorer_scope();
void verify_explorer_files_contracts();
void verify_explorer_files_scope();
void verify_explorer_rename_language_servers();
// EditingPropertyTests.cpp（#955・通常モードの編集の意図の列の性質の試験）
void verify_editing_property_scope();
// ControllerMixedPropertyTests.cpp（#1288・controller に混ぜた意図の列の性質の試験）
void verify_controller_mixed_property_scope();

// SyntaxTests.cpp（#816・ADR 0156 の決定 7〜10・14・見えている行の色の区間）
void verify_syntax_scope();

// SyntaxCachePropertyTests.cpp（#923・構文の色の覚えがランダムな編集と移動の後も基準と一致する）
void verify_syntax_cache_property_scope();

// MarkdownTests.cpp（ADR 0151 の決定 5〜8・parse_markdown）
void verify_markdown_scope();

// HtmlToMarkdownTests.cpp（ADR 0157 の決定 5〜7・markdown_from_html）
void verify_html_markdown_scope();

// MarkdownPropertyTests.cpp（#871・parse_markdown と markdown_from_html の性質の試験）
void verify_markdown_property_scope();

// DetectedTextPropertyTests.cpp（#898・DetectedText の判定と復号・保存の往復の性質の試験）
void verify_detected_text_property_scope();

// PaletteMatchPropertyTests.cpp（#912・照合の核の速道とコードポイントの道の突き合わせ）
void verify_palette_match_property_scope();

// CommandMatchPropertyTests.cpp（#947・Ctrl+P の絞り込み listed_positions と続きの照合の性質）
void verify_command_match_property_scope();

// RichPasteTests.cpp（ADR 0157・貼り方は文書の言語とクリップボードの HTML で決まる）
void verify_rich_paste_contracts();

// LanguageTests.cpp（ADR 0154・文書の言語）
void verify_language_scope();

// PreviewTests.cpp（ADR 0155・Markdown のプレビューの application の側）
void verify_preview_contracts();
void verify_preview_scope();
void verify_preview_image_contracts();
void verify_preview_image_scope();

// PreviewTaskTests.cpp（ADR 0155 の追補 24〜26・タスクリストの切り替えの application の側）
void verify_preview_task_scope();
void verify_link_card_scope();
// PreviewTableScrollTests.cpp（#1883・施主決定 D107・広い表の横の送り）
void verify_preview_table_scope();
// PreviewScrollTests.cpp（#1894・プレビューの縦の送りを要素の中まで画素で）
void verify_preview_scroll_scope();
void verify_language_root_scope();

// PointerTests.cpp（#1250・本文のダブルクリックの語とトリプルクリックの行・通常の選択と Vim の
// VISUAL）
void verify_pointer_scope();
void verify_vim_mouse_scope();

// TextDragTests.cpp（#2186 の段 1・選んだ文字をマウスで掴んで動かす・意図の列とバイト列と undo）
void verify_text_drag_scope();

// PreviewFullTests.cpp（ADR 0155 の改訂 15〜17・20・全面プレビューの見せ方と鍵の振り分け）
void verify_preview_full_scope();

// StartScreenTests.cpp（ADR 0172・#1018 の段 1・起動画面の条件と鍵と 1 回の読み）
void verify_start_screen_scope();

// ExitPlanTests.cpp（ADR 0133）
void verify_exit_plan_scope();

// VimDotTests.cpp
void verify_vim_dot_contracts();
void verify_vim_dot_scope();

// VimMacroTests.cpp
void verify_vim_register_snapshot_contracts();
void verify_vim_macro_contracts();
void verify_vim_macro_scope();
// VimRandomKeyTests.cpp（Issue #870・ランダムな鍵列の堅牢性）
void verify_vim_random_scope();

// VimWindowTests.cpp（ADR 0148 の決定 7）
void verify_vim_window_contracts();
void verify_vim_window_scope();
void verify_vim_view_scope();

// VimClipboardTests.cpp
void verify_vim_clipboard_contracts();
void verify_vim_clipboard_scope();

// VimSearchSnapshotTests.cpp
void verify_vim_search_snapshot_contracts();
// SearchOffsetTests.cpp（#2469・検索の区切り・足し・`;` の連なり・`--vim-search` の中で流す）
void verify_search_offset();
// VimMatchCycleTests.cpp（#2469・巨大な回数の検索が歩く数・`--vim-search` の中で流す）
void verify_vim_match_cycle();

// VimSearchTests.cpp
void verify_vim_search_contracts();
void verify_vim_search_scope();

// VimSearchHighlightTests.cpp
void verify_vim_search_highlight_contracts();
void verify_vim_search_highlight_scope();

// VimSearchIncrementalTests.cpp
void verify_vim_search_incremental_contracts();
void verify_vim_search_incremental_scope();

// VimTextObjectTests.cpp
void verify_vim_text_object_contracts();
void verify_vim_text_object_scope();

// VimMarkTests.cpp
void verify_vim_mark_contracts();
// VimMarkListTests.cpp（#1932・ADR 0197 の段 M1・マークの一覧と :delmarks）
void verify_vim_mark_list_contracts();
void verify_vim_view_list_contracts();
void verify_vim_mark_scope();

// VimEasyMotionTests.cpp
void verify_vim_easymotion_contracts();
void verify_vim_easymotion_property_scope();

// VimEasyMotionInputTests.cpp
void verify_vim_easymotion_input_contracts();

// VimReplaceTests.cpp
void verify_vim_replace_contracts();
void verify_vim_replace_scope();

// VimVisualYankTests.cpp
void verify_vim_visual_yank_scope();

// VimVisualWantedTests.cpp
void verify_vim_visual_wanted_contracts();
void verify_vim_visual_wanted_scope();

// VimOpenLineTests.cpp
void verify_open_line_round_trip(std::string_view initial, std::string_view keys,
                                 std::string_view expected);
void verify_vim_open_line_movement();
void verify_vim_open_line_fixtures();
void verify_vim_open_line_capacity();
void verify_vim_open_line_external_input();
void verify_vim_open_line_external_edit();
void verify_vim_interrupt_discards();
void verify_vim_open_line_contracts();
void verify_vim_open_line_scope();

// VimEndOfLineTests.cpp
void verify_vim_eol_contracts();
void verify_vim_eol_scope();

// VimOpenLineExternalTests.cpp
void verify_vim_open_line_external_scope();

// VimOpenLineRecoveryTests.cpp
void verify_vim_open_line_recovery();

// VimCharacterSearchTests.cpp
void verify_vim_character_search_waiting();
void verify_vim_character_search_contracts();
void verify_vim_character_search_scope();

// VimLineJumpTests.cpp
void verify_vim_line_jump_waiting();
void verify_vim_line_jump_continuations();
void verify_vim_line_jump_operator_undo();
void verify_vim_line_jump_contracts();
void verify_vim_line_jump_scope();

// VimLineJumpRecoveryTests.cpp
void verify_vim_line_jump_recovery();

// VimCharacterBoundaryTests.cpp
void verify_vim_character_contracts();
void verify_vim_character_scope();

// VimExternalCaretTests.cpp
void verify_vim_external_caret();

// VimWindowPathTests.cpp
void verify_vim_window_path();

// VimFixtureWindowPathTests.cpp
void verify_vim_fixture_window_path_sample();
void verify_vim_fixture_window_path_all();

// VimCaseTests.cpp
void verify_vim_case_contracts();
void verify_vim_case_scope();
void verify_vim_number_property_scope();

// VimVirtualColumnTests.cpp
void verify_vim_virtual_column_contracts();
void verify_vim_virtual_column_scope();

// UserThemeSelectionTests.cpp
void verify_user_theme_selection();

// UserThemeValuesTests.cpp
void verify_user_theme_values();

// CommandPaletteTests.cpp
void verify_command_palette();

// ExSettingsTests.cpp
void verify_ex_settings();

// ExWhichWrapTests.cpp（verify_ex_settings が呼ぶ・#2213）
void verify_ex_which_wrap();
void verify_ex_command_names();
void verify_ex_soft_tab();
void verify_ex_window_recheck();

// ExFileTests.cpp
void verify_ex_files_contracts();
void verify_ex_files_scope();

// VimVisualBlockTests.cpp
void verify_vim_block_contracts();
void verify_vim_block_scope();

// OrdinaryCharacterTests.cpp
void verify_ordinary_character_contracts();
void verify_ordinary_character_scope();
void verify_ordinary_word_contracts();

// CoreTests.cpp
void verify_buffer_scope();
// NewlineIndexTests.cpp
void verify_newline_index_scope();

// VirtualColumnIndexTests.cpp / GridLineTests.cpp（ADR 0140・ADR 0139・#544）
void verify_virtual_column_index_scope();
void verify_grid_line_scope();
void verify_caret_movement_contracts();
void verify_display_text_accepts_ascii();
void verify_history_coalescing();
void verify_history_absorbing();
void verify_palette();
void verify_text_and_caret();
void verify_look();
void verify_status_items_scope();
void verify_theme_scope();
void verify_file_path_scope();

// ApplicationTests.cpp
void verify_frame_selection_scope();
void verify_document_save_contracts();
void verify_application_scope();
void verify_editor_state();
void verify_controller_intents();

// ExDocumentTests.cpp
void verify_ex_document_contracts();
void verify_ex_document_scope();

// ExWritePathTests.cpp
void verify_ex_write_path_contracts();

// ExRandomInputTests.cpp（Issue #911・Ex と検索の入力行のランダムな文字列の堅牢性）
void verify_ex_random_scope();

// InputLineLimitTests.cpp（#1568・入力行の上限とあふれた行の確定）
void verify_input_line_limit_scope();
void verify_input_line_property_scope();

// ProjectSearchTests.cpp（#1003・ADR 0167 の決定 3・7 のプロジェクトの全文検索の core）
void verify_project_search_contracts();
// ProjectSearchControllerTests.cpp（#1003 段 G2・ADR 0167 の決定 1・2・4・5・7 の application）
void verify_project_search_controller_contracts();
// FinderLayoutTests.cpp（#1785・ADR 0189 の段 P1 のプレビュー欄の置き方・切り替え・設定・開いている
// タブの窓）
void verify_finder_layout_contracts();
// FinderPreviewTests.cpp（#1793・ADR 0189 の段 P2 の開いていないファイルの窓の port と保持）
void verify_finder_preview_contracts();

// CommandLineEditTests.cpp（#1550・#1643・Vim の入力行の c_CTRL-U / c_CTRL-W と `/` の Tab）
void verify_command_line_edit_scope();
// CommandLineKeysTests.cpp（#2192・Ctrl-R・Ctrl-B Ctrl-E・Ctrl-P Ctrl-N・語の左右。上の scope
// が呼ぶ）
void verify_command_line_keys();

// VimRepeatExTests.cpp（#2192 の段 B・`@:` と読むだけの `":`・Vim 9.1 を手で測った表）
void verify_vim_repeat_ex_scope();
// VimReadOnlyRegisterTests.cpp（#769・読むだけの `".` `"/` `"%` と `q"`・fixture にできない形）
void verify_vim_readonly_registers_scope();

// BellTests.cpp
void verify_bell_contracts();

// TypingSoundTests.cpp（ADR 0211・タイプライターの音の判断と `features=` の名前・替え玉）
void verify_typing_sound_contracts();

// ClockTests.cpp（ADR 0175・F5 の日時の挿入）
void verify_clock_contracts();

// EmmetTests.cpp（#2138・ADR 0201・Emmet の省略記法の展開）
void verify_emmet_contracts();
// EmmetStopsTests.cpp（#2321 の段 2a・展開の後の跳び先・--emmet の中）
void verify_emmet_stops();
// EmmetVimKeyTests.cpp（#2321 の段 2c・Vim の INSERT の `Ctrl+Y ,`・--emmet の中）
void verify_emmet_vim_key();
// EmmetTabTests.cpp（#2366・#2321 の段 2b・通常モードの Tab と Ctrl+E・--emmet の中）
void verify_emmet_tab();
// EmmetJsxTests.cpp（#2321 の段 2f・JSX・TSX・Vue・Svelte・--emmet の中）
void verify_emmet_jsx();
// EmmetFormTests.cpp（#2431・上流と同じにした記法・--emmet の中）
void verify_emmet_forms();
// EmmetWrapTests.cpp と EmmetWrapCommandTests.cpp（#2473・#2321 の段 2d・選択を包む・--emmet の中）
void verify_emmet_wrap();
void verify_emmet_wrap_command();

// ClosingTagTests.cpp（#2128 の段 2・ADR 0209・閉じタグを入れるかの純関数と Emmet と共用の読み）
void verify_closing_tag_contracts();
// ClosingTagOrdinaryTests.cpp（#2419・#2128 の段 3・通常モードの閉じタグ・--closing-tag の中）
void verify_closing_tag_ordinary();
// ClosingTagVimTests.cpp（#2429・#2128 の段 4・Vim の INSERT の閉じタグ・--closing-tag の中）
void verify_closing_tag_vim();

// CommentTests.cpp（#2150・#1000・ADR 0165 の追補・行コメントの切り替え）
void verify_comment_contracts();

// DocumentFormatTests.cpp（ADR 0010 の追補 #1049・保存の文字コードと改行を選ぶ）
void verify_document_format_contracts();
// PrintTests.cpp（ADR 0177・印刷の頁割りと PrintPort と :hardcopy）
void verify_print_contracts();

// ShellRegistrationTests.cpp（ADR 0178・エクスプローラーへの登録）
void verify_shell_registration_contracts();

// VersionInfoTests.cpp（施主決定 D90・バージョン情報と :version）
void verify_version_info_contracts();

// WslPlacesTests.cpp（ADR 0162 の追補 #1450・フォルダ選びの箱の WSL の場所）
void verify_wsl_places_scope();
void verify_entry_names_scope();

// VimEngineTests.cpp
void verify_vim_fixture(const VimFixture &fixture);
void verify_vim_insert_undo_unit();
void verify_vim_change_undo_unit();
void verify_vim_insert_motion_breaks_the_unit();
void verify_vim_put_line_endings();
void verify_vim_crlf();
void verify_vim_step_edges();
void verify_vim_viewport_mode_edges();
void verify_vim_insert_page_move_breaks_undo();
void verify_vim_visual_step_edges();
void verify_vim_engine();
} // namespace nenenib::tests
