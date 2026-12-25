#include "VimKeyTable.hpp"

#include "EasyMotionKind.hpp"
#include "LanguageQueryKind.hpp"
#include "VimAction.hpp"
#include "VimActionBinding.hpp"
#include "VimActionGroup.hpp"
#include "VimBinding.hpp"
#include "VimEasyMotionBinding.hpp"
#include "VimKey.hpp"
#include "VimMotion.hpp"
#include "VimMotionBinding.hpp"
#include "VimOperator.hpp"
#include "VimOperatorBinding.hpp"
#include "VimScreenAlignmentBinding.hpp"
#include "VimScreenPlace.hpp"
#include "VimSpecialKey.hpp"
#include "VimTextObject.hpp"
#include "VimTextObjectBinding.hpp"
#include "VimWhichWrap.hpp"
#include "VimWindowBinding.hpp"
#include "VimWindowCommand.hpp"
#include "VimWindowResizeBinding.hpp"
#include "VimWordClass.hpp"
#include "VimWrapKey.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <tuple>
#include <utility>
#include <variant>

namespace nenenib::core
{
namespace
{
// VimStep.cpp と同じ値（表の中の鍵をリテラルで書くための写し。経路の複製ではない）。
constexpr char32_t line_feed = U'\n';
// Ctrl-r は文字としては制御文字なので、表に載せる値は名前で書く（原文に制御文字を置かない）。
constexpr char32_t control_r_character = 0x12;
// z<CR> の <CR>（z の後ろの特別な鍵は VimStep.cpp が文字に写してから表を引く）。
constexpr char32_t carriage_return_character = 0x0D;
// `Ctrl-w` の後ろの Ctrl-v と Ctrl-w（特別な鍵の口 vim_window_command_for(VimSpecialKey) と
// vim_window_control_character もこの値を引く・VimStep.cpp に写しを置かない）。
constexpr char32_t control_v_character = 0x16;
constexpr char32_t control_w_character = 0x17;
// `Ctrl-w` の後ろの Ctrl 付きの別名（Vim の `CTRL-W CTRL-H` などは素の鍵と同じ行を引く・#2191）。
// Ctrl-o Ctrl-n は特別な鍵の口 vim_window_control_character もこの値を引く。
constexpr char32_t control_h_character = 0x08;
constexpr char32_t control_k_character = 0x0B;
constexpr char32_t control_l_character = 0x0C;
constexpr char32_t control_n_character = 0x0E;
constexpr char32_t control_o_character = 0x0F;
constexpr char32_t control_q_character = 0x11;
constexpr char32_t control_s_character = 0x13;
// `Ctrl-a` `Ctrl-x`（ADR 0015 の決定 14）。`g` の後ろの特別な鍵（vim_number_control_character）と、
// 本文 → 鍵の写しはこの値を引く。
constexpr char32_t control_a_character = 0x01;
constexpr char32_t control_x_character = 0x18;
// `g Ctrl-g`（表示だけ・#1617 のレビュー M1）と NORMAL の `Ctrl-G`（#2193 の段 2）。
constexpr char32_t control_g_character = 0x07;
// `\`（イージーモーションの接頭辞・ADR 0163 の決定 1）。
constexpr char32_t backslash_character = 0x5C;
// `Ctrl-i` と `<Tab>` は同じ文字（窓は Tab を文字の鍵で渡す・ADR 0152 の追補 #1037）。
constexpr char32_t tab_character = 0x09;
// `Ctrl-^`（窓は Vim の NORMAL / VISUAL の Ctrl+6 をこの文字で渡す・#2191）。
constexpr char32_t control_caret_character = 0x1E;

// NORMAL の鍵 → 動作の表（ADR 0012 の決定 5 / ADR 0015 の決定 6 / CPP-012）。分岐で書くと
// 関数長で落ちる（T8）。数字は表に無い。回数として積むほうが先で、'0' だけは回数が空のときに
// 行頭として引かれる。
constexpr std::array<VimBinding, 88> normal_bindings{
    {{U'h', VimAction::move_left},
     {U'j', VimAction::move_down},
     {line_feed, VimAction::move_down},
     {U'k', VimAction::move_up},
     {U'l', VimAction::move_right},
     {U'0', VimAction::move_line_start},
     {U'$', VimAction::move_line_end},
     {U'w', VimAction::move_next_word},
     {U'b', VimAction::move_previous_word},
     {U'e', VimAction::move_word_end},
     {U'W', VimAction::move_next_big_word},
     {U'B', VimAction::move_previous_big_word},
     {U'E', VimAction::move_big_word_end},
     {U'^', VimAction::move_first_non_blank},
     {U'|', VimAction::move_to_column},
     {U'+', VimAction::move_next_line},
     {U'-', VimAction::move_previous_line},
     {U'_', VimAction::move_first_non_blank_below},
     {U'H', VimAction::move_screen_top},
     {U'M', VimAction::move_screen_middle},
     {U'L', VimAction::move_screen_bottom},
     {U'G', VimAction::move_document_last},
     {U'x', VimAction::remove_character},
     {U'X', VimAction::remove_character_before},
     {U'd', VimAction::remove_operator},
     {U'c', VimAction::change_operator},
     {U'y', VimAction::yank_operator},
     {U'p', VimAction::put_after},
     {U'P', VimAction::put_before},
     {U'D', VimAction::remove_to_line_end},
     {U'C', VimAction::change_to_line_end},
     {U'Y', VimAction::yank_line},
     {U'i', VimAction::insert_before},
     {U'a', VimAction::insert_after},
     {U'I', VimAction::insert_at_line_start},
     {U'A', VimAction::insert_at_line_end},
     {U'u', VimAction::undo},
     {control_r_character, VimAction::redo},
     {U'v', VimAction::visual},
     {U'V', VimAction::visual_line},
     {U'o', VimAction::open_line_below},
     {U'O', VimAction::open_line_above},
     {U'f', VimAction::find_character_forward},
     {U'F', VimAction::find_character_backward},
     {U't', VimAction::till_character_forward},
     {U'T', VimAction::till_character_backward},
     {U';', VimAction::repeat_character_search},
     {U',', VimAction::repeat_character_search_opposite},
     {U'g', VimAction::prefix_g},
     {U'z', VimAction::prefix_z},
     {U'r', VimAction::replace_character},
     {U'.', VimAction::repeat_change},
     {U':', VimAction::open_command_line},
     {U'/', VimAction::open_search_forward},
     {U'?', VimAction::open_search_backward},
     {U'n', VimAction::repeat_search},
     {U'N', VimAction::repeat_search_opposite},
     {U'*', VimAction::search_word_forward},
     {U'#', VimAction::search_word_backward},
     {U'q', VimAction::record_macro},
     {U'@', VimAction::replay_macro},
     {U'"', VimAction::select_register},
     {U' ', VimAction::space_right},
     {U'J', VimAction::join_lines},
     {U'~', VimAction::toggle_case_character},
     {U'U', VimAction::undo_line},
     {U'>', VimAction::shift_right_operator},
     {U'<', VimAction::shift_left_operator},
     {U'%', VimAction::move_matching_pair},
     {U'm', VimAction::set_mark},
     {U'\'', VimAction::prefix_mark_line},
     {U'`', VimAction::prefix_mark_exact},
     {tab_character, VimAction::jump_newer},
     {U'{', VimAction::move_paragraph_backward},
     {U'}', VimAction::move_paragraph_forward},
     {U'(', VimAction::move_sentence_backward},
     {U')', VimAction::move_sentence_forward},
     {U'[', VimAction::prefix_bracket_back},
     {U']', VimAction::prefix_bracket_forward},
     {U's', VimAction::substitute},
     {U'R', VimAction::replace_mode},
     {U'&', VimAction::repeat_substitute},
     {U'S', VimAction::substitute_line},
     {U'Z', VimAction::prefix_zet},
     {control_caret_character, VimAction::alternate_tab},
     {control_g_character, VimAction::show_file},
     {backslash_character, VimAction::prefix_leader},
     {U'K', VimAction::language_hover}}};

// 動作 → 大分類の表（CPP-012 / ADR 0006）。NORMAL と VISUAL の写し先はこの分類で分かれる。
// 行の欠落と重複は下の static_assert で落ちる（動作を足したら、この表に行を足すまで通らない）。
constexpr std::array<VimActionBinding, vim_action_count> action_groups{
    {{VimAction::move_left, VimActionGroup::motion},
     {VimAction::move_down, VimActionGroup::motion},
     {VimAction::move_up, VimActionGroup::motion},
     {VimAction::move_right, VimActionGroup::motion},
     {VimAction::move_line_start, VimActionGroup::motion},
     {VimAction::move_line_end, VimActionGroup::motion},
     {VimAction::move_next_word, VimActionGroup::motion},
     {VimAction::move_previous_word, VimActionGroup::motion},
     {VimAction::move_word_end, VimActionGroup::motion},
     {VimAction::move_first_non_blank, VimActionGroup::motion},
     {VimAction::move_screen_top, VimActionGroup::motion},
     {VimAction::move_screen_middle, VimActionGroup::motion},
     {VimAction::move_screen_bottom, VimActionGroup::motion},
     {VimAction::move_document_first, VimActionGroup::motion},
     {VimAction::move_document_last, VimActionGroup::motion},
     {VimAction::move_next_line, VimActionGroup::motion},
     {VimAction::move_previous_line, VimActionGroup::motion},
     {VimAction::scroll_half_down, VimActionGroup::scroll},
     {VimAction::scroll_half_up, VimActionGroup::scroll},
     {VimAction::scroll_page_down, VimActionGroup::scroll},
     {VimAction::scroll_page_up, VimActionGroup::scroll},
     {VimAction::scroll_line_down, VimActionGroup::scroll},
     {VimAction::scroll_line_up, VimActionGroup::scroll},
     {VimAction::visual, VimActionGroup::enter_visual},
     {VimAction::visual_line, VimActionGroup::enter_visual},
     {VimAction::open_line_below, VimActionGroup::enter_visual},
     {VimAction::open_line_above, VimActionGroup::enter_visual},
     {VimAction::remove_character, VimActionGroup::edit_range},
     {VimAction::remove_operator, VimActionGroup::edit_range},
     {VimAction::change_operator, VimActionGroup::edit_range},
     {VimAction::yank_operator, VimActionGroup::edit_range},
     {VimAction::put_after, VimActionGroup::edit_line},
     {VimAction::put_before, VimActionGroup::edit_line},
     {VimAction::remove_to_line_end, VimActionGroup::edit_line},
     {VimAction::change_to_line_end, VimActionGroup::edit_line},
     {VimAction::yank_line, VimActionGroup::edit_line},
     {VimAction::remove_character_before, VimActionGroup::edit_line},
     {VimAction::substitute, VimActionGroup::edit_line},
     {VimAction::replace_mode, VimActionGroup::edit_line},
     {VimAction::repeat_substitute, VimActionGroup::substitute},
     {VimAction::repeat_substitute_all, VimActionGroup::substitute},
     {VimAction::insert_before, VimActionGroup::insert_object},
     {VimAction::insert_after, VimActionGroup::insert_object},
     {VimAction::insert_at_line_start, VimActionGroup::insert_line},
     {VimAction::insert_at_line_end, VimActionGroup::insert_line},
     {VimAction::undo, VimActionGroup::history},
     {VimAction::redo, VimActionGroup::history},
     {VimAction::repeat_change, VimActionGroup::history},
     {VimAction::find_character_forward, VimActionGroup::input_wait},
     {VimAction::find_character_backward, VimActionGroup::input_wait},
     {VimAction::till_character_forward, VimActionGroup::input_wait},
     {VimAction::till_character_backward, VimActionGroup::input_wait},
     {VimAction::repeat_character_search, VimActionGroup::input_wait},
     {VimAction::repeat_character_search_opposite, VimActionGroup::input_wait},
     {VimAction::prefix_g, VimActionGroup::input_wait},
     {VimAction::replace_character, VimActionGroup::input_wait},
     {VimAction::open_command_line, VimActionGroup::ex_line},
     {VimAction::open_search_forward, VimActionGroup::search},
     {VimAction::open_search_backward, VimActionGroup::search},
     {VimAction::repeat_search, VimActionGroup::search},
     {VimAction::repeat_search_opposite, VimActionGroup::search},
     {VimAction::search_word_forward, VimActionGroup::search},
     {VimAction::search_word_backward, VimActionGroup::search},
     {VimAction::select_next_match, VimActionGroup::search},
     {VimAction::select_previous_match, VimActionGroup::search},
     {VimAction::show_information, VimActionGroup::display},
     {VimAction::show_character_bytes, VimActionGroup::display},
     {VimAction::record_macro, VimActionGroup::input_wait},
     {VimAction::replay_macro, VimActionGroup::input_wait},
     {VimAction::select_register, VimActionGroup::input_wait},
     {VimAction::space_right, VimActionGroup::motion},
     {VimAction::space_left, VimActionGroup::motion},
     {VimAction::move_next_big_word, VimActionGroup::motion},
     {VimAction::move_previous_big_word, VimActionGroup::motion},
     {VimAction::move_big_word_end, VimActionGroup::motion},
     {VimAction::move_previous_word_end, VimActionGroup::motion},
     {VimAction::move_previous_big_word_end, VimActionGroup::motion},
     {VimAction::next_tab, VimActionGroup::tab},
     {VimAction::previous_tab, VimActionGroup::tab},
     {VimAction::move_display_down, VimActionGroup::motion},
     {VimAction::move_display_up, VimActionGroup::motion},
     {VimAction::prefix_z, VimActionGroup::input_wait},
     {VimAction::scroll_column_right, VimActionGroup::horizontal_scroll},
     {VimAction::scroll_column_left, VimActionGroup::horizontal_scroll},
     {VimAction::scroll_half_width_right, VimActionGroup::horizontal_scroll},
     {VimAction::scroll_half_width_left, VimActionGroup::horizontal_scroll},
     {VimAction::scroll_caret_to_left, VimActionGroup::horizontal_scroll},
     {VimAction::scroll_caret_to_right, VimActionGroup::horizontal_scroll},
     {VimAction::align_top, VimActionGroup::screen_alignment},
     {VimAction::align_center, VimActionGroup::screen_alignment},
     {VimAction::align_bottom, VimActionGroup::screen_alignment},
     {VimAction::align_top_first_non_blank, VimActionGroup::screen_alignment},
     {VimAction::align_center_first_non_blank, VimActionGroup::screen_alignment},
     {VimAction::align_bottom_first_non_blank, VimActionGroup::screen_alignment},
     {VimAction::align_below_window_top_first_non_blank, VimActionGroup::screen_alignment},
     {VimAction::align_above_window_bottom_first_non_blank, VimActionGroup::screen_alignment},
     {VimAction::move_to_column, VimActionGroup::motion},
     {VimAction::move_display_line_start, VimActionGroup::motion},
     {VimAction::move_display_line_end, VimActionGroup::motion},
     {VimAction::move_display_line_middle, VimActionGroup::motion},
     {VimAction::move_line_middle, VimActionGroup::motion},
     {VimAction::move_display_line_first_non_blank, VimActionGroup::motion},
     {VimAction::move_display_line_last_non_blank, VimActionGroup::motion},
     {VimAction::move_last_non_blank, VimActionGroup::motion},
     {VimAction::move_first_non_blank_below, VimActionGroup::motion},
     {VimAction::join_lines, VimActionGroup::edit_line},
     {VimAction::join_lines_raw, VimActionGroup::edit_line},
     {VimAction::toggle_case_character, VimActionGroup::edit_range},
     {VimAction::toggle_case_operator, VimActionGroup::edit_range},
     {VimAction::lower_case_operator, VimActionGroup::edit_range},
     {VimAction::upper_case_operator, VimActionGroup::edit_range},
     {VimAction::shift_right_operator, VimActionGroup::edit_range},
     {VimAction::shift_left_operator, VimActionGroup::edit_range},
     {VimAction::undo_line, VimActionGroup::history},
     {VimAction::move_matching_pair, VimActionGroup::motion},
     {VimAction::set_mark, VimActionGroup::input_wait},
     {VimAction::prefix_mark_line, VimActionGroup::input_wait},
     {VimAction::prefix_mark_exact, VimActionGroup::input_wait},
     {VimAction::move_mark_line, VimActionGroup::motion},
     {VimAction::move_mark_exact, VimActionGroup::motion},
     {VimAction::reselect_visual, VimActionGroup::enter_visual},
     {VimAction::insert_at_last_insert, VimActionGroup::insert_line},
     {VimAction::increment_number, VimActionGroup::number},
     {VimAction::decrement_number, VimActionGroup::number},
     {VimAction::increment_sequence, VimActionGroup::number},
     {VimAction::decrement_sequence, VimActionGroup::number},
     {VimAction::jump_older, VimActionGroup::jump_list},
     {VimAction::jump_newer, VimActionGroup::jump_list},
     {VimAction::change_older, VimActionGroup::jump_list},
     {VimAction::change_newer, VimActionGroup::jump_list},
     {VimAction::insert_at_column_one, VimActionGroup::insert_line},
     {VimAction::move_paragraph_backward, VimActionGroup::motion},
     {VimAction::move_paragraph_forward, VimActionGroup::motion},
     {VimAction::move_sentence_backward, VimActionGroup::motion},
     {VimAction::move_sentence_forward, VimActionGroup::motion},
     {VimAction::prefix_bracket_back, VimActionGroup::input_wait},
     {VimAction::substitute_line, VimActionGroup::edit_line},
     {VimAction::prefix_leader, VimActionGroup::input_wait},
     {VimAction::language_definition, VimActionGroup::language},
     {VimAction::language_hover, VimActionGroup::language},
     {VimAction::prefix_bracket_forward, VimActionGroup::input_wait},
     {VimAction::language_diagnostic, VimActionGroup::language},
     {VimAction::prefix_g_references, VimActionGroup::input_wait},
     {VimAction::language_symbols, VimActionGroup::language},
     {VimAction::prefix_zet, VimActionGroup::input_wait},
     {VimAction::alternate_tab, VimActionGroup::tab},
     {VimAction::last_tab, VimActionGroup::tab},
     {VimAction::comment_operator, VimActionGroup::edit_range},
     {VimAction::show_character, VimActionGroup::display},
     {VimAction::show_file, VimActionGroup::display}}};

// オペレータの後ろで範囲になる動作。ここに無い鍵（x i a …）は保留中のオペレータを打ち消す。
constexpr std::array<VimMotionBinding, 42> motion_bindings{
    {{VimAction::move_left, VimMotion::left},
     {VimAction::move_down, VimMotion::down},
     {VimAction::move_up, VimMotion::up},
     {VimAction::move_right, VimMotion::right},
     {VimAction::move_line_start, VimMotion::line_start},
     {VimAction::move_line_end, VimMotion::line_end},
     {VimAction::move_next_word, VimMotion::next_word},
     {VimAction::move_previous_word, VimMotion::previous_word},
     {VimAction::move_word_end, VimMotion::word_end},
     {VimAction::move_first_non_blank, VimMotion::first_non_blank},
     {VimAction::move_screen_top, VimMotion::screen_top},
     {VimAction::move_screen_middle, VimMotion::screen_middle},
     {VimAction::move_screen_bottom, VimMotion::screen_bottom},
     {VimAction::move_document_first, VimMotion::document_first},
     {VimAction::move_document_last, VimMotion::document_last},
     {VimAction::move_next_line, VimMotion::next_line},
     {VimAction::move_previous_line, VimMotion::previous_line},
     {VimAction::space_right, VimMotion::wrap_right},
     {VimAction::space_left, VimMotion::wrap_left},
     {VimAction::move_next_big_word, VimMotion::next_big_word},
     {VimAction::move_previous_big_word, VimMotion::previous_big_word},
     {VimAction::move_big_word_end, VimMotion::big_word_end},
     {VimAction::move_previous_word_end, VimMotion::previous_word_end},
     {VimAction::move_previous_big_word_end, VimMotion::previous_big_word_end},
     {VimAction::move_display_down, VimMotion::display_down},
     {VimAction::move_display_up, VimMotion::display_up},
     {VimAction::move_to_column, VimMotion::column},
     {VimAction::move_display_line_start, VimMotion::display_line_start},
     {VimAction::move_display_line_end, VimMotion::display_line_end},
     {VimAction::move_display_line_middle, VimMotion::display_line_middle},
     {VimAction::move_line_middle, VimMotion::line_middle},
     {VimAction::move_display_line_first_non_blank, VimMotion::display_line_first_non_blank},
     {VimAction::move_display_line_last_non_blank, VimMotion::display_line_last_non_blank},
     {VimAction::move_last_non_blank, VimMotion::last_non_blank},
     {VimAction::move_first_non_blank_below, VimMotion::first_non_blank_below},
     {VimAction::move_matching_pair, VimMotion::matching_pair},
     {VimAction::move_mark_line, VimMotion::mark_line},
     {VimAction::move_mark_exact, VimMotion::mark_exact},
     {VimAction::move_paragraph_backward, VimMotion::paragraph_backward},
     {VimAction::move_paragraph_forward, VimMotion::paragraph_forward},
     {VimAction::move_sentence_backward, VimMotion::sentence_backward},
     {VimAction::move_sentence_forward, VimMotion::sentence_forward}}};

// g の後ろの鍵 → 動作（ADR 0027 / Issue #222 / ADR 0057 の決定 2 / ADR 0144 の決定 4 /
// ADR 0147 の決定 1・8 / ADR 0015 の決定 9・10・14 / #1039 の gv gi / ADR 0152 の追補 #1037 /
// ADR 0028 の追補 #1032 の gI / #1617 の gn gN と表示だけの ga g8 g<C-g> g< gV gs /
// ADR 0190 の決定 8 の gd / #1939 の gl / ADR 0191 の決定 4 の gr / 決定 5 の gO / #2191 の
// g<Tab>）。 ここに無い鍵は g を打ち消して失敗する（Vim の nv_g_cmd の clearopbeep と、Nib
// に無い命令で本文か キャレットを変える鍵・一覧は #1617 の out/1617-fix/g-keys.md）。
constexpr std::array<VimBinding, 39> g_bindings{
    {{U'g', VimAction::move_document_first},
     {U'e', VimAction::move_previous_word_end},
     {U'E', VimAction::move_previous_big_word_end},
     {U't', VimAction::next_tab},
     {U'T', VimAction::previous_tab},
     {tab_character, VimAction::last_tab},
     {U'j', VimAction::move_display_down},
     {U'k', VimAction::move_display_up},
     {U'0', VimAction::move_display_line_start},
     {U'$', VimAction::move_display_line_end},
     {U'm', VimAction::move_display_line_middle},
     {U'M', VimAction::move_line_middle},
     {U'^', VimAction::move_display_line_first_non_blank},
     {U'_', VimAction::move_last_non_blank},
     {U'J', VimAction::join_lines_raw},
     {U'~', VimAction::toggle_case_operator},
     {U'u', VimAction::lower_case_operator},
     {U'U', VimAction::upper_case_operator},
     {U'v', VimAction::reselect_visual},
     {U'i', VimAction::insert_at_last_insert},
     {U'I', VimAction::insert_at_column_one},
     {control_a_character, VimAction::increment_sequence},
     {control_x_character, VimAction::decrement_sequence},
     {U';', VimAction::change_older},
     {U',', VimAction::change_newer},
     {U'&', VimAction::repeat_substitute_all},
     {U'n', VimAction::select_next_match},
     {U'N', VimAction::select_previous_match},
     {U'a', VimAction::show_character},
     {control_g_character, VimAction::show_information},
     {U'<', VimAction::show_information},
     {U'V', VimAction::show_information},
     {U's', VimAction::show_information},
     {U'8', VimAction::show_character_bytes},
     {U'd', VimAction::language_definition},
     {U'l', VimAction::language_diagnostic},
     {U'r', VimAction::prefix_g_references},
     {U'O', VimAction::language_symbols},
     {U'c', VimAction::comment_operator}}};

// 保留を立てる鍵 → オペレータ（ADR 0015 の決定 1・10・11）。同じ行の鍵を保留の後ろで押すと
// 行単位（dd g~g~ >>）。
constexpr std::array<VimOperatorBinding, 9> operator_bindings{
    {{VimAction::remove_operator, VimOperator::remove},
     {VimAction::change_operator, VimOperator::change},
     {VimAction::yank_operator, VimOperator::yank},
     {VimAction::toggle_case_operator, VimOperator::toggle_case},
     {VimAction::lower_case_operator, VimOperator::lower_case},
     {VimAction::upper_case_operator, VimOperator::upper_case},
     {VimAction::shift_right_operator, VimOperator::shift_right},
     {VimAction::shift_left_operator, VimOperator::shift_left},
     {VimAction::comment_operator, VimOperator::comment}}};

// 保留の後ろで行単位になる、オペレータの鍵とは別の鍵（g~~ の ~・guu の u・gUU の U。Vim の
// nv_tilde・nv_undo・nv_Undo がオペレータに読み替える・ADR 0015 の決定 10。gcc の c は
// vim-commentary の行の形・ADR 0165 の追補 A5）。
constexpr std::array<VimOperatorBinding, 4> doubled_bindings{
    {{VimAction::toggle_case_character, VimOperator::toggle_case},
     {VimAction::undo, VimOperator::lower_case},
     {VimAction::undo_line, VimOperator::upper_case},
     {VimAction::change_operator, VimOperator::comment}}};

// z の後ろの鍵 → 動作（ADR 0145 の決定 5・ADR 0146 の決定 2・9）。横送りの 6 鍵と、縦の位置合わせの
// 8 鍵（zt zz zb z<CR> z. z- z+ z^）。ここに無い鍵は Vim と同じく失敗して後ろを打ち切る。
constexpr std::array<VimBinding, 14> z_bindings{
    {{U'l', VimAction::scroll_column_right},
     {U'h', VimAction::scroll_column_left},
     {U'L', VimAction::scroll_half_width_right},
     {U'H', VimAction::scroll_half_width_left},
     {U's', VimAction::scroll_caret_to_left},
     {U'e', VimAction::scroll_caret_to_right},
     {U't', VimAction::align_top},
     {U'z', VimAction::align_center},
     {U'b', VimAction::align_bottom},
     {carriage_return_character, VimAction::align_top_first_non_blank},
     {U'.', VimAction::align_center_first_non_blank},
     {U'-', VimAction::align_bottom_first_non_blank},
     {U'+', VimAction::align_below_window_top_first_non_blank},
     {U'^', VimAction::align_above_window_bottom_first_non_blank}}};

// `Ctrl-w` の後ろの鍵 → 窓の命令（ADR 0148 の決定 7）。`Ctrl-c` は載せない（待ちを取り消すだけ・
// 2026-12-25 の追補）。
constexpr std::array<VimWindowBinding, 26> window_bindings{
    {{U's', VimWindowCommand::split_horizontal},
     {U'S', VimWindowCommand::split_horizontal},
     {control_s_character, VimWindowCommand::split_horizontal},
     {U'v', VimWindowCommand::split_vertical},
     {control_v_character, VimWindowCommand::split_vertical},
     {U'w', VimWindowCommand::next},
     {U'W', VimWindowCommand::next},
     {U'p', VimWindowCommand::next},
     {control_w_character, VimWindowCommand::next},
     {U'h', VimWindowCommand::left},
     {control_h_character, VimWindowCommand::left},
     {U'j', VimWindowCommand::down},
     {line_feed, VimWindowCommand::down},
     {U'k', VimWindowCommand::up},
     {control_k_character, VimWindowCommand::up},
     {U'l', VimWindowCommand::right},
     {control_l_character, VimWindowCommand::right},
     {U'c', VimWindowCommand::close},
     {U'q', VimWindowCommand::close},
     {control_q_character, VimWindowCommand::close},
     {U'o', VimWindowCommand::only},
     {control_o_character, VimWindowCommand::only},
     {U'n', VimWindowCommand::new_pane},
     {control_n_character, VimWindowCommand::new_pane},
     {U'x', VimWindowCommand::exchange},
     {control_x_character, VimWindowCommand::exchange}}};

// `Ctrl-w` の後ろの鍵 → 枠の大きさの変え方（ADR 0148 の 2026-11-22 の追補の決定 4・本物の Vim
// の実測の表）。`=` は向きを問わない（even）。
constexpr std::array<VimWindowResizeBinding, 7> window_resize_bindings{
    {{U'>', PaneDimension::width, PaneResize::grow, PaneResize::grow},
     {U'<', PaneDimension::width, PaneResize::shrink, PaneResize::shrink},
     {U'+', PaneDimension::height, PaneResize::grow, PaneResize::grow},
     {U'-', PaneDimension::height, PaneResize::shrink, PaneResize::shrink},
     {U'=', PaneDimension::width, PaneResize::even, PaneResize::even},
     {U'_', PaneDimension::height, PaneResize::maximize, PaneResize::set},
     {U'|', PaneDimension::width, PaneResize::maximize, PaneResize::set}}};

// 縦の位置合わせの動作 → 置く所・最初の非空白へ動かすか・行の選び方（ADR 0146 の決定 2・9・
// CPP-012）。
constexpr std::array<VimScreenAlignmentBinding, 8> screen_alignment_bindings{
    {{VimAction::align_top, {VimScreenPlace::top, false, VimAlignedLine::caret}},
     {VimAction::align_center, {VimScreenPlace::center, false, VimAlignedLine::caret}},
     {VimAction::align_bottom, {VimScreenPlace::bottom, false, VimAlignedLine::caret}},
     {VimAction::align_top_first_non_blank, {VimScreenPlace::top, true, VimAlignedLine::caret}},
     {VimAction::align_center_first_non_blank,
      {VimScreenPlace::center, true, VimAlignedLine::caret}},
     {VimAction::align_bottom_first_non_blank,
      {VimScreenPlace::bottom, true, VimAlignedLine::caret}},
     {VimAction::align_below_window_top_first_non_blank,
      {VimScreenPlace::top, true, VimAlignedLine::below_window}},
     {VimAction::align_above_window_bottom_first_non_blank,
      {VimScreenPlace::bottom, true, VimAlignedLine::above_window}}}};

// 空白だけで切る（Vim の WORD の）移動。ほかの語の移動は文字の種類の表で切る（Issue #222）。
constexpr std::array<VimMotion, 5> big_word_motions{
    {VimMotion::next_big_word, VimMotion::previous_big_word, VimMotion::big_word_end,
     VimMotion::big_word_end_for_change, VimMotion::previous_big_word_end}};

// i / a の後ろの鍵 → テキストオブジェクトの表（ADR 0031 の決定 1 / CPP-012）。b は paren、
// B は brace、閉じ括弧の鍵は開き括弧と同じ行（Vim 9.1 で実測）。ここに無い鍵は取消。
constexpr std::array<VimTextObjectBinding, 18> text_object_bindings{
    {{U'w', VimTextObject::word},
     {U'W', VimTextObject::big_word},
     {U'\"', VimTextObject::double_quote},
     {U'\'', VimTextObject::single_quote},
     {U'`', VimTextObject::backtick},
     {U'(', VimTextObject::paren},
     {U')', VimTextObject::paren},
     {U'b', VimTextObject::paren},
     {U'{', VimTextObject::brace},
     {U'}', VimTextObject::brace},
     {U'B', VimTextObject::brace},
     {U'[', VimTextObject::bracket},
     {U']', VimTextObject::bracket},
     {U'<', VimTextObject::angle},
     {U'>', VimTextObject::angle},
     {U'p', VimTextObject::paragraph},
     {U's', VimTextObject::sentence},
     {U't', VimTextObject::tag}}};

// `\\` の後ろの鍵 → イージーモーションの動作の表（ADR 0163 の決定 1・2 / CPP-012）。ここに無い鍵は
// 鳴らして保留を捨て、普通の鍵として流し直す（追補 2026-11-17 の 3）。
constexpr std::array<VimEasyMotionBinding, 9> easymotion_bindings{
    {{U'w', EasyMotionKind::word_start_after},
     {U'b', EasyMotionKind::word_start_before},
     {U'e', EasyMotionKind::word_end_after},
     {U'j', EasyMotionKind::line_below},
     {U'k', EasyMotionKind::line_above},
     {U'f', EasyMotionKind::character_after},
     {U'F', EasyMotionKind::character_before},
     {U's', EasyMotionKind::character_around},
     {U'l', EasyMotionKind::word_start_around}}};

// g の後ろの特別な鍵 → 動作（Issue #1522）。Vim の nv_g_cmd は K_HOME を '0' と同じ case で
// nv_g_home_m_cmd へ、K_END を '$' と同じ case で nv_g_dollar_cmd へ渡す。`g<Home>` は `g0` と同じ
// 動作の行で、`g<End>` は `g$` の着地から空白を左へ越える（nv_g_dollar_cmd の flag・ADR 0147 の
// 決定 9）。K_DOWN と K_UP は 'j' 'k' と同じ case（`g<Down>` は `gj`・#1617 のレビュー L1）。
// Ctrl-a と Ctrl-x は文字に写して上の表を引く（vim_number_control_character）。
constexpr std::array<std::pair<VimSpecialKey, VimAction>, 4> g_special_bindings{
    {{VimSpecialKey::home, VimAction::move_display_line_start},
     {VimSpecialKey::end, VimAction::move_display_line_last_non_blank},
     {VimSpecialKey::arrow_down, VimAction::move_display_down},
     {VimSpecialKey::arrow_up, VimAction::move_display_up}}};

// 終わりの位置を範囲に入れない移動（Vim の exclusive）。$ と e E ge gE g$ g_ g<End> は入れる
// （inclusive）。行単位の j k はどちらでもないので、この表には無い。gj gk は文字単位の
// exclusive（ADR 0144）。g0 gm gM g^ は exclusive（ADR 0147 の決定 1・8）。`%` は inclusive、
// `` `a `` は exclusive（ADR 0152 の決定 3）。`{ } ( )` は exclusive で、本文の端の inclusive は
// 範囲の関数が終わりを行の内容の終わりに置いて表す（Issue #1316）。
constexpr std::array<VimMotion, 22> exclusive_motions{{VimMotion::left,
                                                       VimMotion::right,
                                                       VimMotion::line_start,
                                                       VimMotion::first_non_blank,
                                                       VimMotion::next_word,
                                                       VimMotion::previous_word,
                                                       VimMotion::wrap_right,
                                                       VimMotion::wrap_left,
                                                       VimMotion::next_big_word,
                                                       VimMotion::previous_big_word,
                                                       VimMotion::display_down,
                                                       VimMotion::display_up,
                                                       VimMotion::column,
                                                       VimMotion::display_line_start,
                                                       VimMotion::display_line_middle,
                                                       VimMotion::line_middle,
                                                       VimMotion::display_line_first_non_blank,
                                                       VimMotion::mark_exact,
                                                       VimMotion::paragraph_backward,
                                                       VimMotion::paragraph_forward,
                                                       VimMotion::sentence_backward,
                                                       VimMotion::sentence_forward}};

// 飛ぶ移動（Vim の `:help jump-motions`・ADR 0152 の決定 4）。前の位置を `''` `` `` `` に置く。
// 検索の 6 つの鍵も飛ぶが、移動の表の外なので検索の写し先が置く。
constexpr std::array<VimMotion, 12> jump_motions{
    {VimMotion::document_first, VimMotion::document_last, VimMotion::screen_top,
     VimMotion::screen_middle, VimMotion::screen_bottom, VimMotion::matching_pair,
     VimMotion::mark_line, VimMotion::mark_exact, VimMotion::paragraph_backward,
     VimMotion::paragraph_forward, VimMotion::sentence_backward, VimMotion::sentence_forward}};

// 表の中でその動作を指す行の数。ちょうど 1 でなければ表が動作の一覧とずれている。
[[nodiscard]] constexpr std::size_t rows_for(VimAction action) noexcept
{
    std::size_t rows = 0;
    for (const VimActionBinding binding : action_groups)
    {
        if (binding.action == action)
        {
            ++rows;
        }
    }
    return rows;
}

[[nodiscard]] constexpr bool every_action_has_one_row() noexcept
{
    for (std::size_t value = 0; value < vim_action_count; ++value)
    {
        if (rows_for(static_cast<VimAction>(value)) != 1)
        {
            return false;
        }
    }
    return true;
}

static_assert(action_groups.size() == vim_action_count,
              "the action-to-group table has one row per action (CPP-012)");
static_assert(every_action_has_one_row(),
              "every action has exactly one row; a missing or repeated row fails here (CPP-002)");

// 縦の位置合わせの大分類の動作は、意味の表にちょうど 1 行（ADR 0146 の決定 2）。
[[nodiscard]] constexpr bool every_alignment_has_one_row() noexcept
{
    for (const VimActionBinding binding : action_groups)
    {
        std::size_t rows = 0;
        for (const VimScreenAlignmentBinding row : screen_alignment_bindings)
        {
            rows += static_cast<std::size_t>(row.action == binding.action);
        }
        if (rows != static_cast<std::size_t>(binding.group == VimActionGroup::screen_alignment))
        {
            return false;
        }
    }
    return true;
}

static_assert(
    every_alignment_has_one_row(),
    "only the vertical alignment actions have exactly one row in the meaning table (CPP-012)");

// 'whichwrap' の左右の動作の組（#2213）: 行の端で止まる動作・行をまたぐ動作。Vim の nv_left /
// nv_right は鍵によらず同じ道で、違うのは端で隣の行へ移るかだけ。
constexpr std::array<std::pair<VimAction, VimAction>, 2> horizontal_pairs{{
    {VimAction::move_left, VimAction::space_left},
    {VimAction::move_right, VimAction::space_right},
}};

// 'whichwrap' が名指す NORMAL / VISUAL の左右の文字の鍵（#2213）:
// 鍵・旗の鍵。向き（どちらの組か）は normal_bindings
// の行（vim_action_for）から引き、ここに動作を書かない（レビュー m3）。
constexpr std::array<std::pair<char32_t, VimWrapKey>, 3> horizontal_characters{{
    {U'h', VimWrapKey::h},
    {U'l', VimWrapKey::l},
    {U' ', VimWrapKey::space},
}};

// 特別な鍵: 鍵・旗の鍵・向き。特別な鍵の動作の行はここだけ（normal_special と visual_special は
// この表を引く）。
constexpr std::array<std::tuple<VimSpecialKey, VimWrapKey, VimAction>, 3> horizontal_specials{{
    {VimSpecialKey::backspace, VimWrapKey::backspace, VimAction::move_left},
    {VimSpecialKey::arrow_left, VimWrapKey::arrow_left, VimAction::move_left},
    {VimSpecialKey::arrow_right, VimWrapKey::arrow_right, VimAction::move_right},
}};

// 向きの動作（組のどちらでも）を、旗があればまたぐ側・無ければ止まる側へ。
[[nodiscard]] std::optional<VimAction> wrapped_or_stopped(std::optional<VimAction> action,
                                                          bool wraps) noexcept
{
    for (const auto &[stopped, wrapping] : horizontal_pairs)
    {
        if (action == stopped || action == wrapping)
        {
            return wraps ? wrapping : stopped;
        }
    }
    return action;
}

[[nodiscard]] std::optional<VimAction> horizontal_character(char32_t key,
                                                            VimWhichWrap wraps) noexcept
{
    for (const auto &[bound, wrap_key] : horizontal_characters)
    {
        if (bound == key)
        {
            return wrapped_or_stopped(vim_action_for(key), vim_wraps(wraps, wrap_key));
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<VimAction> horizontal_special(VimSpecialKey key,
                                                          VimWhichWrap wraps) noexcept
{
    for (const auto &[bound, wrap_key, direction] : horizontal_specials)
    {
        if (bound == key)
        {
            return wrapped_or_stopped(direction, vim_wraps(wraps, wrap_key));
        }
    }
    return std::nullopt;
}
} // namespace

[[nodiscard]] std::optional<VimAction> vim_horizontal_action_for(const VimKey &key,
                                                                 VimWhichWrap wraps) noexcept
{
    if (const auto *const character = std::get_if<VimCharacter>(&key))
    {
        return horizontal_character(character->code, wraps);
    }
    if (const auto *const special = std::get_if<VimSpecialKey>(&key))
    {
        return horizontal_special(*special, wraps);
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<VimAction> vim_action_for(char32_t key) noexcept
{
    for (const VimBinding binding : normal_bindings)
    {
        if (binding.key == key)
        {
            return binding.action;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<VimAction> vim_g_action_for(char32_t key) noexcept
{
    for (const VimBinding binding : g_bindings)
    {
        if (binding.key == key)
        {
            return binding.action;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<VimAction> vim_g_action_for(VimSpecialKey key) noexcept
{
    for (const auto &[special, action] : g_special_bindings)
    {
        if (special == key)
        {
            return action;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<VimAction> vim_z_action_for(char32_t key) noexcept
{
    for (const VimBinding binding : z_bindings)
    {
        if (binding.key == key)
        {
            return binding.action;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<VimWindowCommand> vim_window_command_for(char32_t key) noexcept
{
    for (const VimWindowBinding binding : window_bindings)
    {
        if (binding.key == key)
        {
            return binding.command;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<VimWindowResizeBinding> vim_window_resize_for(char32_t key) noexcept
{
    for (const VimWindowResizeBinding binding : window_resize_bindings)
    {
        if (binding.key == key)
        {
            return binding;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<char32_t> vim_window_control_character(VimSpecialKey key) noexcept
{
    switch (key)
    {
    case VimSpecialKey::control_v:
        return control_v_character;
    case VimSpecialKey::control_w:
        return control_w_character;
    case VimSpecialKey::control_o:
        return control_o_character;
    case VimSpecialKey::control_n:
        return control_n_character;
    case VimSpecialKey::control_x:
        return control_x_character;
    // `Ctrl-w <BS>` は `Ctrl-w Ctrl-h`（Vim 9.1 の実測）。録画の 0x08 は
    // `<BS>` に読み戻る（#2219）。
    case VimSpecialKey::backspace:
        return control_h_character;
    case VimSpecialKey::escape:
    case VimSpecialKey::enter:
    case VimSpecialKey::arrow_left:
    case VimSpecialKey::arrow_right:
    case VimSpecialKey::arrow_up:
    case VimSpecialKey::arrow_down:
    case VimSpecialKey::control_r:
    case VimSpecialKey::home:
    case VimSpecialKey::end:
    case VimSpecialKey::page_up:
    case VimSpecialKey::page_down:
    case VimSpecialKey::control_d:
    case VimSpecialKey::control_u:
    case VimSpecialKey::control_f:
    case VimSpecialKey::control_b:
    case VimSpecialKey::control_a:
    case VimSpecialKey::control_e:
    case VimSpecialKey::control_y:
    case VimSpecialKey::delete_key:
    case VimSpecialKey::control_p:
    case VimSpecialKey::control_t:
        return std::nullopt;
    }
    std::unreachable();
}

[[nodiscard]] std::optional<char32_t> vim_number_control_character(VimSpecialKey key) noexcept
{
    switch (key)
    {
    case VimSpecialKey::control_a:
        return control_a_character;
    case VimSpecialKey::control_x:
        return control_x_character;
    case VimSpecialKey::escape:
    case VimSpecialKey::enter:
    case VimSpecialKey::backspace:
    case VimSpecialKey::arrow_left:
    case VimSpecialKey::arrow_right:
    case VimSpecialKey::arrow_up:
    case VimSpecialKey::arrow_down:
    case VimSpecialKey::control_r:
    case VimSpecialKey::home:
    case VimSpecialKey::end:
    case VimSpecialKey::page_up:
    case VimSpecialKey::page_down:
    case VimSpecialKey::control_d:
    case VimSpecialKey::control_u:
    case VimSpecialKey::control_f:
    case VimSpecialKey::control_b:
    case VimSpecialKey::control_v:
    case VimSpecialKey::control_w:
    case VimSpecialKey::control_o:
    case VimSpecialKey::control_e:
    case VimSpecialKey::control_y:
    case VimSpecialKey::delete_key:
    case VimSpecialKey::control_n:
    case VimSpecialKey::control_p:
    case VimSpecialKey::control_t:
        return std::nullopt;
    }
    std::unreachable();
}

[[nodiscard]] std::optional<VimWindowCommand> vim_window_command_for(VimSpecialKey key) noexcept
{
    return vim_window_control_character(key).and_then(
        [](char32_t character) { return vim_window_command_for(character); });
}

[[nodiscard]] VimWordClass vim_motion_word_class(VimMotion motion) noexcept
{
    for (const VimMotion entry : big_word_motions)
    {
        if (entry == motion)
        {
            return VimWordClass::big_word;
        }
    }
    return VimWordClass::word;
}

[[nodiscard]] std::optional<VimActionGroup> vim_group_for(VimAction action) noexcept
{
    for (const VimActionBinding binding : action_groups)
    {
        if (binding.action == action)
        {
            return binding.group;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<LanguageQueryKind> vim_language_query_for(VimAction action) noexcept
{
    if (action == VimAction::language_definition)
    {
        return LanguageQueryKind::definition;
    }
    if (action == VimAction::language_symbols)
    {
        return LanguageQueryKind::symbols;
    }
    return action == VimAction::language_hover ? std::optional{LanguageQueryKind::hover}
                                               : std::nullopt;
}

[[nodiscard]] std::optional<VimScreenAlignment> vim_screen_alignment_for(VimAction action) noexcept
{
    for (const VimScreenAlignmentBinding binding : screen_alignment_bindings)
    {
        if (binding.action == action)
        {
            return binding.alignment;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<VimMotion> vim_motion_for(VimAction action) noexcept
{
    for (const VimMotionBinding binding : motion_bindings)
    {
        if (binding.action == action)
        {
            return binding.motion;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<VimOperator> vim_operator_for(VimAction action) noexcept
{
    for (const VimOperatorBinding binding : operator_bindings)
    {
        if (binding.action == action)
        {
            return binding.operation;
        }
    }
    return std::nullopt;
}

[[nodiscard]] bool vim_operator_doubles(VimOperator operation, VimAction action) noexcept
{
    // `gcgc` は `gcc` の別名ではなく、vim-commentary と Neovim では周りのコメントの行の塊を外す
    // テキストオブジェクト（ADR 0165 の決定 1）。この段では作らないので、`gc` の二度打ちは行単位に
    // しない（保留の後ろの知らない鍵として失敗する・`gcc` は下の doubled_bindings の 1 行・追補
    // A5）。
    if (vim_operator_for(action) == operation && operation != VimOperator::comment)
    {
        return true;
    }
    for (const VimOperatorBinding binding : doubled_bindings)
    {
        if (binding.action == action && binding.operation == operation)
        {
            return true;
        }
    }
    return false;
}

[[nodiscard]] std::optional<EasyMotionKind> vim_easymotion_kind_for(char32_t key) noexcept
{
    for (const VimEasyMotionBinding binding : easymotion_bindings)
    {
        if (binding.key == key)
        {
            return binding.kind;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<VimTextObject> vim_text_object_for(char32_t key) noexcept
{
    for (const VimTextObjectBinding binding : text_object_bindings)
    {
        if (binding.key == key)
        {
            return binding.object;
        }
    }
    return std::nullopt;
}

[[nodiscard]] bool vim_motion_is_jump(VimMotion motion) noexcept
{
    for (const VimMotion entry : jump_motions)
    {
        if (entry == motion)
        {
            return true;
        }
    }
    return false;
}

[[nodiscard]] bool vim_motion_is_exclusive(VimMotion motion) noexcept
{
    for (const VimMotion entry : exclusive_motions)
    {
        if (entry == motion)
        {
            return true;
        }
    }
    return false;
}
} // namespace nenenib::core
