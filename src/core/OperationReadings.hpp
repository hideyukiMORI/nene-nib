#pragma once

#include "EditorOperation.hpp"
#include "OperationReading.hpp"

#include <array>
#include <string_view>

namespace nenenib::core
{
// 操作の読み（ひらがな）の表（ADR 0078 の決定 5・ADR 0123 の追補 2026-11-13 の決定 6）。画面には
// 出さず、表示言語が日本語のときだけ F1 の一覧の絞り込みで名前と並べて照合する（英語と中国語は
// 名前・鍵の表示名で探す・拼音の読みは持たない）。EditorOperation の順に全値を 1 回ずつ持つ
// （OperationTexts.cpp の static_assert が守る）。
inline constexpr std::array<OperationReading, 84> operation_readings{{
    {EditorOperation::open_file, "ふぁいるをひらく"},
    {EditorOperation::save, "ほぞん"},
    {EditorOperation::save_as, "なまえをつけてほぞん"},
    {EditorOperation::new_tab, "あたらしいたぶ"},
    {EditorOperation::close_tab, "たぶをとじる"},
    {EditorOperation::recent_tab, "まえにつかったたぶへ"},
    {EditorOperation::recent_tab_back, "まえにつかったたぶへぎゃくむき"},
    {EditorOperation::list_files, "ふぁいるとたぶのいちらん"},
    {EditorOperation::list_operations, "そうさのいちらん"},
    {EditorOperation::toggle_bookmark, "ぶっくまーくにつけるはずす"},
    {EditorOperation::undo, "もとにもどす"},
    {EditorOperation::redo, "やりなおす"},
    {EditorOperation::font_larger, "もじをおおきく"},
    {EditorOperation::font_smaller, "もじをちいさく"},
    {EditorOperation::font_reset, "もじのおおきさをもどす"},
    {EditorOperation::toggle_mode, "つうじょうびむをきりかえる"},
    {EditorOperation::split_vertical, "さゆうにわける"},
    {EditorOperation::split_horizontal, "じょうげにわける"},
    {EditorOperation::next_pane, "となりのわくへ"},
    {EditorOperation::close_pane, "わくをとじる"},
    {EditorOperation::toggle_preview, "まーくだうんぷれびゅー"},
    {EditorOperation::paste_plain, "もじだけをはりつけ"},
    {EditorOperation::paste_html, "えいちてぃーえむえるのままはりつけ"},
    {EditorOperation::toggle_explorer, "えくすぷろーらーをだすけす"},
    {EditorOperation::choose_explorer_root, "るーとのふぉるだをえらぶ"},
    {EditorOperation::insert_date_time, "にちじをそうにゅう"},
    {EditorOperation::choose_encoding, "もじこーどをえらぶ"},
    {EditorOperation::choose_line_ending, "かいぎょうをえらぶ"},
    {EditorOperation::find, "けんさく"},
    {EditorOperation::find_next, "つぎをけんさく"},
    {EditorOperation::find_previous, "まえをけんさく"},
    {EditorOperation::replace, "ちかん"},
    {EditorOperation::go_to_line, "ぎょうへいどう"},
    {EditorOperation::preview_full, "まーくだうんぷれびゅーぜんめん"},
    {EditorOperation::print, "いんさつ"},
    {EditorOperation::register_shell, "うぃんどうずのみぎくりっくにとうろくする"},
    {EditorOperation::unregister_shell, "とうろくをはずす"},
    {EditorOperation::choose_language, "ひょうじげんごをえらぶ"},
    {EditorOperation::show_version, "ばーじょんじょうほう"},
    {EditorOperation::search_project, "ぷろじぇくとをけんさく"},
    {EditorOperation::cut, "きりとり"},
    {EditorOperation::copy, "こぴー"},
    {EditorOperation::paste, "はりつけ"},
    {EditorOperation::delete_selection, "さくじょ"},
    {EditorOperation::select_all, "すべてせんたく"},
    {EditorOperation::cycle_finder_preview, "ぷれびゅーのおきかたをきりかえる"},
    {EditorOperation::complete, "ほかん"},
    {EditorOperation::go_to_definition, "ていぎへいどう"},
    {EditorOperation::show_information, "じょうほうをひょうじ"},
    {EditorOperation::open_settings, "せってい"},
    {EditorOperation::reveal_in_explorer, "えくすぷろーらーでばしょをひらく"},
    {EditorOperation::copy_path, "ぱすをこぴー"},
    {EditorOperation::copy_file_name, "ふぁいるめいをこぴー"},
    {EditorOperation::close_other_tabs, "ほかのたぶをとじる"},
    {EditorOperation::close_right_tabs, "みぎのたぶをとじる"},
    {EditorOperation::next_diagnostic, "つぎのしんだんへ"},
    {EditorOperation::previous_diagnostic, "まえのしんだんへ"},
    {EditorOperation::show_diagnostic, "しんだんをひょうじ"},
    {EditorOperation::list_diagnostics, "しんだんのいちらん"},
    {EditorOperation::widen_pane, "わくをひろげる"},
    {EditorOperation::narrow_pane, "わくをせばめる"},
    {EditorOperation::even_panes, "わくをとうぶんにもどす"},
    {EditorOperation::open_language_server_log, "げんごさーばーのきろくをひらく"},
    {EditorOperation::list_references, "さんしょうのいちらん"},
    {EditorOperation::list_symbols, "きごうのいちらん"},
    {EditorOperation::show_signature_help, "ひきすうのじょうほうをひょうじ"},
    {EditorOperation::format_document, "ぶんしょをせいけい"},
    {EditorOperation::format_selection, "せんたくはんいをせいけい"},
    {EditorOperation::rename_symbol, "なまえをへんこう"},
    {EditorOperation::quick_fix, "くいっくふぃっくす"},
    {EditorOperation::toggle_root_bookmark, "いまのふぉるだのぶっくまーく"},
    {EditorOperation::expand_abbreviation, "えめっとのしょうりゃくきほうをてんかい"},
    {EditorOperation::toggle_restore_window, "まどのいちとおおきさをおぼえる"},
    {EditorOperation::reload_document, "よみなおす"},
    {EditorOperation::refresh_explorer, "えくすぷろーらーをよみなおす"},
    {EditorOperation::explorer_open, "えくすぷろーらーのぎょうをひらく"},
    {EditorOperation::explorer_new_file, "あたらしいふぁいる"},
    {EditorOperation::explorer_new_folder, "あたらしいふぉるだ"},
    {EditorOperation::explorer_rename, "ふぁいるのなまえをかえる"},
    {EditorOperation::explorer_trash, "ごみばこへおくる"},
    {EditorOperation::toggle_comment, "こめんとのきりかえ"},
    {EditorOperation::toggle_fullscreen, "ぜんがめんひょうじのきりかえ"},
    {EditorOperation::indent_to_spaces, "じさげをくうはくにする"},
    {EditorOperation::indent_to_tabs, "じさげをたぶにする"},
}};

// 操作の読み。switch ではなく表を引く。
[[nodiscard]] std::string_view operation_reading(EditorOperation operation) noexcept;
} // namespace nenenib::core
