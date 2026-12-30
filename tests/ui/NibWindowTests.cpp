// Issue #300: ui/win32 の描画の保持（字体選択 ADR 0071・字形 ADR 0073）の契約を
// 窓を作らずに確かめる（ADR 0077）。
// OS 資源は DirectWrite / WIC とメモリ上の DROPFILES（ADR 0116）。
// 窓・swap chain・時計・乱数・スレッド・ファイルを使わない。device を作るのは `--device-warmup`
// の組だけで（ADR 0131）、作れない機械では測らない。
// フォントに結果が依る検査は「環境依存」で、測れないときは 1 行言って数えない。
#include "WindowChecks.hpp"

#include <array>
#include <cstdio>
#include <objbase.h>
#include <string_view>
#include <utility>

namespace
{
// 試験の組の表（関数の外に置く・表が伸びて関数の長さの上限を越えた・#1836）。
namespace ui = nenenib::tests::ui;
// 群の表（名前 → 検査）。関数の外に置く（行を足しても verify_selected の長さが変わらない）。
constexpr std::array<std::pair<std::string_view, void (*)()>, 77> groups{{
    {"", ui::verify_fallback_keys},
    {"", ui::verify_fallback_cache},
    {"--glyphs", ui::verify_glyph_collector},
    {"--glyphs", ui::verify_glyph_pixels},
    {"--fallback-ranges", ui::verify_fallback_ranges},
    {"--fallback-memo", ui::verify_fallback_segment_memo},
    {"--replaced", ui::verify_replaced_tints},
    {"", ui::verify_gutter_layouts},
    {"--text-layout", ui::verify_body_text_layouts},
    {"--file-drop", ui::verify_file_drop},
    {"--grid", ui::verify_grid_render},
    {"--milestones", ui::verify_presented_milestones},
    {"--device-warmup", ui::verify_device_warmup},
    {"--timers", ui::verify_window_timers},
    {"--wheel", ui::verify_wheel_turns},
    {"--preview", ui::verify_preview_layouts},
    {"--status", ui::verify_status_demand},
    {"--syntax", ui::verify_syntax_render},
    {"--palette", ui::verify_palette_layouts},
    {"--explorer", ui::verify_explorer_paint},
    {"--pointer", ui::verify_pointer_presses},
    {"--caption", ui::verify_caption_presses},
    {"--caption", ui::verify_window_hits},
    {"--guide", ui::verify_guide_key_width},
    {"--print", ui::verify_print_render},
    {"--diagnostics", ui::verify_diagnostic_waves},
    {"--matchparen", ui::verify_matchparen_outline},
    {"--easymotion", ui::verify_motion_label_paint},
    {"--tab-tip", ui::verify_tab_tip_paint},
    {"--tabs", ui::verify_tab_disk_paint},
    {"--minimap", ui::verify_minimap_paint},
    {"--minimap-press", ui::verify_minimap_presses},
    {"--save-question", ui::verify_save_question},
    {"--display-question", ui::verify_display_question},
    {"--closing-confirm", ui::verify_closing_confirm},
    {"--vim-keys", ui::verify_vim_special_keys},
    {"--closing", ui::verify_closing_steps},
    {"--opening", ui::verify_opening_steps},
    {"--preview-key", ui::verify_preview_cycle_key},
    {"--standard-keys", ui::verify_standard_keys},
    {"--word-delete", ui::verify_word_deletion_keys},
    {"--preview-image", ui::verify_preview_images},
    {"--start-screen", ui::verify_start_screen_paint},
    {"--window-corners", ui::verify_window_corners},
    {"--question-backdrop", ui::verify_question_backdrop},
    {"--language", ui::verify_language_texts},
    {"--substitute-confirm", ui::verify_substitute_confirm_paint},
    {"--project-hits", ui::verify_project_hit_paint},
    {"--context-menu", ui::verify_context_menu_paint},
    {"--finder-preview", ui::verify_finder_preview_paint},
    {"--completion", ui::verify_completion_paint},
    {"--hover-tip", ui::verify_hover_tip_paint},
    {"--link-card", ui::verify_link_card_paint},
    {"--settings-panel", ui::verify_settings_panel_paint},
    {"--settings-panel", ui::verify_settings_input},
    {"--vim-keys-question", ui::verify_vim_keys_input},
    {"--vim-keys-question", ui::verify_vim_keys_paint},
    {"--settings-closing", ui::verify_delivery_steps},
    {"--preview-scroll", ui::verify_preview_scroll_fold},
    {"--split-press", ui::verify_split_presses},
    {"--tab-drag", ui::verify_tab_drag_presses},
    {"--caret-motion", ui::verify_caret_motion_paint},
    {"--caret-motion", ui::verify_caret_motion_follow},
    {"--reference-key", ui::verify_reference_key},
    {"--caret-motion", ui::verify_caret_sparks_paint},
    {"--indent-guides", ui::verify_indent_guide_paint},
    {"--rename-key", ui::verify_rename_key},
    {"--quick-fix-key", ui::verify_quick_fix_key},
    {"--comment-key", ui::verify_comment_key},
    {"--invisibles", ui::verify_invisible_mark_paint},
    {"--bracket-colors", ui::verify_bracket_color_paint},
    {"--idle-play", ui::verify_idle_play_paint},
    {"--pane-emphasis", ui::verify_pane_emphasis_paint},
    {"--fullscreen", ui::verify_fullscreen_window},
    {"--text-drag", ui::verify_text_drag_pointer},
    {"--text-formats", ui::verify_text_format_handoff},
    {"--typing-sound", ui::verify_typing_sound_wiring},
}};

bool verify_selected(std::string_view selector)
{
    bool known = false;
    for (const auto &[name, verify] : groups)
    {
        if (selector.empty() || selector == name)
        {
            verify();
            known = true;
        }
    }
    return known;
}
} // namespace

int main(int argc, char **argv)
{
    namespace ui = nenenib::tests::ui;
    // WIC の factory を作るために COM を初期化する（描画先はメモリの bitmap だけ）。
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ui::expect(SUCCEEDED(initialized), "COM is initialized for the software target");
    const bool arguments_known = argc == 1 || (argc == 2 && !std::string_view(argv[1]).empty());
    ui::expect(arguments_known && verify_selected(argc == 2 ? argv[1] : ""),
               "window verification selector is known");
    if (SUCCEEDED(initialized))
    {
        CoUninitialize();
    }
    std::printf("Window: %zu checks, %zu failures, %zu not measured\n", ui::checks(),
                ui::failures(), ui::unmeasured_count());
    return ui::failures() == 0 ? 0 : 1;
}
