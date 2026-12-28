// core / application だけを対象にした単体テスト（QLT-013）。OS 資源には触れない。
// --coverage-negative は失敗系を全部省く。その実行が QLT-009 の閾値で落ちることが反例である。
// 時間は測らない（<chrono> は ARC-007 でここに書けない）。1 MB と 1
// 万行は「終わること」だけを見る。
#include "Scopes.hpp"
#include "TestSupport.hpp"

#include <array>
#include <cstdio>
#include <string_view>
#include <utility>

namespace nenenib::tests
{
namespace
{
// 既定実行（引数なし）が回す scope 専用の契約。selector は「その scope だけを速く回す」絞り込みで、
// 契約そのものは既定実行にも載る（Issue #97）。新しい scope を足したら、下の selector の表と対に
// してここへも 1 行足す。fixture の再生は verify_vim_fixtures が全件行うので、ここには載せない。
// 契約を持たない scope（--vim-visual-yank）と、既に載っている契約を別の切り口で束ねただけの scope
// （--vim-open-line-external / --vim-open-line-recovery / --vim-line-jump-recovery）は出てこない。
// 既定実行を 10 秒を超えて延ばす重い scope は載せず、CTest の
// nib_unit_scopes（--every-scope）で回す。 載せていない物: --minimap-property（Debug で約 28
// 秒・#2013 の実測）と --vim-window-path-all （全件版・見本版の --vim-fixture-window-path
// が載っている）。 表は関数の外に置く（CPP-012・関数長の上限は表の行を数えない形で守る）。
constexpr std::array<std::pair<std::string_view, void (*)()>, 182> contracts{{
    {"--vim-wrapped", verify_vim_wrapped_contracts},
    {"--wrapped-view", verify_wrapped_view_scope},
    {"--edge-arrows", verify_edge_arrows_scope},
    {"--selection-arrows", verify_selection_arrows_scope},
    {"--vim-dot", verify_vim_dot_contracts},
    {"--vim-register-snapshot", verify_vim_register_snapshot_contracts},
    {"--vim-macro", verify_vim_macro_contracts},
    {"--vim-random", verify_vim_random_scope},
    {"--vim-window", verify_vim_window_contracts},
    {"--vim-view", verify_vim_view_scope},
    {"--vim-clipboard", verify_vim_clipboard_contracts},
    {"--vim-search", verify_vim_search_contracts},
    {"--vim-search-highlight", verify_vim_search_highlight_contracts},
    {"--vim-search-incremental", verify_vim_search_incremental_contracts},
    {"--vim-text-objects", verify_vim_text_object_contracts},
    {"--vim-replace", verify_vim_replace_contracts},
    {"--vim-marks", verify_vim_mark_contracts},
    {"--vim-easymotion", verify_vim_easymotion_contracts},
    {"--vim-easymotion-property", verify_vim_easymotion_property_scope},
    {"--vim-easymotion-input", verify_vim_easymotion_input_contracts},
    {"--vim-visual-wanted", verify_vim_visual_wanted_contracts},
    {"--vim-open-lines", verify_vim_open_line_contracts},
    {"--vim-eol", verify_vim_eol_contracts},
    {"--vim-character-search", verify_vim_character_search_contracts},
    {"--vim-line-jumps", verify_vim_line_jump_contracts},
    {"--vim-virtual-column", verify_vim_virtual_column_contracts},
    {"--vim-characters", verify_vim_character_contracts},
    {"--vim-fixture-window-path", verify_vim_fixture_window_path_sample},
    {"--vim-case", verify_vim_case_contracts},
    {"--vim-visual-block", verify_vim_block_contracts},
    {"--tabs", verify_tabs_contracts},
    {"--tab-tip", verify_tab_tip_contracts},
    {"--tab-ex", verify_tab_ex_contracts},
    {"--unwritten-document", verify_unwritten_document_contracts},
    {"--tab-drag", verify_tab_drag_contracts},
    {"--split", verify_split_contracts},
    {"--session", verify_session_contracts},
    {"--history", verify_history_contracts},
    {"--bookmarks", verify_bookmarks_contracts},
    {"--insert-completion", verify_insert_completion_contracts},
    {"--completion-face", verify_completion_face_contracts},
    {"--user-snippets", verify_user_snippet_contracts},
    {"--background-work", verify_background_work_contracts},
    {"--open-async", verify_open_async_contracts},
    {"--language-server", verify_language_server_contracts},
    {"--autosave", verify_autosave_contracts},
    {"--last-resort", verify_last_resort_contracts},
    {"--autosave-plan-property", verify_autosave_plan_property_scope},
    {"--autosave-restore-property", verify_autosave_restore_property_scope},
    {"--ex-files", verify_ex_files_contracts},
    {"--ordinary-characters", verify_ordinary_character_contracts},
    {"--ordinary-words", verify_ordinary_word_contracts},
    {"--ex-document", verify_ex_document_contracts},
    {"--ex-write-path", verify_ex_write_path_contracts},
    {"--ex-random", verify_ex_random_scope},
    {"--bell", verify_bell_contracts},
    {"--typing-sound", verify_typing_sound_contracts},
    {"--clock", verify_clock_contracts},
    {"--emmet", verify_emmet_contracts},
    {"--closing-tag", verify_closing_tag_contracts},
    {"--comment", verify_comment_contracts},
    {"--document-format", verify_document_format_contracts},
    {"--print", verify_print_contracts},
    {"--shell-registration", verify_shell_registration_contracts},
    {"--version-info", verify_version_info_contracts},
    {"--operations", verify_operations_scope},
    {"--context-menu", verify_context_menu_scope},
    {"--ui-texts", verify_ui_texts_scope},
    {"--nibrc", verify_nibrc_scope},
    {"--set-table", verify_set_table_scope},
    {"--ui-language", verify_ui_language_scope},
    {"--guide", verify_guide_scope},
    {"--showcmd", verify_show_command_scope},
    {"--exit-plan", verify_exit_plan_scope},
    {"--virtual-columns", verify_virtual_column_index_scope},
    {"--grid-line", verify_grid_line_scope},
    {"--display", verify_display_contracts},
    {"--markdown", verify_markdown_scope},
    {"--language", verify_language_scope},
    {"--preview", verify_preview_contracts},
    {"--preview-image", verify_preview_image_contracts},
    {"--preview-task", verify_preview_task_scope},
    {"--link-card", verify_link_card_scope},
    {"--pointer", verify_pointer_scope},
    {"--vim-mouse", verify_vim_mouse_scope},
    {"--text-drag", verify_text_drag_scope},
    {"--preview-full", verify_preview_full_scope},
    {"--start-screen", verify_start_screen_scope},
    {"--lexer", verify_lexer_scope},
    {"--lexer-property", verify_lexer_property_scope},
    {"--html-markdown", verify_html_markdown_scope},
    {"--markdown-property", verify_markdown_property_scope},
    {"--detected-text-property", verify_detected_text_property_scope},
    {"--rich-paste", verify_rich_paste_contracts},
    {"--syntax", verify_syntax_scope},
    {"--syntax-cache-property", verify_syntax_cache_property_scope},
    {"--text-buffer-property", verify_text_buffer_property_scope},
    {"--edit-history-property", verify_edit_history_property_scope},
    {"--vim-change-mark", verify_vim_change_mark_scope},
    {"--vim-insert-normal", verify_vim_insert_normal_scope},
    {"--vim-autoindent", verify_vim_autoindent_scope},
    {"--saved-state-property", verify_saved_state_property_scope},
    {"--fold-save-point", verify_fold_save_point_scope},
    {"--vim-pattern-property", verify_vim_pattern_property_scope},
    {"--title-bar-layout-property", verify_title_bar_layout_property_scope},
    {"--grid-cells-property", verify_grid_cells_property_scope},
    {"--tabs-property", verify_tabs_property_scope},
    {"--transient-tab", verify_transient_tab_contracts},
    {"--transient-tab-property", verify_transient_tab_property_scope},
    {"--explorer-tree", verify_explorer_tree_scope},
    {"--explorer-layout", verify_explorer_layout_scope},
    {"--wsl-places", verify_wsl_places_scope},
    {"--entry-names", verify_entry_names_scope},
    {"--explorer", verify_explorer_contracts},
    {"--explorer-files", verify_explorer_files_contracts},
    {"--palette-match-property", verify_palette_match_property_scope},
    {"--command-match-property", verify_command_match_property_scope},
    {"--vim-number-property", verify_vim_number_property_scope},
    {"--editing-property", verify_editing_property_scope},
    {"--controller-mixed-property", verify_controller_mixed_property_scope},
    {"--json", verify_json_scope},
    {"--json-property", verify_json_property_scope},
    {"--lsp-frames", verify_lsp_frames_scope},
    {"--lsp-messages", verify_lsp_messages_scope},
    {"--lsp-frames-property", verify_lsp_frames_property_scope},
    {"--lsp-diagnostics", verify_lsp_diagnostics_scope},
    {"--lsp-answers", verify_lsp_answers_scope},
    {"--lsp-sync-property", verify_lsp_sync_property_scope},
    {"--key-map", verify_key_map_scope},
    {"--vim-del", verify_vim_delete_key_scope},
    {"--find-replace", verify_find_replace_scope},
    {"--substitute-property", verify_substitute_property_scope},
    {"--ex-substitute", verify_ex_substitute_scope},
    {"--substitute-confirm", verify_substitute_confirm_scope},
    {"--ex-lines", verify_ex_lines_scope},
    {"--retab", verify_retab_scope},
    {"--tab-stop", verify_tab_stop_scope},
    {"--vim-keys-question", verify_vim_keys_question_scope},
    {"--block-panes", verify_block_panes_scope},
    {"--ordinary-indent", verify_ordinary_indent_scope},
    {"--matchparen", verify_matchparen_scope},
    {"--minimap", verify_minimap_scope},
    {"--feature-costs", verify_feature_costs_scope},
    {"--settings-modal", verify_settings_modal_scope},
    {"--settings-panel", verify_settings_panel_scope},
    {"--minimap-pointer", verify_minimap_pointer_scope},
    {"--utf-property", verify_utf_property_contracts},
    {"--print-pages-property", verify_print_pages_property_scope},
    {"--shell-registration-property", verify_shell_registration_property_scope},
    {"--input-line-limit", verify_input_line_limit_scope},
    {"--command-line-edit", verify_command_line_edit_scope},
    {"--vim-repeat-ex", verify_vim_repeat_ex_scope},
    {"--vim-readonly-registers", verify_vim_readonly_registers_scope},
    {"--project-search", verify_project_search_contracts},
    {"--project-search-controller", verify_project_search_controller_contracts},
    {"--finder-layout", verify_finder_layout_contracts},
    {"--finder-preview", verify_finder_preview_contracts},
    {"--preview-table", verify_preview_table_scope},
    {"--preview-scroll", verify_preview_scroll_scope},
    {"--language-root", verify_language_root_scope},
    {"--diagnostic-jump", verify_diagnostic_jump_scope},
    {"--split-resize", verify_split_resize_contracts},
    {"--language-server-candidates", verify_language_server_candidates_scope},
    {"--caret-motion", verify_caret_motion_scope},
    {"--lsp-references", verify_lsp_references_scope},
    {"--lsp-symbols", verify_lsp_symbols_scope},
    {"--lsp-signature", verify_lsp_signature_scope},
    {"--indent-guides", verify_indent_guides_scope},
    {"--lsp-formatting", verify_lsp_formatting_scope},
    {"--input-line-property", verify_input_line_property_scope},
    {"--lsp-rename", verify_lsp_rename_scope},
    {"--lsp-code-action", verify_lsp_code_action_scope},
    {"--invisibles", verify_invisibles_scope},
    {"--bracket-colors", verify_bracket_colors_scope},
    {"--outside-changes", verify_outside_changes_scope},
    {"--write-tabs", verify_write_tabs_scope},
    {"--reload-span-property", verify_reload_span_property_scope},
    {"--idle-play-gate", verify_idle_play_gate_scope},
    {"--idle-play-scene", verify_idle_play_scene_scope},
    {"--idle-play", verify_idle_play_scope},
    {"--zen", verify_zen_scope},
    {"--same-file", verify_same_file_scope},
}};

void verify_vim_scope_contracts()
{
    for (const auto &scope : contracts)
    {
        scope.second();
    }
}

void verify_file_text_scope()
{
    verify_detected_text_contracts();
    verify_text_buffer_read_contracts();
    verify_document_read_contracts();
}

constexpr std::array<std::pair<std::string_view, void (*)()>, 207> scopes{{
    {"--body-layout", verify_body_layout_scope},
    {"--vim-wrapped", verify_vim_wrapped_scope},
    {"--wrapped-view", verify_wrapped_view_scope},
    {"--edge-arrows", verify_edge_arrows_scope},
    {"--selection-arrows", verify_selection_arrows_scope},
    {"--utf8", verify_utf8_scope},
    {"--status-items", verify_status_items_scope},
    {"--file-path", verify_file_path_scope},
    {"--buffer-range", verify_buffer_scope},
    {"--newline-index", verify_newline_index_scope},
    {"--file-text", verify_file_text_scope},
    {"--file-save", verify_document_save_contracts},
    {"--vim-recorded-keys", verify_vim_recorded_keys_scope},
    {"--edit-history", verify_edit_history_scope},
    {"--application", verify_application_scope},
    {"--frame-selection", verify_frame_selection_scope},
    {"--utf16", verify_utf16_scope},
    {"--display-line", verify_display_line_scope},
    {"--vim-dot", verify_vim_dot_scope},
    {"--vim-register-snapshot", verify_vim_register_snapshot_contracts},
    {"--vim-macro", verify_vim_macro_scope},
    {"--vim-random", verify_vim_random_scope},
    {"--vim-window", verify_vim_window_scope},
    {"--vim-view", verify_vim_view_scope},
    {"--vim-clipboard", verify_vim_clipboard_scope},
    {"--vim-search", verify_vim_search_scope},
    {"--vim-search-highlight", verify_vim_search_highlight_scope},
    {"--vim-search-incremental", verify_vim_search_incremental_scope},
    {"--vim-text-objects", verify_vim_text_object_scope},
    {"--vim-replace", verify_vim_replace_scope},
    {"--vim-marks", verify_vim_mark_scope},
    {"--vim-easymotion", verify_vim_easymotion_contracts},
    {"--vim-easymotion-property", verify_vim_easymotion_property_scope},
    {"--vim-easymotion-input", verify_vim_easymotion_input_contracts},
    {"--vim-visual-yank", verify_vim_visual_yank_scope},
    {"--vim-visual-wanted", verify_vim_visual_wanted_scope},
    {"--vim-open-lines", verify_vim_open_line_scope},
    {"--vim-eol", verify_vim_eol_scope},
    {"--vim-open-line-external", verify_vim_open_line_external_scope},
    {"--vim-open-line-recovery", verify_vim_open_line_recovery},
    {"--vim-character-search", verify_vim_character_search_scope},
    {"--vim-line-jumps", verify_vim_line_jump_scope},
    {"--vim-line-jump-recovery", verify_vim_line_jump_recovery},
    {"--vim-virtual-column", verify_vim_virtual_column_scope},
    {"--vim-characters", verify_vim_character_scope},
    {"--vim-fixture-window-path", verify_vim_fixture_window_path_sample},
    {"--vim-window-path-all", verify_vim_fixture_window_path_all},
    {"--vim-case", verify_vim_case_scope},
    {"--themes", verify_theme_scope},
    {"--user-theme-selection", verify_user_theme_selection},
    {"--user-theme-values", verify_user_theme_values},
    {"--command-palette", verify_command_palette},
    {"--ex-settings", verify_ex_settings},
    {"--ex-files", verify_ex_files_scope},
    {"--ordinary-characters", verify_ordinary_character_scope},
    {"--ordinary-words", verify_ordinary_word_contracts},
    {"--ex-document", verify_ex_document_scope},
    {"--ex-write-path", verify_ex_write_path_contracts},
    {"--ex-random", verify_ex_random_scope},
    {"--bell", verify_bell_contracts},
    {"--typing-sound", verify_typing_sound_contracts},
    {"--clock", verify_clock_contracts},
    {"--emmet", verify_emmet_contracts},
    {"--closing-tag", verify_closing_tag_contracts},
    {"--comment", verify_comment_contracts},
    {"--document-format", verify_document_format_contracts},
    {"--print", verify_print_contracts},
    {"--shell-registration", verify_shell_registration_contracts},
    {"--version-info", verify_version_info_contracts},
    {"--vim-visual-block", verify_vim_block_scope},
    {"--tabs", verify_tabs_scope},
    {"--tab-tip", verify_tab_tip_contracts},
    {"--tab-ex", verify_tab_ex_contracts},
    {"--unwritten-document", verify_unwritten_document_contracts},
    {"--tab-drag", verify_tab_drag_contracts},
    {"--split", verify_split_scope},
    {"--session", verify_session_scope},
    {"--history", verify_history_scope},
    {"--bookmarks", verify_bookmarks_scope},
    {"--insert-completion", verify_insert_completion_scope},
    {"--completion-face", verify_completion_face_scope},
    {"--user-snippets", verify_user_snippet_contracts},
    {"--background-work", verify_background_work_scope},
    {"--open-async", verify_open_async_scope},
    {"--language-server", verify_language_server_scope},
    {"--autosave", verify_autosave_scope},
    {"--last-resort", verify_last_resort_contracts},
    {"--autosave-plan-property", verify_autosave_plan_property_scope},
    {"--autosave-restore-property", verify_autosave_restore_property_scope},
    {"--operations", verify_operations_scope},
    {"--context-menu", verify_context_menu_scope},
    {"--ui-texts", verify_ui_texts_scope},
    {"--nibrc", verify_nibrc_scope},
    {"--set-table", verify_set_table_scope},
    {"--ui-language", verify_ui_language_scope},
    {"--guide", verify_guide_scope},
    {"--showcmd", verify_show_command_scope},
    {"--exit-plan", verify_exit_plan_scope},
    {"--virtual-columns", verify_virtual_column_index_scope},
    {"--grid-line", verify_grid_line_scope},
    {"--display", verify_display_scope},
    {"--markdown", verify_markdown_scope},
    {"--language", verify_language_scope},
    {"--preview", verify_preview_scope},
    {"--preview-image", verify_preview_image_scope},
    {"--preview-task", verify_preview_task_scope},
    {"--link-card", verify_link_card_scope},
    {"--pointer", verify_pointer_scope},
    {"--vim-mouse", verify_vim_mouse_scope},
    {"--text-drag", verify_text_drag_scope},
    {"--preview-full", verify_preview_full_scope},
    {"--start-screen", verify_start_screen_scope},
    {"--lexer", verify_lexer_scope},
    {"--lexer-property", verify_lexer_property_scope},
    {"--html-markdown", verify_html_markdown_scope},
    {"--markdown-property", verify_markdown_property_scope},
    {"--detected-text-property", verify_detected_text_property_scope},
    {"--palette-match-property", verify_palette_match_property_scope},
    {"--command-match-property", verify_command_match_property_scope},
    {"--vim-number-property", verify_vim_number_property_scope},
    {"--rich-paste", verify_rich_paste_contracts},
    {"--syntax", verify_syntax_scope},
    {"--syntax-cache-property", verify_syntax_cache_property_scope},
    {"--text-buffer-property", verify_text_buffer_property_scope},
    {"--edit-history-property", verify_edit_history_property_scope},
    {"--vim-change-mark", verify_vim_change_mark_scope},
    {"--vim-insert-normal", verify_vim_insert_normal_scope},
    {"--vim-autoindent", verify_vim_autoindent_scope},
    {"--saved-state-property", verify_saved_state_property_scope},
    {"--fold-save-point", verify_fold_save_point_scope},
    {"--vim-pattern-property", verify_vim_pattern_property_scope},
    {"--title-bar-layout-property", verify_title_bar_layout_property_scope},
    {"--grid-cells-property", verify_grid_cells_property_scope},
    {"--tabs-property", verify_tabs_property_scope},
    {"--transient-tab", verify_transient_tab_scope},
    {"--transient-tab-property", verify_transient_tab_property_scope},
    {"--explorer-tree", verify_explorer_tree_scope},
    {"--explorer-layout", verify_explorer_layout_scope},
    {"--wsl-places", verify_wsl_places_scope},
    {"--entry-names", verify_entry_names_scope},
    {"--explorer", verify_explorer_scope},
    {"--explorer-files", verify_explorer_files_scope},
    {"--editing-property", verify_editing_property_scope},
    {"--controller-mixed-property", verify_controller_mixed_property_scope},
    {"--json", verify_json_scope},
    {"--json-property", verify_json_property_scope},
    {"--lsp-frames", verify_lsp_frames_scope},
    {"--lsp-messages", verify_lsp_messages_scope},
    {"--lsp-frames-property", verify_lsp_frames_property_scope},
    {"--lsp-diagnostics", verify_lsp_diagnostics_scope},
    {"--lsp-answers", verify_lsp_answers_scope},
    {"--lsp-sync-property", verify_lsp_sync_property_scope},
    {"--key-map", verify_key_map_scope},
    {"--vim-del", verify_vim_delete_key_scope},
    {"--find-replace", verify_find_replace_scope},
    {"--substitute-property", verify_substitute_property_scope},
    {"--ex-substitute", verify_ex_substitute_scope},
    {"--substitute-confirm", verify_substitute_confirm_scope},
    {"--ex-lines", verify_ex_lines_scope},
    {"--retab", verify_retab_scope},
    {"--tab-stop", verify_tab_stop_scope},
    {"--vim-keys-question", verify_vim_keys_question_scope},
    {"--block-panes", verify_block_panes_scope},
    {"--ordinary-indent", verify_ordinary_indent_scope},
    {"--matchparen", verify_matchparen_scope},
    {"--minimap", verify_minimap_scope},
    {"--feature-costs", verify_feature_costs_scope},
    {"--settings-modal", verify_settings_modal_scope},
    {"--settings-panel", verify_settings_panel_scope},
    {"--minimap-property", verify_minimap_property_scope},
    {"--minimap-pointer", verify_minimap_pointer_scope},
    {"--utf-property", verify_utf_property_scope},
    {"--print-pages-property", verify_print_pages_property_scope},
    {"--shell-registration-property", verify_shell_registration_property_scope},
    {"--input-line-limit", verify_input_line_limit_scope},
    {"--input-line-property", verify_input_line_property_scope},
    {"--command-line-edit", verify_command_line_edit_scope},
    {"--vim-repeat-ex", verify_vim_repeat_ex_scope},
    {"--vim-readonly-registers", verify_vim_readonly_registers_scope},
    {"--project-search", verify_project_search_contracts},
    {"--project-search-controller", verify_project_search_controller_contracts},
    {"--finder-layout", verify_finder_layout_contracts},
    {"--finder-preview", verify_finder_preview_contracts},
    {"--preview-table", verify_preview_table_scope},
    {"--preview-scroll", verify_preview_scroll_scope},
    {"--language-root", verify_language_root_scope},
    {"--diagnostic-jump", verify_diagnostic_jump_scope},
    {"--split-resize", verify_split_resize_contracts},
    {"--language-server-candidates", verify_language_server_candidates_scope},
    {"--caret-motion", verify_caret_motion_scope},
    {"--lsp-references", verify_lsp_references_scope},
    {"--lsp-symbols", verify_lsp_symbols_scope},
    {"--lsp-signature", verify_lsp_signature_scope},
    {"--indent-guides", verify_indent_guides_scope},
    {"--lsp-formatting", verify_lsp_formatting_scope},
    {"--lsp-rename", verify_lsp_rename_scope},
    {"--lsp-code-action", verify_lsp_code_action_scope},
    {"--invisibles", verify_invisibles_scope},
    {"--bracket-colors", verify_bracket_colors_scope},
    {"--outside-changes", verify_outside_changes_scope},
    {"--write-tabs", verify_write_tabs_scope},
    {"--reload-span-property", verify_reload_span_property_scope},
    {"--idle-play-gate", verify_idle_play_gate_scope},
    {"--idle-play-scene", verify_idle_play_scene_scope},
    {"--idle-play", verify_idle_play_scope},
    {"--zen", verify_zen_scope},
    {"--same-file", verify_same_file_scope},
}};

// 名指しの scope にしかない検査（fixture の選び方の件数と名前など）を CTest で回す入口（#1324）。
// 既定実行の契約と同じ関数の scope は既定実行が回すので飛ばす。落ちた scope の名前を出す。
[[nodiscard]] bool contracted_as_is(std::string_view name, void (*verify)())
{
    for (const auto &[contract, contracted] : contracts)
    {
        if (contract == name && contracted == verify)
        {
            return true;
        }
    }
    return false;
}

void verify_every_scope()
{
    for (const auto &[name, verify] : scopes)
    {
        if (contracted_as_is(name, verify))
        {
            continue;
        }
        const std::size_t before = failure_count();
        verify();
        if (failure_count() != before)
        {
            std::fprintf(stderr, "FAIL scope %.*s: %zu checks failed\n",
                         static_cast<int>(name.size()), name.data(), failure_count() - before);
        }
    }
}

[[nodiscard]] bool verify_selected_scope(std::string_view command)
{
    if (command == "--every-scope")
    {
        verify_every_scope();
        return true;
    }
    for (const auto &[name, verify] : scopes)
    {
        if (command == name)
        {
            verify();
            return true;
        }
    }
    return false;
}

int report()
{
    if (failure_count() != 0)
    {
        std::fprintf(stderr, "Nib unit tests: %zu of %zu checks failed\n", failure_count(),
                     check_count());
        return 1;
    }
    std::printf("Nib unit tests passed: %zu checks over text, caret, history, state and "
                "controller\n",
                check_count());
    return 0;
}
} // namespace
} // namespace nenenib::tests

