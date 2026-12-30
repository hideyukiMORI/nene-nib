#pragma once
#include <cstddef>

namespace nenenib::tests::ui
{
void verify_body_text_layouts();
// 1 つの確かめ。外れたら 1 行書いて数える（落とすのは main の終わり）。
void expect(bool condition, const char *message);
// 環境依存の検査（QLT-013）がこの機械では測れなかった。数に入れずに 1 行言う。
void unmeasured(const char *what);
[[nodiscard]] std::size_t checks();
[[nodiscard]] std::size_t failures();
[[nodiscard]] std::size_t unmeasured_count();

// 試験の組（ADR 0077）。
void verify_fallback_keys();
void verify_fallback_cache();
void verify_glyph_collector();
void verify_glyph_pixels();
void verify_fallback_ranges();
void verify_fallback_segment_memo();
void verify_replaced_tints();
void verify_gutter_layouts();
void verify_file_drop();
void verify_grid_render();
void verify_presented_milestones();
void verify_device_warmup();
void verify_window_timers();
void verify_wheel_turns();
void verify_preview_layouts();
// PreviewScrollFoldTests.cpp（#1894・プレビューの縦の送りを要素の中まで画素で畳む）
void verify_preview_scroll_fold();
void verify_status_demand();
void verify_syntax_render();
void verify_palette_layouts();
void verify_explorer_paint();
void verify_pointer_presses();
// TextDragPointerTests.cpp（#2186 の段 1・選んだ文字の掴みの距離・鍵の繰り返し・落とす点）
void verify_text_drag_pointer();
void verify_caption_presses();
void verify_window_hits();
void verify_guide_key_width();
void verify_print_render();
void verify_diagnostic_waves();
// matchparen の相手の括弧の枠（ADR 0164 の決定 4・#999）。
void verify_matchparen_outline();
// CaretMotionPaintTests.cpp（ADR 0192・#1933・動いているキャレットの 1 frame）
void verify_caret_motion_paint();
void verify_indent_guide_paint();
// InvisibleMarkPaintTests.cpp（ADR 0193 の段 2・#1977・不可視文字の印の升と画素）
void verify_invisible_mark_paint();
// BracketColorPaintTests.cpp（ADR 0193 の段 3 の前半・#2093・括弧の色の区間の重ね方と虹の色の覚え）
void verify_bracket_color_paint();
// CaretMotionPaintTests.cpp（ADR 0192・#1956・キャレットが見えない frame で止まる・作り直しで番号が
// 当たらない）
void verify_caret_motion_follow();
// CaretSparksPaintTests.cpp（ADR 0192 の追補・#1979・打ったときの粒の 1 frame と frame ごとの覚え）
void verify_caret_sparks_paint();
// IdlePlayPaintTests.cpp（ADR 0203 の段 1・#2205・起動画面の遊びの演出の絵と窓の部品）
void verify_idle_play_paint();
// IdlePlayBackdropTests.cpp（ADR 0203 の 2026-12-09 の追補・#2205・窓の絵の写しの上の演出）
void verify_idle_play_backdrop();
// イージーモーションの印の地と字（ADR 0163 の決定 6・#1782）。
void verify_motion_label_paint();
// タブの札の文の切り方と地・縁・字（#1789）。
void verify_tab_tip_paint();
// タブの題名の外の変更の印（#2327・ADR 0202 の決定 7）。
void verify_tab_disk_paint();
void verify_substitute_confirm_paint();
// ミニマップの絵（ADR 0171 の決定 4・7・#1017 の段 1）。
void verify_minimap_paint();
void verify_minimap_presses();
void verify_save_question();
// DisplayQuestionTests.cpp（#2553・D204・格子の問いの箱が答えを受け始める時）
void verify_display_question();
// 閉じる確認がどの問いをどの順で出すか（#2472・ClosingConfirm.hpp）。
void verify_closing_confirm();
// Vim モードの仮想キー → 特別な鍵の表（#1325・Delete は `<Del>`）。
void verify_vim_special_keys();
// 閉じる手順の列（ADR 0133 の追補 #1340）。
void verify_closing_steps();
// OpeningStepsTests.cpp（最初の frame の後の列・`.nibrc` を鍵より先に読む・#2373）
void verify_opening_steps();
// TypingSoundWiringTests.cpp（frame の後の音と押し続けの印のつなぎ・#2505）
void verify_typing_sound_wiring();
// Ctrl+Shift+M はどのモードでも操作 toggle_preview（施主決定 D77・#1354）。
void verify_preview_cycle_key();
void verify_reference_key();
// F2 の写しと「新しい名前: 」のプロンプト（#2004・ADR 0194 の決定 7）。
void verify_rename_key();
// Ctrl+. の写し（#2005・ADR 0194 の決定 8）。
void verify_quick_fix_key();
// Ctrl+/ の写し（#2150・ADR 0165 の追補 A4）。
void verify_comment_key();
// FullscreenWindowTests.cpp（#2234・ADR 0199 の 2026-12-10 の追補・F11 と全画面の出入り）。
void verify_fullscreen_window();
// TextFormatHandTests.cpp（#2370・仮の renderer の書式の箱を本物へ渡す判定）
void verify_text_format_handoff();
// PanelFormatTests.cpp（#2370 の 2 本目・面の書式はその面を最初に描くときに作る・--text-formats
// で回す）
void verify_panel_formats();
// 通常モードの Windows の標準の鍵（Ctrl+N・Ctrl+Shift+Z・Ctrl / Shift+Insert・Shift+Delete・D82・
// #1395）。
void verify_standard_keys();
void verify_word_deletion_keys();
void verify_preview_images();
// 起動画面の画素と文字組みの保持（ADR 0172 の決定 5・#1455）。
void verify_start_screen_paint();
// 全文検索の当たりの行の 2 段の画素と文字組みの保持（ADR 0167 の決定 5・#1003 の段 G3）。
void verify_project_hit_paint();
void verify_context_menu_paint();
// 補完の面の画素（#1833・ADR 0169 の決定 4・ADR 0190 の決定 5）
void verify_completion_paint();
// verify_completion_paint が呼ぶゴーストテキストの画素（#2137・GhostTextPaintTests.cpp）。
void verify_ghost_text_paint();
// #1785: プレビュー欄の画素（ADR 0189 の決定 5・right / below / off × ダークとライト）。
void verify_finder_preview_paint();
// hover の札の折り返し・12 行・置き場と画素（ADR 0190 の決定 6・#1834・群 `--hover-tip`）。
void verify_hover_tip_paint();
void verify_link_card_paint();
// #1836: 設定の面（右の引き出し）の画素と鍵の振り分け（施主決定 D102）。
void verify_settings_panel_paint();
// #1836 の差し戻し: 設定の面の鍵・文字・マウスの振り分け（SettingsInput の純関数・窓は作らない）。
void verify_settings_input();
// Vim のモードの鍵の問いの面（ADR 0210・#2476）。
void verify_vim_keys_input();
void verify_vim_keys_paint();
// #1854: 意図を送った後の段の列（DeliverySteps）。
// 設定の面を閉じる道で、変換の取り消しの段が 1 回。
void verify_delivery_steps();
// 窓の角は四角（DWMWA_WINDOW_CORNER_PREFERENCE = DWMWCP_DONOTROUND・#1488）。窓は作らない。
void verify_window_corners();
// 描画を失って取消の無い箱を聞く間だけの窓の下地（#1499）。窓は作らない。
void verify_question_backdrop();
// 表示言語の ui の文・画面の文字の locale・固定の枠の幅（ADR 0123 の追補 2026-11-13・#1594）。
void verify_language_texts();
// 2 枠の境界の押し・ドラッグ・Esc・ダブルクリック・全面プレビューの間の押し（ADR 0148 の
// 2026-11-22 の追補の決定 3・#1941）。窓は作らない。
void verify_split_presses();
// TabDragPressTests.cpp（#2437・ADR 0056 の 2026-12-22 の追補）。帯のタブのドラッグの押し・
// しきい値・入れ替え・帯の端の送り・Esc・離し。窓は作らない。
void verify_tab_drag_presses();
void verify_pane_emphasis_paint();
} // namespace nenenib::tests::ui