using nenenib::tests::report;
using nenenib::tests::verify_command_palette;
using nenenib::tests::verify_controller_intents;
using nenenib::tests::verify_display_line;
using nenenib::tests::verify_display_line_views;
using nenenib::tests::verify_display_text_accepts_ascii;
using nenenib::tests::verify_editor_state;
using nenenib::tests::verify_ex_settings;
using nenenib::tests::verify_look;
using nenenib::tests::verify_palette;
using nenenib::tests::verify_selected_scope;
using nenenib::tests::verify_text_and_caret;
using nenenib::tests::verify_user_theme_selection;
using nenenib::tests::verify_user_theme_values;
using nenenib::tests::verify_vim_scope_contracts;

int main(int argc, char **argv)
{
    if (argc > 2)
    {
        std::fputs("usage: nib_tests [scope]  (scopes run one at a time)\n", stderr);
        return 2;
    }
    const std::string_view command = argc == 2 ? std::string_view{argv[1]} : std::string_view{};
    if (verify_selected_scope(command))
    {
        return report();
    }
    verify_display_text_accepts_ascii();
    verify_palette();
    verify_editor_state();
    if (command == "--coverage-negative")
    {
        return report();
    }
    nenenib::tests::verify_detected_text_contracts();
    nenenib::tests::verify_newline_index_scope();
    verify_text_and_caret();
    verify_display_line();
    verify_display_line_views();
    verify_controller_intents();
    verify_vim_scope_contracts();
    verify_ex_settings();
    verify_command_palette();
    verify_user_theme_values();
    verify_user_theme_selection();
    verify_look();
    return report();
}
