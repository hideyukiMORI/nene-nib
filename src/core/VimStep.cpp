#include "VimStep.hpp"
#include "PaneSizing.hpp"
#include "VimStepDetail.hpp"
#include "VimWindowResizeBinding.hpp"

#include "DiagnosticCommand.hpp"
#include "ScrollBounds.hpp"
#include "TabDestination.hpp"
#include "TabJump.hpp"
#include "TabJumpDirection.hpp"
#include "VimAction.hpp"
#include "VimActionGroup.hpp"
#include "VimAlignedLine.hpp"
#include "VimCaret.hpp"
#include "VimCharacterSearchInvocation.hpp"
#include "VimClipboardText.hpp"
#include "VimCursorCorrect.hpp"
#include "VimCursorWindow.hpp"
#include "VimDisplayLineEdge.hpp"
#include "VimHorizontalScroll.hpp"
#include "VimKeyTable.hpp"
#include "VimLayoutNeed.hpp"
#include "VimMarkEdits.hpp"
#include "VimNoEffect.hpp"
#include "VimPutSide.hpp"
#include "VimScreenGeometry.hpp"
#include "VimScreenPlace.hpp"
#include "VimScreenRows.hpp"
#include "VimScrollDirection.hpp"
#include "VimSelect.hpp"
#include "VimTextObjectCancel.hpp"
#include "VimTextObjectOutcome.hpp"
#include "VimTextObjectRange.hpp"
#include "VimTextObjectRequest.hpp"
#include "VimToplineSettle.hpp"
#include "VimToplineUpdate.hpp"
#include "VimToplineWindow.hpp"
#include "VisualPosition.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::core
{
using detail::aligned_screen;
using detail::appended_recording;
using detail::auto_indent_noted;
using detail::block_line_end_state;
using detail::cancelled;
using detail::caret_on_line;
using detail::carriage_return_character;
using detail::change_marked;
using detail::characters_between;
using detail::combined_count;
using detail::command_motion_recorded;
using detail::completed_character_search;
using detail::completed_text_object;
using detail::count_digit_dropped;
using detail::count_of;
using detail::counted;
using detail::counts_as_digit;
using detail::decimal_base;
using detail::display_view;
using detail::drops_count_digit;
using detail::entered_insert;
using detail::escaped_or_refused;
using detail::exclusive_range;
using detail::failed;
using detail::finished_input_wait;
using detail::forward_characters;
using detail::home_uncounted;
using detail::horizontal_action;
using detail::input_action;
using detail::insert_character;
using detail::insert_register_step;
using detail::insert_restart_noted;
using detail::insert_special;
using detail::insert_start_kept;
using detail::insert_started;
using detail::joined;
using detail::jump_list_action;
using detail::laid_out_motion;
using detail::landed_column;
using detail::landed_step;
using detail::landing_of;
using detail::line_below;
using detail::line_of;
using detail::macro_record_action;
using detail::macro_recorded;
using detail::motion_range;
using detail::motion_step;
using detail::numbered;
using detail::operated;
using detail::operated_on_lines;
using detail::operated_to_line_end;
using detail::operation_of;
using detail::operator_start;
using detail::page_step;
using detail::pending_operator;
using detail::performed;
using detail::put_step;
using detail::register_read;
using detail::register_selection_of;
using detail::repeated_change;
using detail::repeated_character_search;
using detail::replacement_key;
using detail::replayed_macro;
using detail::requested_layout;
using detail::requested_viewport;
using detail::reselected_visual;
using detail::resolved_count;
using detail::rested_in;
using detail::rested_mode;
using detail::scroll_action;
using detail::search_action;
using detail::searched_key;
using detail::selected_register;
using detail::shifted_line;
using detail::single_step;
using detail::started_character_search;
using detail::started_macro;
using detail::started_prefix;
using detail::started_replacement;
using detail::swapped_characters;
using detail::tab_action;
using detail::text_object_action;
using detail::vim_recorded;
using detail::visual_acted;
using detail::visual_character;
using detail::visual_left;
using detail::visual_special;
using detail::wanted_after;
using detail::wanted_column_of;
using detail::window_started;

namespace
{
// Ctrl-r は文字としては制御文字なので、表に載せる値は名前で書く（原文に制御文字を置かない）。
constexpr char32_t control_r_character = 0x12;

constexpr char32_t control_b_character = 0x02;

constexpr char32_t control_d_character = 0x04;

constexpr char32_t control_f_character = 0x06;
constexpr char32_t control_e_character = 0x05;
constexpr char32_t control_y_character = 0x19;
constexpr char32_t control_t_character = 0x14;

constexpr char32_t control_u_character = 0x15;

// ---------------------------------------------------------------- 鍵から動作へ

} // namespace

namespace detail
{
// i a I A。回数は o / O と同じで、Esc のときに入力を残りの回数だけ繰り返す（ADR 0028 の
// 決定 2 の機構をそのまま使う。`3ifoo<Esc>` が foofoofoo になるのは Vim も同じ）。VISUAL の
// 文字単位と行単位の `I` `A`（#1436）も同じ入口を通る。
[[nodiscard]] VimStep entered_insert(const VimState &state, Offset caret)
{
    VimState next = vim_resting_from(state, state.unnamed_register);
    next.mode = VimMode::insert;
    const std::size_t count = count_of(state.count);
    if (count > single_step)
    {
        next.insert_repeat = VimInsertRepeat{count - single_step, VimRecordedKeys::from({})};
    }
    return VimStep{std::move(next), VimMoveTo{caret}};
}
} // namespace detail

namespace
{
// x X s が Vim の nv_optrans で流す `dl` `dh` `cl` の移動（#2213）。'whichwrap' の `l` `h` があれば
// 行をまたぐ移動（`<Space>` `<BS>` と同じ）で、旗 → またぐかは鍵 `l` `h` の行を引く 1 本。
[[nodiscard]] VimMotion character_motion(const VimEditorView &view, char32_t key, VimMotion plain)
{
    return vim_horizontal_action_for(VimKey{VimCharacter{key}}, view.whichwrap)
        .and_then(vim_motion_for)
        .value_or(plain);
}

// x。保留中のオペレータの無い削除なので、範囲を作って同じ 1 本（performed）に流す。'whichwrap'
// の `l` があれば `dl` と同じ道で行をまたぐ（#2213）。
[[nodiscard]] VimStep removed_character(const VimState &state, const VimEditorView &view)
{
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const VimMotion motion = character_motion(view, U'l', VimMotion::right);
    if (motion == VimMotion::right)
    {
        return performed(
            state, view, caret,
            characters_between(caret, forward_characters(text, caret, count_of(state.count))));
    }
    // 旗があれば `s` と同じく保留の `d` を立てて `dl` の道へ流す（exclusive
    // の言い換え・行の単位への 読み替え・レジスタは `dl` と同じ）。
    VimState with = state;
    with.pending = VimPendingOperator{VimOperator::remove, std::nullopt};
    return operated(with, view, motion);
}

// X。`dh` の範囲（行頭で止まる・行をまたがない）を x と同じ 1 本（performed）に流す。行頭では
// 空の範囲で、`dh` と同じく失敗の印は付けずレジスタも書かない（Vim 9.1 で実測・Issue #206）。
// 'whichwrap' の `h` があれば x と同じく保留の `d` を立てて `dh` の道へ流す（範囲が 1 桁目で
// 終わるときの exclusive の言い換えと行の単位への読み替えも `dh` と同じ・#2213）。
[[nodiscard]] VimStep removed_character_before(const VimState &state, const VimEditorView &view)
{
    const VimMotion motion = character_motion(view, U'h', VimMotion::left);
    if (motion != VimMotion::left)
    {
        VimState with = state;
        with.pending = VimPendingOperator{VimOperator::remove, std::nullopt};
        return operated(with, view, motion);
    }
    const auto range = motion_range(view, motion, count_of(state.count), VimOperator::remove);
    if (!range.has_value())
    {
        return failed(cancelled(state), VimRepeatFailure::not_moved);
    }
    return performed(state, view, view.selection.caret, range.value());
}
} // namespace

namespace detail
{
// 表から引いた移動を文字組みに合わせる。gj gk は画面行の着地が解けていなければ（文字組みが無効・
// 幅 0 や nowrap の text）j k と同じ（ADR 0144 の決定 4・Vim の nv_gomove も nowrap では j k）。
[[nodiscard]] std::optional<VimMotion> laid_out_motion(const VimEditorView &view, VimAction action)
{
    const auto motion = vim_motion_for(action);
    if (view.row_landing.has_value() || !motion.has_value())
    {
        return motion;
    }
    if (motion.value() == VimMotion::display_down)
    {
        return VimMotion::down;
    }
    return motion.value() == VimMotion::display_up ? VimMotion::up : motion;
}
} // namespace detail

namespace
{
// 表から引ける移動は 1 本にまとめる（表に無い動作はここへ来ない）。
[[nodiscard]] VimStep moved_step(const VimState &state, const VimEditorView &view, VimAction action)
{
    const auto motion = laid_out_motion(view, action);
    if (!motion.has_value())
    {
        return cancelled(state);
    }
    return motion_step(state, view, motion.value());
}

[[nodiscard]] std::size_t limited_amount(std::size_t amount, std::size_t total) noexcept
{
    return std::min(amount, total);
}
} // namespace

namespace detail
{
[[nodiscard]] LineNumber shifted_line(LineNumber line, std::size_t amount, std::size_t total,
                                      VimScrollDirection direction) noexcept
{
    switch (direction)
    {
    case VimScrollDirection::up:
        return LineNumber{line.value > amount ? line.value - amount : 1};
    case VimScrollDirection::down:
    {
        const std::size_t current = std::min(line.value, total);
        return LineNumber{current + std::min(amount, total - current)};
    }
    }
    std::unreachable();
}
} // namespace detail

namespace
{
[[nodiscard]] LineNumber half_page_top(const VimEditorView &view, std::size_t amount,
                                       VimScrollDirection direction)
{
    switch (direction)
    {
    case VimScrollDirection::up:
        return shifted_line(vim_viewport_of(view).first_visible, amount, view.text.line_count(),
                            direction);
    case VimScrollDirection::down:
        break;
    }
    const LineNumber last_filled =
        first_visible_within(LineNumber{view.text.line_count()}, view.text.line_count(),
                             vim_viewport_of(view).visible_lines, ScrollExtent::filled_viewport);
    if (vim_viewport_of(view).first_visible.value >= last_filled.value)
    {
        return vim_viewport_of(view).first_visible;
    }
    return shifted_line(vim_viewport_of(view).first_visible, amount, last_filled.value, direction);
}

// 末尾まで見えている窓から前へ 1 画面送れないか（Vim の onepage の FAIL
// は、窓の先頭が末尾から余白の 行数の内側にあるとき・#1099）。余白 0
// では先頭が最終行のときだけで、今までと同じ。
[[nodiscard]] bool forward_page_fails(const VimEditorView &view, LineNumber first) noexcept
{
    return first.value + view.scroll_margin >= view.text.line_count();
}

// 1 画面の送りの量（Vim の get_scroll_overlap の重なりを引いた行数・1 論理行 = 1 画面行）。
// 重なりは高さ 5 以上で 2 行・4 で 1 行・3 以下で 0 行（h1 + h2 + h3 と h2 + h3 + h4 が
// 高さ − 2 に収まるかで決まる・#1229・ADR 0019 の追補）。後ろへは本文の末尾で重なりが減る
// （back_overlap）。
[[nodiscard]] std::size_t page_advance(const VimEditorView &view) noexcept
{
    const std::size_t height =
        std::max<std::size_t>(vim_viewport_of(view).visible_lines, single_step);
    constexpr std::size_t two_line_overlap_height = 5;
    constexpr std::size_t one_line_overlap_height = 4;
    if (height >= two_line_overlap_height)
    {
        return height - 2;
    }
    return height == one_line_overlap_height ? height - 1 : height;
}

// 後ろへの 1 周の重なり（Vim の get_scroll_overlap の BACKWARD は先頭の 1 つ上から botline_forw で
// 下へ数え、本文の末尾より先の行は MAXCOL で重なりを打ち切る）。先頭が最終行なら 0 行、その 1 つ
// 上なら高々 1 行（#1229 のレビュー R0-1）。前へは窓の下の行から上へ数えるので本文の中で収まる。
[[nodiscard]] std::size_t back_overlap(const VimEditorView &view, LineNumber top) noexcept
{
    const std::size_t height =
        std::max<std::size_t>(vim_viewport_of(view).visible_lines, single_step);
    const std::size_t total = view.text.line_count();
    return std::min(height - page_advance(view), total - std::min(top.value, total));
}

// 回数ぶん後ろへ送った先頭と、最後に送れた周のキャレットの行（Vim の onepage の BACKWARD の周）。
// キャレットは周の前の先頭の 1 つ上から重なりの行数だけ下（新しい窓の下端の行）に置き、そこから
// 上へ窓の高さ + 1 行を数える歩きが本文の前へ出たら（`loff.lnum < 1`）先頭を 1 行目にする（送った
// 先頭が 2 行目以下になる周・#1229）。先頭が 1 行目の周は FAIL で止まる。
[[nodiscard]] std::pair<LineNumber, LineNumber> pages_back(const VimEditorView &view,
                                                           std::size_t pages) noexcept
{
    const std::size_t height =
        std::max<std::size_t>(vim_viewport_of(view).visible_lines, single_step);
    LineNumber top = vim_viewport_of(view).first_visible;
    LineNumber caret = top;
    for (std::size_t page = 0; page < pages && top.value > single_step; ++page)
    {
        caret = LineNumber{top.value - single_step + back_overlap(view, top)};
        top = caret.value > height + single_step ? LineNumber{caret.value + single_step - height}
                                                 : LineNumber{single_step};
    }
    return {top, caret};
}

// 回数ぶん前へ送った先頭と、最後に重なりの周が置いたキャレットの行（Vim の onepage の FORWARD の
// 周）。周ごとに FAIL（末尾が見えていて先頭が末尾から余白の内側・#1099）を確かめて止まり、末尾が
// 見えている周（`w_botline > line_count`）は先頭を最終行にしてキャレットを置かず、ほかの周は窓の
// 下の行から重なりを上へ数えた行（先頭 + page_advance）を先頭とキャレットにする。2 周目以降も
// 末尾が見えたら最終行へ行く（回数を掛けた送りの量で止めない・#1261）。
[[nodiscard]] std::pair<LineNumber, std::optional<LineNumber>>
pages_forward(const VimEditorView &view, std::size_t pages) noexcept
{
    const std::size_t total = view.text.line_count();
    const std::size_t height =
        std::max<std::size_t>(vim_viewport_of(view).visible_lines, single_step);
    const std::size_t one_page = page_advance(view);
    LineNumber top = vim_viewport_of(view).first_visible;
    std::optional<LineNumber> caret = std::nullopt;
    for (std::size_t page = 0; page < pages; ++page)
    {
        const bool end_shown = top.value + height - single_step >= total;
        if (end_shown && forward_page_fails(view, top))
        {
            break;
        }
        top = end_shown ? LineNumber{total} : LineNumber{top.value + one_page};
        caret = end_shown ? caret : std::optional{top};
    }
    return {top, caret};
}

// 後ろへの最後の周のキャレットの行。窓の外なら呼び手が窓の中へ入れる。
[[nodiscard]] LineNumber page_back_caret(const VimEditorView &view, std::size_t pages) noexcept
{
    return pages_back(view, pages).second;
}

[[nodiscard]] LineNumber page_top(const VimEditorView &view, std::size_t pages,
                                  VimScrollDirection direction)
{
    switch (direction)
    {
    case VimScrollDirection::down:
        return pages_forward(view, pages).first;
    case VimScrollDirection::up:
        return pages_back(view, pages).first;
    }
    std::unreachable();
}

// 回数ぶんの周の後で cursor_correct の前のキャレットの行（Vim の onepage の周が置いた行・周が
// 置かなければ鍵の前の行）。前へは最後の重なりの周の先頭、後ろへは最後に送れた周の行（#1362）。
[[nodiscard]] LineNumber paged_caret(const VimEditorView &view, std::size_t pages,
                                     VimScrollDirection direction)
{
    const LineNumber before = line_of(view.text, view.selection.caret);
    switch (direction)
    {
    case VimScrollDirection::down:
        return pages_forward(view, pages).second.value_or(before);
    case VimScrollDirection::up:
    {
        const auto [top, caret] = pages_back(view, pages);
        return top == vim_viewport_of(view).first_visible ? before : caret;
    }
    }
    std::unreachable();
}

// 回数つきの Ctrl-f / Ctrl-b が途中の周で端に当たったか（Vim の onepage の FAIL）。端に当たった周は
// 画面の先頭の行を動かさないので、回数を 1 つ減らしても同じ先頭の行になる。
[[nodiscard]] bool page_count_reached_the_end(const VimEditorView &view, std::size_t pages,
                                              VimScrollDirection direction)
{
    return pages > single_step &&
           page_top(view, pages, direction) == page_top(view, pages - single_step, direction);
}

[[nodiscard]] Selection navigated_selection(const VimState &state, const Selection &selection,
                                            Offset caret) noexcept
{
    switch (state.mode)
    {
    case VimMode::normal:
    case VimMode::insert:
        return collapsed_at(caret);
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        return Selection{selection.anchor, caret};
    }
    std::unreachable();
}

[[nodiscard]] VimState navigated_state(const VimState &state, const VimEditorView &view,
                                       Offset caret)
{
    VimState next = state;
    next.count = std::nullopt;
    next.pending = std::nullopt;
    next.wanted_column =
        VimWantedColumn{VimColumnWish::at_column,
                        landed_column(view.text, state.mode, view.selection.anchor, caret)};
    return next;
}

[[nodiscard]] VimStep navigated(const VimState &state, const VimEditorView &view, LineNumber first,
                                LineNumber caret_line)
{
    const Offset caret = vim_first_non_blank(view.text, view.text.line_start(caret_line));
    return VimStep{navigated_state(state, view, caret),
                   VimNavigate{navigated_selection(state, view.selection, caret), first}};
}

[[nodiscard]] VimStep navigated_at(const VimState &state, const VimEditorView &view,
                                   LineNumber first, Offset caret)
{
    return VimStep{navigated_state(state, view, caret),
                   VimNavigate{navigated_selection(state, view.selection, caret), first}};
}

// 画面行の単位の着地（ADR 0144 の決定 5・6）。置き所をモードで寄せ、先頭行の画面行も運ぶ。動かな
// ければ欲しい列も保ち、$ の後は画面行の末尾へ着いたまま行末の欲しい列を保つ。
[[nodiscard]] VimStep row_navigated(const VimState &state, const VimEditorView &view,
                                    const VimDisplayNavigation &target, Offset placed)
{
    const Offset caret = rested_in(view.text, placed, state.mode);
    VimState next = navigated_state(state, view, caret);
    const bool line_end = state.wanted_column.has_value() &&
                          state.wanted_column.value().wish == VimColumnWish::at_line_end;
    if (caret == view.selection.caret || line_end)
    {
        next.wanted_column = state.wanted_column;
    }
    return VimStep{std::move(next), VimNavigate{navigated_selection(state, view.selection, caret),
                                                target.first, target.first_row}};
}

[[nodiscard]] VimStep displayed_moved(const VimState &state, const VimEditorView &view,
                                      const VimDisplayNavigation &target)
{
    if (target.placed.has_value())
    {
        auto step = row_navigated(state, view, target, target.placed.value());
        if (target.scroll_lines.has_value())
        {
            step.next.scroll_lines = VimCount{target.scroll_lines.value()};
        }
        return step;
    }
    auto step = target.preserve_column
                    ? navigated_at(state, view, target.first, view.selection.caret)
                    : navigated(state, view, target.first, target.caret);
    if (target.scroll_lines.has_value())
    {
        step.next.scroll_lines = VimCount{target.scroll_lines.value()};
    }
    return step;
}

// 先頭 first の窓の最後の行（文字組みの無い道は 1 論理行 = 1 画面行）。
[[nodiscard]] LineNumber window_last(const VimEditorView &view, LineNumber first) noexcept
{
    const std::size_t height =
        std::max<std::size_t>(vim_viewport_of(view).visible_lines, single_step);
    return LineNumber{first.value +
                      std::min(height - single_step, view.text.line_count() - first.value)};
}

// 画面移動の効果に先頭の決め直しを載せる（VimToplineSettle・#1232 / #1362）。
[[nodiscard]] VimStep with_topline(VimStep step, VimToplineSettle settle)
{
    if (auto *const navigate = std::get_if<VimNavigate>(&step.effect); navigate != nullptr)
    {
        navigate->topline = settle;
    }
    return step;
}

// 文字組みの道の画面移動。端で失敗した送りは窓とキャレットを解いたとおりに動かし、失敗の印を
// 添える（Vim の onepage の FAIL・#1228）。先頭の決め直しも写す（#1362）。
[[nodiscard]] VimStep displayed_navigation(const VimState &state, const VimEditorView &view,
                                           const VimDisplayNavigation &target)
{
    auto step = with_topline(displayed_moved(state, view, target), target.topline);
    if (!target.failure.has_value())
    {
        return step;
    }
    return failed(std::move(step), target.failure.value());
}

// 新しい窓の先頭 first でキャレットの行を余白の内側へ寄せる（Vim の onepage と halfpage の最後の
// cursor_correct・#1099・ADR 0019 の追補）。文字組みの無い道の窓は 1 論理行 = 1 画面行。
[[nodiscard]] VimCursorWindow correction_window(const VimEditorView &view,
                                                LineNumber first) noexcept
{
    const std::size_t height = vim_viewport_of(view).visible_lines;
    const std::size_t total = view.text.line_count();
    const LineNumber below{first.value + std::min(std::max<std::size_t>(height, single_step),
                                                  total + single_step - first.value)};
    return VimCursorWindow{first, below, height, view.scroll_margin};
}

[[nodiscard]] LineNumber corrected_in(const VimEditorView &view, LineNumber first,
                                      LineNumber caret_line) noexcept
{
    return vim_cursor_corrected(correction_window(view, first), caret_line, view.text.line_count());
}

// 1 画面の送りが FAIL で返った着地（Vim の onepage の FAIL）。キャレットは cursor_correct が置いた
// 行へ同じバイトの桁で入り（beginline を飛ばす・#411）、窓は送った所まで動いたまま、beep_flush
// が残りの鍵を打ち切る（#1228）。先頭の決め直しは vim_failed_page_topline（#1362）。最初の周の
// FAIL で行が動かなければ選択もそのまま置く。
[[nodiscard]] VimToplineSettle failed_page_topline(const VimEditorView &view, LineNumber first,
                                                   LineNumber paged, LineNumber caret_line)
{
    const bool within =
        vim_cursor_within_margins(correction_window(view, first), paged, view.text.line_count());
    return vim_failed_page_topline(line_of(view.text, view.selection.caret), paged, caret_line,
                                   within);
}

[[nodiscard]] VimStep page_failed(const VimState &state, const VimEditorView &view,
                                  LineNumber first, LineNumber paged)
{
    const Offset caret = view.selection.caret;
    const LineNumber before = line_of(view.text, caret);
    const LineNumber caret_line = corrected_in(
        view, first, LineNumber{std::min(paged.value, window_last(view, first).value)});
    const VimToplineSettle settle = failed_page_topline(view, first, paged, caret_line);
    if (first == vim_viewport_of(view).first_visible && caret_line == before)
    {
        return failed(with_topline(VimStep{navigated_state(state, view, caret),
                                           VimNavigate{view.selection, first}},
                                   settle),
                      VimRepeatFailure::not_moved);
    }
    const std::size_t column = caret.value - view.text.line_start(before).value;
    return failed(
        with_topline(
            navigated_at(state, view, first,
                         rested_in(view.text, vim_line_and_column(view.text, caret_line, column),
                                   state.mode)),
            settle),
        VimRepeatFailure::not_moved);
}

// 半画面の送りが端で失敗するか（Vim の nv_halfpage は CTRL-U でカーソルが 1 行目・CTRL-D で
// 最終行のとき halfpage を呼ばずに clearopbeep する・#1228・ADR 0019 の追補）。窓の位置は見ない。
// 格子の画面行の単位は 1 行の中の画面行を送るので、今までどおり端でも動く側に数える（ADR 0144）。
[[nodiscard]] bool half_page_fails(const VimEditorView &view, VimScrollDirection direction)
{
    if (view.layout.enabled && view.layout.unit == VimScrollUnit::row)
    {
        return false;
    }
    const LineNumber line = line_of(view.text, view.selection.caret);
    switch (direction)
    {
    case VimScrollDirection::up:
        return line.value == single_step;
    case VimScrollDirection::down:
        return line.value == view.text.line_count();
    }
    std::unreachable();
}

// 端で失敗した半画面（clearopbeep）。回数と保留を捨て、モード・欲しい列・窓・'scroll' は保つ。
// 失敗の印で `:normal!` と `.` とマクロの残りの鍵を打ち切る（beep_flush・#1228）。
[[nodiscard]] VimStep half_page_failed(const VimState &state)
{
    VimState next = state;
    next.count = std::nullopt;
    next.pending = std::nullopt;
    return failed(VimStep{std::move(next), VimNoEffect{}}, VimRepeatFailure::not_moved);
}

[[nodiscard]] VimStep half_page_step(const VimState &state, const VimEditorView &view,
                                     VimScrollDirection direction)
{
    if (half_page_fails(view, direction))
    {
        return half_page_failed(state);
    }
    if (view.navigation.has_value())
    {
        return displayed_navigation(state, view, view.navigation.value());
    }
    const std::size_t fallback =
        std::max<std::size_t>(vim_viewport_of(view).visible_lines / 2, single_step);
    const std::size_t height =
        std::max<std::size_t>(vim_viewport_of(view).visible_lines, single_step);
    const std::size_t requested =
        state.count.has_value()
            ? state.count.value().value
            : (state.scroll_lines.has_value() ? state.scroll_lines.value().value : fallback);
    const std::size_t configured = std::min(requested, height);
    const std::size_t amount = limited_amount(configured, view.text.line_count());
    const LineNumber requested_top = half_page_top(view, amount, direction);
    const LineNumber shifted = shifted_line(line_of(view.text, view.selection.caret), amount,
                                            view.text.line_count(), direction);
    const LineNumber followed = first_visible_for_caret(
        requested_top, shifted, vim_viewport_of(view).visible_lines, ScrollFollow::minimal);
    const LineNumber first =
        first_visible_within(followed, view.text.line_count(), vim_viewport_of(view).visible_lines,
                             ScrollExtent::last_line);
    const LineNumber caret_line = corrected_in(view, first, shifted);
    const LineNumber current_line = line_of(view.text, view.selection.caret);
    // halfpage は最後の cursor_correct でキャレットを余白の内側へ置き、先頭の決め直しは
    // 後の update_topline の写しだけ（余白の最小の追従は掛けない）。本文の末尾より下の段が
    // 見えている窓（w_botline > 行数）では update_topline は下の余白を見ないので、先頭は
    // 送った所のまま（#1374）。
    VimStep step = with_topline(caret_line == current_line
                                    ? navigated_at(state, view, first, view.selection.caret)
                                    : navigated(state, view, first, caret_line),
                                VimToplineSettle::updated);
    if (state.count.has_value() &&
        (first != vim_viewport_of(view).first_visible || caret_line != current_line))
    {
        step.next.scroll_lines = VimCount{configured};
    }
    return step;
}
} // namespace

namespace detail
{
[[nodiscard]] VimStep page_step(const VimState &state, const VimEditorView &view,
                                VimScrollDirection direction)
{
    if (view.navigation.has_value())
    {
        return displayed_navigation(state, view, view.navigation.value());
    }
    const LineNumber first = page_top(view, count_of(state.count), direction);
    if (first == vim_viewport_of(view).first_visible)
    {
        // 最初の周で端に当たった（Vim の onepage の FAIL・後ろへは先頭行が 1・前へは末尾が見えて
        // 先頭が末尾から余白の内側）。窓は動かず、キャレットは cursor_correct だけを受ける。
        return page_failed(state, view, first, line_of(view.text, view.selection.caret));
    }
    if (page_count_reached_the_end(view, count_of(state.count), direction))
    {
        // 回数の途中で端に当たった周は Vim の onepage が FAIL を返し、beginline を飛ばす（#411）。
        return page_failed(state, view, first, paged_caret(view, count_of(state.count), direction));
    }
    LineNumber caret_line = first;
    switch (direction)
    {
    case VimScrollDirection::down:
        break;
    case VimScrollDirection::up:
        caret_line = LineNumber{std::min(window_last(view, first).value,
                                         page_back_caret(view, count_of(state.count)).value)};
        break;
    }
    return navigated(state, view, first, corrected_in(view, first, caret_line));
}

// 1 画面の送りが端で動かないか（Vim の ins_pageup / ins_pagedown が呼ぶ onepage(dir, 1) の
// FAIL・#1149）。page_step が先頭の行を変えずに返す所と同じ page_top で決める。画面の大きさを
// まだ知らない窓・ui が解いた移動・格子の画面行の単位は動く側に数える（今までどおり）。
[[nodiscard]] bool page_stays(const VimEditorView &view, VimScrollDirection direction)
{
    if (!view.viewport.has_value() || view.navigation.has_value() ||
        (view.layout.enabled && view.layout.unit == VimScrollUnit::row))
    {
        return false;
    }
    return page_top(view, single_step, direction) == view.viewport.value().first_visible;
}
} // namespace detail

namespace
{
// v / V で VISUAL に入る。回数があると入った直後にその広さぶんを選ぶ（Vim の nv_visual は
// count1 - 1 だけ v なら右へ・V なら下へ動かす。`3v` は 3 文字・`3V` は 3 行。Issue #53 で実測）。
[[nodiscard]] Offset widened(const TextBuffer &text, Offset caret, const VimState &state,
                             VimMode mode)
{
    const std::size_t steps = count_of(state.count) - single_step;
    switch (mode)
    {
    case VimMode::visual:
    case VimMode::visual_block:
        return forward_characters(text, caret, steps);
    case VimMode::visual_line:
    {
        const LineNumber line = line_of(text, caret);
        const LineNumber destination = line_below(text, line, steps);
        return destination == line
                   ? caret
                   : caret_on_line(text, wanted_column_of(text, state, caret), destination, mode);
    }
    case VimMode::normal:
    case VimMode::insert:
        return caret;
    }
    std::unreachable();
}

[[nodiscard]] VimStep entered_visual(const VimState &state, const TextBuffer &text, Offset caret,
                                     VimMode mode)
{
    VimState next = vim_resting_from(state, state.unnamed_register);
    next.mode = mode;
    const Offset moved = widened(text, caret, state, mode);
    next.wanted_column = state.wanted_column;
    if ((mode == VimMode::visual || mode == VimMode::visual_block) && moved != caret)
    {
        next.wanted_column =
            wanted_after(wanted_column_of(text, state, caret),
                         landed_column(text, mode, caret, moved), VimMotion::right);
    }
    return VimStep{std::move(next), VimSelect{Selection{caret, moved}}};
}

[[nodiscard]] VimStep half_page_action(const VimState &state, const VimEditorView &view,
                                       VimAction action)
{
    const auto direction =
        action == VimAction::scroll_half_down ? VimScrollDirection::down : VimScrollDirection::up;
    return half_page_step(state, view, direction);
}

[[nodiscard]] VimStep page_action(const VimState &state, const VimEditorView &view,
                                  VimAction action)
{
    const auto direction =
        action == VimAction::scroll_page_down ? VimScrollDirection::down : VimScrollDirection::up;
    return page_step(state, view, direction);
}

// Ctrl-e Ctrl-y の先頭は scrolloff の追従に掛けない（Vim の VALID_TOPLINE・追補 #1232）。
[[nodiscard]] VimStep kept_top(VimStep step)
{
    return with_topline(std::move(step), VimToplineSettle::kept);
}

// Ctrl-e Ctrl-y（ADR 0019 の追補 #1232・Vim の scroll_redraw）。窓は engine が決めた先頭へ送る。
// キャレットの行が変わったときだけ、変わらない欲しい列（curswant）でその行へ着く（coladvance）。
// 行が変わらなければキャレットも欲しい列もそのまま。格子は画面行の着地（row_navigated）。
[[nodiscard]] VimStep line_scroll_step(const VimState &state, const VimEditorView &view,
                                       VimAction action)
{
    const auto direction =
        action == VimAction::scroll_line_down ? VimScrollDirection::down : VimScrollDirection::up;
    const auto target = vim_line_scroll(state, view, direction);
    if (!target)
    {
        return requested_layout(state, target.error());
    }
    const VimDisplayNavigation &result = target.value();
    if (result.placed.has_value())
    {
        return kept_top(row_navigated(state, view, result, result.placed.value()));
    }
    VimState next = state;
    next.count = std::nullopt;
    next.pending = std::nullopt;
    if (result.preserve_column)
    {
        return kept_top(VimStep{std::move(next), VimNavigate{view.selection, result.first}});
    }
    const VimWantedColumn wanted = wanted_column_of(view.text, state, view.selection.caret);
    const Offset caret = caret_on_line(view.text, wanted, result.caret, state.mode);
    next.wanted_column = wanted;
    return kept_top(
        VimStep{std::move(next),
                VimNavigate{navigated_selection(state, view.selection, caret), result.first}});
}
} // namespace

namespace detail
{
// 半画面と 1 画面の巻き（ADR 0019）と Ctrl-e Ctrl-y（追補 #1232）。NORMAL と VISUAL は同じ 1 本を
// 通る。
[[nodiscard]] VimStep scroll_action(const VimState &state, const VimEditorView &view,
                                    VimAction action)
{
    if (action == VimAction::scroll_line_down || action == VimAction::scroll_line_up)
    {
        return line_scroll_step(state, view, action);
    }
    if (action == VimAction::scroll_half_down || action == VimAction::scroll_half_up)
    {
        return half_page_action(state, view, action);
    }
    return page_action(state, view, action);
}
} // namespace detail

namespace
{
[[nodiscard]] VimStep visual_action(const VimState &state, const VimEditorView &view,
                                    VimAction action)
{
    const VimMode mode = action == VimAction::visual ? VimMode::visual : VimMode::visual_line;
    return entered_visual(state, view.text, view.selection.caret, mode);
}

[[nodiscard]] VimStep put_action(const VimState &state, const VimEditorView &view, VimAction action)
{
    const VimPutSide side = action == VimAction::put_after ? VimPutSide::after : VimPutSide::before;
    // `".p` `".P` は挿入を流し直す（#769・inserted_put）。
    if (auto replayed = detail::inserted_put(state, view, side))
    {
        return std::move(replayed).value();
    }
    return put_step(state, view, side);
}

[[nodiscard]] VimStep line_end_action(const VimState &state, const VimEditorView &view,
                                      VimAction action)
{
    const VimOperator operation =
        action == VimAction::remove_to_line_end ? VimOperator::remove : VimOperator::change;
    return operated_to_line_end(state, view, operation);
}

// NORMAL の `:`。回数つきの `N:` は行の先に `.,.+(N-1)`（`1:` は `.`）を置く（Vim の nv_colon・
// ADR 0022 の追補 #1526）。
[[nodiscard]] VimStep opened_command_line(const VimState &state)
{
    std::string range;
    if (state.count.has_value())
    {
        const std::size_t count = state.count.value().value;
        range = count > 1 ? ".,.+" + std::to_string(count - 1) : std::string{"."};
    }
    // 欲しい列は入力行の確定の後も残す（Vim の curswant・`$` の後の `:s` は行末に着く・ADR 0168 の
    // 追補 8）。入力行の取消は vim_cancelled_input が捨てる。
    VimState next = vim_resting_from(state, state.unnamed_register);
    next.wanted_column = state.wanted_column;
    return VimStep{std::move(next), VimOpenCommandLine{std::move(range)}};
}

// `d:` `c:` `y:` は入力行を開く（ADR 0022 の追補 #1549・Vim の nv_colon は Ex の命令を移動として
// 使う）。NORMAL の `:` と同じ効果の 1 本で、保留のオペレータ・回数・レジスタの名指しは状態に残す
// （回数は範囲に写さない）。確定は vim_command_operated が閉じ、取消と失敗は捨てる。
[[nodiscard]] VimStep operator_command_line(const VimState &state)
{
    return VimStep{state, VimOpenCommandLine{}};
}

[[nodiscard]] VimStep appended_insert(const VimState &state, const VimEditorView &view)
{
    return entered_insert(state, forward_characters(view.text, view.selection.caret, single_step));
}

[[nodiscard]] std::optional<VimStep>
character_search_action(const VimState &state, const VimEditorView &view, VimAction action)
{
    if (action == VimAction::find_character_forward)
    {
        return started_character_search(state, VimCharacterSearchKind::find_forward);
    }
    if (action == VimAction::find_character_backward)
    {
        return started_character_search(state, VimCharacterSearchKind::find_backward);
    }
    if (action == VimAction::till_character_forward)
    {
        return started_character_search(state, VimCharacterSearchKind::till_forward);
    }
    if (action == VimAction::till_character_backward)
    {
        return started_character_search(state, VimCharacterSearchKind::till_backward);
    }
    if (action == VimAction::repeat_character_search ||
        action == VimAction::repeat_character_search_opposite)
    {
        return repeated_character_search(state, view, action);
    }
    return std::nullopt;
}

[[nodiscard]] VimStep required_character_search_action(const VimState &state,
                                                       const VimEditorView &view, VimAction action)
{
    auto step = character_search_action(state, view, action);
    if (!step.has_value())
    {
        std::unreachable();
    }
    return std::move(step).value();
}

[[nodiscard]] VimStep pending_action(const VimState &state, VimAction action)
{
    const auto operation = vim_operator_for(action);
    if (!operation.has_value())
    {
        std::unreachable();
    }
    return pending_operator(state, operation.value());
}

// autoindent と smartindent の `o` `O`（Vim の n_opencmd → open_line・#1086・#2194）。新しい行の
// 字下げは今の行の全体から opened_indent が決め（`O` も今の行・どちらも実測）、字下げを写した印を
// 立てる（did_ai）。回数の残りは INSERT の改行の鍵として流れ、同じ規則を通る。
[[nodiscard]] VimStep opened_with_indent(const VimEditorView &view, LineNumber line, bool below,
                                         VimState next)
{
    const Offset start = view.text.line_start(line);
    const Offset end = view.text.line_end(line);
    auto [indent, marks] = detail::opened_indent(next, view, false, below);
    next.auto_indented = true;
    next.indent_marks = marks;
    const Offset at = below ? end : start;
    const Offset caret{at.value + indent.size() + (below ? single_step : 0)};
    std::string body = below ? "\n" + indent : indent + "\n";
    return VimStep{std::move(next), VimInsertAt{at, std::move(body), caret, EditBoundary::absorb}};
}

[[nodiscard]] VimStep normal_visual_action(const VimState &state, const VimEditorView &view,
                                           VimAction action)
{
    if (action == VimAction::visual || action == VimAction::visual_line)
    {
        return visual_action(state, view, action);
    }
    if (action == VimAction::reselect_visual)
    {
        // `gv`（#1039）。前の選択が無ければ失敗する（Vim の nv_gv のビープ・実測）。
        auto step = reselected_visual(state, view);
        return step.has_value() ? std::move(step).value()
                                : failed(cancelled(state), VimRepeatFailure::not_found);
    }
    const LineNumber line = line_of(view.text, view.selection.caret);
    const bool below = action == VimAction::open_line_below;
    const Offset at = below ? view.text.line_end(line) : view.text.line_start(line);
    VimState next = vim_resting_from(state, state.unnamed_register);
    next.mode = VimMode::insert;
    const std::size_t count = count_of(state.count);
    if (count > single_step)
    {
        next.insert_repeat = VimInsertRepeat{
            count - single_step, VimRecordedKeys::from({}).appended(VimKey{VimSpecialKey::enter})};
    }
    if (detail::opens_indented(view))
    {
        return opened_with_indent(view, line, below, std::move(next));
    }
    return VimStep{
        std::move(next),
        VimInsertAt{at, "\n", Offset{at.value + (below ? single_step : 0)}, EditBoundary::absorb}};
}

// `I` の入る位置。最初の非空白、空白だけの行なら行末（空白の後ろ）。Vim の
// beginline(BL_WHITE | BL_FIX) で、`^` が空白だけの行で最後の文字に止まるのとは違う（#1027）。
[[nodiscard]] Offset insert_line_start_landing(const TextBuffer &text, Offset caret)
{
    const Offset landing = vim_first_non_blank(text, caret);
    const Offset end = text.line_end(line_of(text, caret));
    if (landing == end)
    {
        return landing;
    }
    const std::string first = text.text_range(landing, Offset{landing.value + 1});
    return first == " " || first == "\t" ? end : landing;
}

// `gi` の入る位置（#1039）。`'^` の行（本文の外なら最後の行）の桁で、桁は行の内容の終わりまで
// 寄せる（Vim の nv_g_cmd の check_cursor_lnum と行の長さへの切り詰め）。`'^` が無ければ
// キャレットの所（`i` と同じ・実測）。
[[nodiscard]] Offset last_insert_landing(const VimEditorView &view)
{
    const std::optional<VimMarkPosition> &mark = view.marks->last_insert;
    if (!mark.has_value())
    {
        return view.selection.caret;
    }
    const LineNumber line{std::min(mark.value().line.value, view.text.line_count())};
    return vim_line_and_column(view.text, line, mark.value().byte);
}

[[nodiscard]] VimStep insert_action(const VimState &state, const VimEditorView &view,
                                    VimAction action)
{
    if (action == VimAction::insert_before)
    {
        return entered_insert(state, view.selection.caret);
    }
    if (action == VimAction::insert_at_last_insert)
    {
        return entered_insert(state, last_insert_landing(view));
    }
    if (action == VimAction::insert_after)
    {
        return appended_insert(state, view);
    }
    if (action == VimAction::insert_at_line_start)
    {
        return entered_insert(state, insert_line_start_landing(view.text, view.selection.caret));
    }
    if (action == VimAction::insert_at_column_one)
    {
        // `gI` は空白を飛ばさず行の 1 桁目（Vim の nv_g_cmd の beginline(0)・#1032）。
        return entered_insert(state,
                              view.text.line_start(line_of(view.text, view.selection.caret)));
    }
    return entered_insert(state, view.text.line_end(line_of(view.text, view.selection.caret)));
}

// u / Ctrl-r / `.`。どれも済んだ編集をもう一度たどる（ADR 0030 の決定 6）。
[[nodiscard]] VimStep history_action(const VimState &state, VimAction action)
{
    if (action == VimAction::undo)
    {
        return VimStep{vim_resting_from(state, state.unnamed_register), VimUndo{}};
    }
    if (action == VimAction::redo)
    {
        return VimStep{vim_resting_from(state, state.unnamed_register), VimRedo{}};
    }
    if (action == VimAction::undo_line)
    {
        // NORMAL の `U`（行の undo）は未実装。表に無い鍵と同じに打ち消す（ADR 0015 の決定 10）。
        return cancelled(state);
    }
    return repeated_change(state);
}

// 範囲に効く本文の変更（x ~ と保留を立てるオペレータの鍵）。
[[nodiscard]] VimStep normal_range_action(const VimState &state, const VimEditorView &view,
                                          VimAction action)
{
    if (action == VimAction::remove_character)
    {
        return removed_character(state, view);
    }
    if (action == VimAction::toggle_case_character)
    {
        return swapped_characters(state, view);
    }
    return pending_action(state, action);
}

// NORMAL の `s` `S`（#768）と `R`。Vim の nv_optrans は回数を前に置いた `cl` と `cc` を読み込みの
// 列へ積むだけなので、保留の `c` を立てて `cl` の移動と `cc` の行の 1 本へそのまま流す（範囲・
// レジスタ・`"-` と `"1` の規則・u の戻り先・INSERT の回数は `cl` `cc` と同じ道）。
[[nodiscard]] VimStep substituted_keys(const VimState &state, const VimEditorView &view,
                                       VimAction action)
{
    if (action == VimAction::replace_mode)
    {
        // NORMAL の `R`（REPLACE モード）は未実装。表に無い鍵と同じに打ち消す（VISUAL だけ効く・
        // #1436・#768）。
        return failed(cancelled(state), VimRepeatFailure::refused);
    }
    if (action == VimAction::substitute_line)
    {
        return operated_on_lines(state, view, VimOperator::change);
    }
    if (action == VimAction::substitute)
    {
        VimState with = state;
        with.pending = VimPendingOperator{VimOperator::change, std::nullopt};
        return operated(with, view, character_motion(view, U'l', VimMotion::right));
    }
    // 行に効く動作を足して normal_line_action に枝を書き忘れたら、黙って `cl` にせずここで止める
    // （CPP-002 の趣旨）。
    std::unreachable();
}

// 行に効く本文の変更（X p P D C Y J gJ s S R）。
[[nodiscard]] VimStep normal_line_action(const VimState &state, const VimEditorView &view,
                                         VimAction action)
{
    if (action == VimAction::remove_character_before)
    {
        return removed_character_before(state, view);
    }
    if (action == VimAction::join_lines || action == VimAction::join_lines_raw)
    {
        return joined(state, view, action == VimAction::join_lines);
    }
    if (action == VimAction::put_after || action == VimAction::put_before)
    {
        return put_action(state, view, action);
    }
    if (action == VimAction::remove_to_line_end || action == VimAction::change_to_line_end)
    {
        return line_end_action(state, view, action);
    }
    if (action == VimAction::yank_line)
    {
        return operated_on_lines(state, view, VimOperator::yank);
    }
    return substituted_keys(state, view, action);
}

// 次の 1 鍵を待つ接頭辞の動作 → 接頭辞（g z @ " と m ' `・ADR 0152 の決定 3・[ ]）。ほかは
// nullopt（`\` は回数と名指しも捨てる leader_started・ADR 0163）。
[[nodiscard]] std::optional<VimPrefix> prefix_of(VimAction action) noexcept
{
    constexpr std::array<std::pair<VimAction, VimPrefix>, 10> prefixes{
        {{VimAction::prefix_g, VimPrefix::g},
         {VimAction::prefix_z, VimPrefix::z},
         {VimAction::replay_macro, VimPrefix::at},
         {VimAction::select_register, VimPrefix::quote},
         {VimAction::set_mark, VimPrefix::mark},
         {VimAction::prefix_mark_line, VimPrefix::mark_line},
         {VimAction::prefix_mark_exact, VimPrefix::mark_exact},
         {VimAction::prefix_bracket_back, VimPrefix::bracket_back},
         {VimAction::prefix_bracket_forward, VimPrefix::bracket_forward},
         {VimAction::prefix_zet, VimPrefix::zet}}};
    for (const auto &[from, prefix] : prefixes)
    {
        if (from == action)
        {
            return prefix;
        }
    }
    return std::nullopt;
}
} // namespace

namespace detail
{
[[nodiscard]] VimStep input_action(const VimState &state, const VimEditorView &view,
                                   VimAction action)
{
    // VISUAL の i / a はテキストオブジェクトの接頭辞（ADR 0031 の決定 1）。NORMAL の挿入命令は
    // commanded が先に insert_action へ分けるので、ここへは VISUAL からしか来ない。
    if (action == VimAction::insert_before || action == VimAction::insert_after)
    {
        return text_object_action(state, action);
    }
    if (action == VimAction::open_command_line)
    {
        return opened_command_line(state);
    }
    if (action == VimAction::prefix_leader)
    {
        return detail::leader_started(state);
    }
    if (const auto prefix = prefix_of(action))
    {
        return started_prefix(state, prefix.value());
    }
    if (action == VimAction::replace_character)
    {
        return started_replacement(state);
    }
    if (action == VimAction::record_macro)
    {
        return macro_record_action(state, view);
    }
    return required_character_search_action(state, view, action);
}

// `gt` `gT` と `{N}Ctrl-^`（ADR 0057 の決定 2・#2191）の行き先は tab_destination の 1
// 本、回数の無い `Ctrl-^` と `g<Tab>` の行き先は controller が最近使った順から置いた
// view.tabs.recent。値なし （今のタブと同じ位置も）なら refused に not_moved
// の印を添えて返す（タブは動かず、再生の中なら 残りの鍵が捨てられる）。回数は `{N}gt` の N
// で、無いときは隣へ。`g<Tab>` は回数を読まない。 `Ctrl-^` は VISUAL でも失敗する（Vim の nv_hat の
// checkclearopq）。切り替えが VISUAL を終えるので、 成功は NORMAL の休止で返す（ADR 0056 の決定
// 4）。
namespace
{
[[nodiscard]] std::optional<std::size_t> tab_target(const VimState &state,
                                                    const VimEditorView &view, VimAction action)
{
    const std::optional<std::size_t> count =
        state.count.has_value() ? std::optional<std::size_t>{state.count.value().value}
                                : std::nullopt;
    if ((action == VimAction::alternate_tab && !count.has_value()) || action == VimAction::last_tab)
    {
        const auto recent = view.tabs.recent;
        return recent.has_value() && recent.value() != view.tabs.active ? recent : std::nullopt;
    }
    const TabJumpDirection direction =
        action == VimAction::previous_tab ? TabJumpDirection::backward : TabJumpDirection::forward;
    return tab_destination(TabJump{direction, count}, view.tabs.active, view.tabs.count);
}
} // namespace

[[nodiscard]] VimStep tab_action(const VimState &state, const VimEditorView &view, VimAction action,
                                 VimStep refused)
{
    const auto destination = action == VimAction::alternate_tab && is_visual_mode(state.mode)
                                 ? std::nullopt
                                 : tab_target(state, view, action);
    if (!destination.has_value())
    {
        return failed(std::move(refused), VimRepeatFailure::not_moved);
    }
    return VimStep{vim_resting_from(state, state.unnamed_register),
                   VimSwitchTab{destination.value()}};
}

// 足りない文字組みの値を、効果を出さず状態もそのままで求める（ADR 0144 の決定 2）。行の画面行数か
// 行の中の画面行のどちらか 1 つで、controller が答えて同じ鍵をもう一度流す。
[[nodiscard]] VimStep requested_layout(const VimState &state, const VimLayoutNeed &need)
{
    auto step = VimStep{state, VimNoEffect{}};
    if (const auto *const line = std::get_if<LineNumber>(&need); line != nullptr)
    {
        step.layout_request = *line;
        return step;
    }
    step.row_request = std::get<VimRowRequest>(need);
    return step;
}

// 窓と wrap off の横送り（ADR 0145 の決定 5〜7）。横に送らない文書では何もしない（失敗にしない・
// 欲しい列も保つ）。押したときだけ欲しい列を押された位置の桁に置き、先頭行と先頭の画面行は今の値の
// まま、新しい leftcol を first_column で返す。NORMAL と VISUAL は同じ 1 本を通る。
[[nodiscard]] VimStep horizontal_action(const VimState &state, const VimEditorView &view,
                                        VimAction action)
{
    const auto scrolled = vim_horizontal_scroll(state, view, action);
    if (!scrolled)
    {
        return requested_layout(state, scrolled.error());
    }
    VimState next = finished_input_wait(state);
    const std::optional<VimHorizontalScroll> &outcome = scrolled.value();
    if (!outcome.has_value())
    {
        return VimStep{std::move(next), VimNoEffect{}};
    }
    const VimHorizontalScroll &result = outcome.value();
    if (result.pushed)
    {
        next.wanted_column = VimWantedColumn{
            VimColumnWish::at_column,
            landed_column(view.text, state.mode, view.selection.anchor, result.caret)};
    }
    const VimViewport viewport = vim_viewport_of(view);
    return VimStep{std::move(next),
                   VimNavigate{navigated_selection(state, view.selection, result.caret),
                               viewport.first_visible, viewport.first_row, result.left_column}};
}
} // namespace detail

namespace
{
// 縦の位置合わせの行の選択（ADR 0146 の決定 3）。回数があれば min(回数, 行数) 行目の同じバイトの桁
// （行の最後の文字の先頭に収める・Vim の check_cursor_col）、無ければ今のキャレット。
[[nodiscard]] Offset counted_line_caret(const VimState &state, const VimEditorView &view)
{
    const Offset caret = view.selection.caret;
    if (!state.count.has_value())
    {
        return caret;
    }
    const TextBuffer &text = view.text;
    const LineNumber current = text.position_of(caret).line;
    const LineNumber line{std::clamp<std::size_t>(state.count.value().value, 1, text.line_count())};
    const std::size_t column = caret.value - text.line_start(current).value;
    return rested_in(text, vim_line_and_column(text, line, column), state.mode);
}

// z^ の回数つきの行（ADR 0146 の決定 9・#1227・Vim の nv_zet）。回数の行を下端に置いたときの
// 先頭の行。Vim の 1 段目は scroll_cursor_bot(0, TRUE) で、下端に置いてから scrolloff の余白
// （本文の終わりで切れる）の分だけ上へ送る。送りは追従と同じ 1 本（vim_topline_updated）で数える。
[[nodiscard]] std::expected<LineNumber, VimLayoutNeed> counted_above_line(const VimState &state,
                                                                          const VimEditorView &view)
{
    const Offset caret = counted_line_caret(state, view);
    const auto top = vim_aligned_top(view, caret, VimScreenPlace::bottom);
    if (!top)
    {
        return std::unexpected(top.error());
    }
    const VimToplineWindow window{top.value().line,
                                  std::max<std::size_t>(vim_viewport_of(view).visible_lines, 1),
                                  view.scroll_margin, view.layout.lines, view.layout.enabled};
    const auto margined =
        vim_topline_updated(window, view.text.position_of(caret).line, view.text.line_count());
    if (!margined)
    {
        return std::unexpected(VimLayoutNeed{margined.error().line});
    }
    return margined.value();
}

// 選んだ行の行頭（呼び手が最初の非空白へ動かす）。行が決まらなければ要る配置を返す。
[[nodiscard]] std::expected<Offset, VimLayoutNeed>
line_start_of(const VimEditorView &view, const std::expected<LineNumber, VimLayoutNeed> &line)
{
    if (!line)
    {
        return std::unexpected(line.error());
    }
    return view.text.line_start(line.value());
}

// 合わせる行のキャレット（ADR 0146 の決定 3・9）。caret と回数つきの z+ は回数の行か今の行
// （counted_line_caret）。z+ z^ の回数なしは窓の 1 つ下・上の行、回数つきの z^ は回数の行を下端に
// 置いたときの先頭の行で、どちらも行頭（line_start_of）。
[[nodiscard]] std::expected<Offset, VimLayoutNeed>
aligned_line_caret(const VimState &state, const VimEditorView &view, VimAlignedLine choice)
{
    const bool counted = state.count.has_value();
    switch (choice)
    {
    case VimAlignedLine::caret:
        return counted_line_caret(state, view);
    case VimAlignedLine::below_window:
        return counted ? std::expected<Offset, VimLayoutNeed>{counted_line_caret(state, view)}
                       : line_start_of(view, vim_line_below_window(view));
    case VimAlignedLine::above_window:
        return counted ? line_start_of(view, counted_above_line(state, view))
                       : std::expected<Offset, VimLayoutNeed>{
                             view.text.line_start(vim_line_above_window(view))};
    }
    std::unreachable();
}

// 回数つきの位置合わせが前の位置を `''` に置くか（Vim の nv_zet: 回数 count0 が今の行の番号と
// 違えば setpcmark してから行を選ぶ・ADR 0152 の追補 #1235）。回数が行数を超えて最終行に
// 寄るときも回数は今の行と比べ、動かなかった鍵は終わりの vim_marks_checked が戻す。
[[nodiscard]] bool counted_alignment_jumps(const VimState &state, const VimEditorView &view)
{
    return state.count.has_value() &&
           state.count.value().value != line_of(view.text, view.selection.caret).value;
}
} // namespace

namespace detail
{
// 縦の位置合わせ zt zz zb z<CR> z. z- z+ z^（ADR 0146 の決定 1〜6・9）。回数か窓の外の行で行を
// 選び、z<CR> z. z- z+ z^ は行の最初の非空白へ動いて（欲しい列もそこ）から、engine が先頭行を
// 決めて VimNavigate で返す。
// zt zz zb は欲しい列を保つ。まだ決まっていない欲しい列（Esc の後など）は
// 動く前のキャレットの桁で決める（Vim は鍵の前に update_curswant する。
// 回数の行へ動く check_cursor_col は curswant を変えない・追補 #1231）。
// 横位置は保つ（first_column は無し）。行が画面より高いときの先頭は
// 決定 5 の規則。NORMAL と VISUAL は同じ 1 本を通り、VISUAL は錨を保つ。
[[nodiscard]] VimStep aligned_screen(const VimState &state, const VimEditorView &view,
                                     VimAction action)
{
    const auto alignment = vim_screen_alignment_for(action);
    if (!alignment.has_value())
    {
        return VimStep{finished_input_wait(state), VimNoEffect{}};
    }
    const bool first_non_blank = alignment.value().first_non_blank;
    const auto chosen = aligned_line_caret(state, view, alignment.value().line);
    if (!chosen)
    {
        return requested_layout(state, chosen.error());
    }
    const Offset caret =
        first_non_blank ? vim_first_non_blank(view.text, chosen.value()) : chosen.value();
    const auto top = vim_aligned_top(view, caret, alignment.value().place);
    if (!top)
    {
        return requested_layout(state, top.error());
    }
    const VisualPosition first = top.value();
    VimState next = navigated_state(finished_input_wait(state), view, caret);
    if (!first_non_blank)
    {
        next.wanted_column = wanted_column_of(view.text, state, view.selection.caret);
    }
    VimStep step{std::move(next), VimNavigate{navigated_selection(state, view.selection, caret),
                                              first.line, first.row}};
    return counted_alignment_jumps(state, view) ? context_marked(std::move(step), view) : step;
}
} // namespace detail

namespace
{
// 鍵から引いた動作を、分類ごとの写し先へ（CPP-012 / ADR 0006）。分類が増えたらここで落ちる。
[[nodiscard]] VimStep commanded(const VimState &state, const VimEditorView &view, VimAction action)
{
    const auto group = vim_group_for(action);
    if (!group.has_value())
    {
        return cancelled(state);
    }
    switch (group.value())
    {
    case VimActionGroup::motion:
        return moved_step(state, view, action);
    case VimActionGroup::scroll:
        return scroll_action(state, view, action);
    case VimActionGroup::enter_visual:
        return normal_visual_action(state, view, action);
    case VimActionGroup::edit_range:
        return normal_range_action(state, view, action);
    case VimActionGroup::edit_line:
        return normal_line_action(state, view, action);
    case VimActionGroup::insert_object:
    case VimActionGroup::insert_line:
        return insert_action(state, view, action);
    case VimActionGroup::history:
        return history_action(state, action);
    case VimActionGroup::input_wait:
    case VimActionGroup::ex_line:
        return input_action(state, view, action);
    case VimActionGroup::search:
        return search_action(state, view, action);
    case VimActionGroup::tab:
        return tab_action(state, view, action, cancelled(state));
    case VimActionGroup::horizontal_scroll:
        return horizontal_action(state, view, action);
    case VimActionGroup::screen_alignment:
        return aligned_screen(state, view, action);
    case VimActionGroup::number:
        return numbered(state, view, action);
    case VimActionGroup::jump_list:
        return jump_list_action(state, view, action);
    case VimActionGroup::substitute:
        return detail::substitute_action(state, view, action);
    case VimActionGroup::display:
        return detail::displayed(state, view, action);
    // `gd` `K` は鍵を引いた所が先に受ける（language_queried）。ここは表に無い鍵と同じ形。
    case VimActionGroup::language:
        return failed(cancelled(state), VimRepeatFailure::refused);
    }
    std::unreachable();
}

// 保留中のオペレータの後ろで移動にならない大分類。`d<C-a>` はオペレータを打ち消すだけで失敗に
// しない（Vim の nv_addsub の clearop・ADR 0015 の決定 14）。表示だけの `ga` `g8` などは空の範囲に
// 効かせる（#1617 のレビュー M1）。ほかの大分類は値が無い。
[[nodiscard]] std::optional<VimStep> unranged_step(const VimState &state, const VimEditorView &view,
                                                   VimAction action)
{
    const auto group = vim_group_for(action);
    if (group == VimActionGroup::number)
    {
        return cancelled(state);
    }
    if (group == VimActionGroup::display)
    {
        return detail::displayed(state, view, action);
    }
    return std::nullopt;
}

// 保留中のオペレータの後ろ。同じ鍵なら行単位、移動なら範囲、ほかの鍵なら打ち消し（Vim と同じ）。
[[nodiscard]] VimStep pending_step(const VimState &state, const VimEditorView &view,
                                   VimAction action)
{
    const VimOperator operation = operation_of(state);
    // z も次の 1 鍵まで読み、横送りの鍵ならオペレータを打ち消す（Vim の nv_zet の checkclearop）。
    // `'` `` ` `` も次の鍵（マークの名前）まで読む（ADR 0152 の決定 3）。`m` は Vim の nv_mark
    // と同じに オペレータを打ち消す（下の移動にならない鍵の道）。
    if (action == VimAction::prefix_g || action == VimAction::prefix_z ||
        action == VimAction::prefix_mark_line || action == VimAction::prefix_mark_exact ||
        action == VimAction::prefix_bracket_back || action == VimAction::prefix_bracket_forward)
    {
        return started_prefix(state, prefix_of(action).value_or(VimPrefix::g));
    }
    if (action == VimAction::insert_before || action == VimAction::insert_after)
    {
        return text_object_action(state, action);
    }
    if (auto step = unranged_step(state, view, action))
    {
        return std::move(step).value();
    }
    // 同じオペレータの鍵をもう一度押すと行単位（dd cc yy g~~ guu gUU >> <<・表は VimKeyTable）。
    if (vim_operator_doubles(operation, action))
    {
        return operated_on_lines(state, view, operation);
    }
    const auto search_step = character_search_action(state, view, action);
    if (search_step.has_value())
    {
        return search_step.value();
    }
    // 検索の 6 つの鍵は保留中のオペレータの範囲を作る（ADR 0032 の決定 3）。
    if (vim_group_for(action) == VimActionGroup::search)
    {
        return search_action(state, view, action);
    }
    // `dgI` は Vim の nv_g_cmd と同じく beginline(0) でキャレットを 1 桁目へ動かしてから
    // オペレータを打ち消して鳴る（#1032 の実測）。
    if (action == VimAction::insert_at_column_one)
    {
        return failed(
            VimStep{vim_resting_from(state, state.unnamed_register),
                    VimMoveTo{view.text.line_start(line_of(view.text, view.selection.caret))}},
            VimRepeatFailure::refused);
    }
    const auto motion = laid_out_motion(view, action);
    if (!motion.has_value())
    {
        return failed(cancelled(state), VimRepeatFailure::refused);
    }
    return operated(state, view, motion.value());
}

// gj gk の向き。ほかの動作は無し。
[[nodiscard]] std::optional<VimScrollDirection> row_direction(VimAction action) noexcept
{
    if (action == VimAction::move_display_down)
    {
        return VimScrollDirection::down;
    }
    return action == VimAction::move_display_up ? std::optional{VimScrollDirection::up}
                                                : std::nullopt;
}

// g0 gm g$ g^ g<End> の所。ほかの動作は無し（ADR 0147 の決定 1・8・9）。
[[nodiscard]] std::optional<VimDisplayLineEdge> display_line_edge(VimAction action) noexcept
{
    if (action == VimAction::move_display_line_start)
    {
        return VimDisplayLineEdge::start;
    }
    if (action == VimAction::move_display_line_middle)
    {
        return VimDisplayLineEdge::middle;
    }
    if (action == VimAction::move_display_line_first_non_blank)
    {
        return VimDisplayLineEdge::first_non_blank;
    }
    if (action == VimAction::move_display_line_last_non_blank)
    {
        return VimDisplayLineEdge::last_non_blank;
    }
    return action == VimAction::move_display_line_end ? std::optional{VimDisplayLineEdge::end}
                                                      : std::nullopt;
}

// `gM` の着地（ADR 0147 の決定 2・3）。行の本文の幅（行頭からの仮想桁の全体・索引があれば O(塊)）
// の半分の升を含む文字。回数 1〜100 は幅 × N / 100 の升（100gM は最後の文字）、100 超は無視して
// 半分。行より右なら行の内容の終わり（モードの寄せは呼び手・Vim の coladvance）。欲しい列は
// 着地の桁。
[[nodiscard]] VimRowLanding line_middle_landing(const VimState &state, const VimEditorView &view)
{
    constexpr std::size_t percent = 100;
    const TextBuffer &text = view.text;
    const LineNumber line = line_of(text, view.selection.caret);
    const std::size_t width = virtual_column(text, text.line_end(line)).value - 1;
    const auto count = combined_count(state);
    const bool scaled = count.has_value() && count.value().value <= percent;
    const std::size_t cell = scaled ? width * count.value().value / percent : width / 2;
    const Offset at = offset_at_virtual_column(text, line, VirtualColumn{cell + 1});
    return VimRowLanding{VimMotionLanding{at},
                         VimWantedColumn{VimColumnWish::at_column, caret_virtual_column(text, at)}};
}

// `g<End>` の着地（ADR 0147 の決定 9）。`g$` の着地をモードで寄せた所（NORMAL とオペレータ待ちは
// 最後の文字・VISUAL の最後の段は行の内容の終わり）から、空白と Tab を左へ越えた最後の非空白へ
// 戻る（行頭で止まる・Vim の nv_g_dollar_cmd の flag の oneleft）。行の内容の終わりの上では戻らない
// （Vim の gchar_cursor は NUL）。戻ったときだけ欲しい列は着地の桁（oneleft が w_set_curswant を
// 立てる）、戻らなければ `g$` の欲しい列のまま（{N}g$ の行末の印も）。失敗の印も `g$` のまま。
[[nodiscard]] VimRowLanding blank_walked_back(const VimRowLanding &landing, const TextBuffer &text,
                                              VimMode mode)
{
    const Offset rested = rested_in(text, landing.landing.offset, mode);
    const Offset walked = vim_non_blank_back_from(text, rested);
    if (walked == rested)
    {
        return landing;
    }
    return VimRowLanding{
        VimMotionLanding{walked, landing.landing.failure},
        VimWantedColumn{VimColumnWish::at_column, caret_virtual_column(text, walked)}};
}

// g0 gm g$ gM g<End> の着地（ADR 0147 の決定 2・9）。表示領域と画面行の範囲から解き、ほかの動作は
// 無し。
[[nodiscard]] std::expected<std::optional<VimRowLanding>, VimLayoutNeed>
display_line_view(const VimState &state, const VimEditorView &view, VimAction action)
{
    if (action == VimAction::move_line_middle)
    {
        return std::optional{line_middle_landing(state, view)};
    }
    const auto edge = display_line_edge(action);
    if (!edge.has_value())
    {
        return std::nullopt;
    }
    const auto landing = vim_display_line_landing(view, edge.value(), resolved_count(state));
    if (!landing)
    {
        return std::unexpected(landing.error());
    }
    if (edge.value() == VimDisplayLineEdge::last_non_blank)
    {
        return std::optional{blank_walked_back(landing.value(), view.text, state.mode)};
    }
    return std::optional{landing.value()};
}
} // namespace

namespace detail
{
// 文字組みの値で解く動作を、鍵を写す前に解いて view に置く。画面移動（ADR 0019）と、文字組みが
// 有効なときの gj gk の着地（ADR 0144 の決定 4・回数はオペレータ側と移動側の積）と、g0 g$ gm gM の
// 着地（ADR 0147 の決定 2）。
[[nodiscard]] std::expected<VimEditorView, VimLayoutNeed>
display_view(const VimState &state, const VimEditorView &view, VimAction action)
{
    auto navigation = vim_display_navigation(state, view, action);
    if (!navigation)
    {
        return std::unexpected(navigation.error());
    }
    auto line_landing = display_line_view(state, view, action);
    if (!line_landing)
    {
        return std::unexpected(line_landing.error());
    }
    auto result = view;
    result.navigation = std::move(navigation).value();
    if (line_landing.value().has_value())
    {
        result.row_landing = std::move(line_landing).value();
    }
    const auto direction = row_direction(action);
    if (!direction.has_value() || !view.layout.enabled)
    {
        return result;
    }
    auto landing =
        vim_row_landing(view, direction.value(), resolved_count(state), state.wanted_column);
    if (!landing)
    {
        return std::unexpected(landing.error());
    }
    result.row_landing = landing.value();
    return result;
}

// 画面を読む鍵に表示領域が無ければ、効果を出さず状態もそのままで求める（ADR 0129 の決定 1）。
// 回数や保留中のオペレータも消費しない。controller が渡して同じ鍵をもう一度流す。
[[nodiscard]] std::optional<VimStep> requested_viewport(const VimState &state,
                                                        const VimEditorView &view, VimAction action)
{
    if (view.viewport.has_value() || !vim_reads_viewport(action))
    {
        return std::nullopt;
    }
    auto step = VimStep{state, VimNoEffect{}};
    step.viewport_request = true;
    return step;
}
} // namespace detail

namespace
{
[[nodiscard]] VimStep acted(const VimState &state, const VimEditorView &input, VimAction action)
{
    if (auto request = requested_viewport(state, input, action))
    {
        return std::move(request).value();
    }
    const auto displayed = display_view(state, input, action);
    if (!displayed)
    {
        return requested_layout(state, displayed.error());
    }
    const auto &view = displayed.value();
    if (state.pending.has_value())
    {
        return action == VimAction::open_command_line ? operator_command_line(state)
                                                      : pending_step(state, view, action);
    }
    return commanded(state, view, action);
}
// 打っている桁の列に 1 桁を足した回数（飽和する）。
[[nodiscard]] VimCount digit_appended(const std::optional<VimCount> &typed, std::size_t digit)
{
    const std::size_t previous = typed.has_value() ? typed.value().value : 0;
    const std::size_t largest = std::numeric_limits<std::size_t>::max();
    const std::size_t carried =
        previous > (largest - digit) / decimal_base ? largest - digit : previous * decimal_base;
    return VimCount{carried + digit};
}

// 今打っている桁の列。`"{name}` の後は数え直した桁（Vim の count0）、ほかは回数そのもの。
[[nodiscard]] std::optional<VimCount> typed_digits(const VimState &state) noexcept
{
    return state.register_count.has_value() ? state.register_count.value().typed : state.count;
}

// `"{name}` の前の回数に打ち直した桁を掛けた積（Vim の count0 *= opcount・飽和する）。
[[nodiscard]] VimCount register_multiplied(VimCount before, VimCount typed) noexcept
{
    const std::size_t largest = std::numeric_limits<std::size_t>::max();
    return VimCount{typed.value != 0 && before.value > largest / typed.value
                        ? largest
                        : before.value * typed.value};
}
} // namespace

namespace detail
{
// 桁か（Vim の normal_cmd_get_count）。`0` は打っている桁の列が空でないときだけ桁で、
// `"{name}` の後は数え直すので `5"a0` の `0` は行頭（#1319）。
[[nodiscard]] bool counts_as_digit(const VimState &state, char32_t key) noexcept
{
    if (key < U'0' || key > U'9')
    {
        return false;
    }
    return key != U'0' || typed_digits(state).has_value();
}

[[nodiscard]] VimStep counted(const VimState &state, char32_t key)
{
    const auto digit = static_cast<std::size_t>(key - U'0');
    const VimCount typed = digit_appended(typed_digits(state), digit);
    VimState next = state;
    if (state.register_count.has_value())
    {
        const VimCount before = state.register_count.value().before;
        next.register_count = VimRegisterCount{before, typed};
        next.count = register_multiplied(before, typed);
        return VimStep{std::move(next), VimNoEffect{}};
    }
    next.count = typed;
    return VimStep{std::move(next), VimNoEffect{}};
}

// Vim の normal_cmd_get_count は回数を打っている途中（count0 が 0 でない）の K_DEL を
// `count0 /= 10` に読み、命令にしない（#1325）。NORMAL と VISUAL とオペレータの後の回数で同じで、
// 次の 1 鍵を待つ状態（`r` `f` `"` など）と INSERT では回数を読まない。
[[nodiscard]] bool drops_count_digit(const VimState &state, const VimKey &key) noexcept
{
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    return special != nullptr && *special == VimSpecialKey::delete_key &&
           state.mode != VimMode::insert && !state.input_wait.has_value() &&
           state.count.has_value();
}

[[nodiscard]] VimStep count_digit_dropped(const VimState &state)
{
    VimState next = state;
    const std::size_t rest = state.count.value_or(VimCount{0}).value / decimal_base;
    next.count = rest == 0 ? std::nullopt : std::optional{VimCount{rest}};
    return VimStep{std::move(next), VimNoEffect{}};
}

// `<Home>` は回数を捨てた `1|`（Vim の nv_home は `count0 = 1` にして nv_pipe を呼び、欲しい列を
// 0 に固定する。`0` の nv_beginline は見た目の桁から引き直すので、Tab の行の次の `j` で違う・
// #1505）。オペレータの回数も捨てる（`3d<Home>` は `d0` と同じ範囲）。
[[nodiscard]] VimState home_uncounted(const VimState &state)
{
    VimState next = state;
    next.count = std::nullopt;
    if (next.pending.has_value())
    {
        next.pending.value().count = std::nullopt;
    }
    return next;
}
} // namespace detail

namespace
{
[[nodiscard]] VimStep normal_character(const VimState &state, const VimEditorView &view,
                                       VimCharacter key)
{
    if (counts_as_digit(state, key.code))
    {
        return counted(state, key.code);
    }
    // `h` `l` `<Space>` は 'whichwrap' の旗で行をまたぐかを選ぶ（#2213）。
    const auto action = vim_horizontal_action_for(VimKey{key}, view.whichwrap)
                            .or_else([&key] { return vim_action_for(key.code); });
    if (!action.has_value())
    {
        return failed(cancelled(state), VimRepeatFailure::refused);
    }
    // `K`（ADR 0190 の決定 8）。表に行が無かったときの歩に、問いの効果だけを添える。
    if (const auto query = vim_language_query_for(action.value()); query.has_value())
    {
        return detail::language_queried(state, query.value(),
                                        failed(cancelled(state), VimRepeatFailure::refused));
    }
    return acted(state, view, action.value());
}
} // namespace

namespace detail
{
// `Ctrl-w`（ADR 0148 の決定 7）。NORMAL と VISUAL で次の 1 鍵を窓の命令として待つ。オペレータの
// 後ろでは Vim と同じく失敗してオペレータを打ち消す。回数は待ちのあいだ持ち、2 打鍵目で捨てる。
[[nodiscard]] VimStep window_started(const VimState &state)
{
    if (state.pending.has_value())
    {
        return failed(cancelled(state), VimRepeatFailure::refused);
    }
    return started_prefix(state, VimPrefix::window_command);
}
} // namespace detail

namespace
{
// NORMAL の `<Del>` は `x`（Vim の nv_abbrev が cmdchar を 'x' に替えて nv_optrans
// へ渡す・#1325）。 オペレータの後は x と同じく checkclearopq
// で失敗する。回数の途中は桁を消す。nv_cmds の K_DEL の 行は NV_KEEPREG を持たないので、normal_cmd
// が命令の後に `"a` を捨て、nv_optrans が積んだ "dl" は無名へ書く（`"a<Del>` は `x`
// と同じ範囲を無名へ・実測）。
[[nodiscard]] VimStep normal_deleted(const VimState &state, const VimEditorView &view)
{
    if (drops_count_digit(state, VimKey{VimSpecialKey::delete_key}))
    {
        return count_digit_dropped(state);
    }
    VimState unnamed = state;
    unnamed.selected_register = std::nullopt;
    return normal_character(unnamed, view, VimCharacter{U'x'});
}

// NORMAL の `<BS>` `<Left>` `<Right>`（'whichwrap' の旗で行をまたぐかを選ぶ・#2213）。
[[nodiscard]] VimStep horizontal_acted(const VimState &state, const VimEditorView &view,
                                       VimSpecialKey key)
{
    const auto action = vim_horizontal_action_for(VimKey{key}, view.whichwrap);
    return action.has_value() ? acted(state, view, action.value()) : cancelled(state);
}

// NORMAL の特別な鍵。矢印は h j k l と同じ動作で、Home は回数を捨てた `1|`、End は `$`（ADR 0015 の
// 決定 6 と追補 #1505）。
// Esc は保留を捨てるだけ（ADR 0012 の決定 5）。Backspace と矢印の左右は 'whichwrap' の旗で行を
// またぐかを選ぶ（既定の b,s は Backspace だけまたぐ・ADR 0049 の決定 1・#2213）。
[[nodiscard]] VimStep normal_special(const VimState &state, const VimEditorView &view,
                                     VimSpecialKey key)
{
    switch (key)
    {
    case VimSpecialKey::escape:
        return cancelled(state);
    case VimSpecialKey::backspace:
    case VimSpecialKey::arrow_left:
    case VimSpecialKey::arrow_right:
        return horizontal_acted(state, view, key);
    case VimSpecialKey::enter:
        return acted(state, view, VimAction::move_next_line);
    case VimSpecialKey::arrow_up: // `Ctrl-p` `Ctrl-n` は `k` `j`（Vim の nv_up / nv_down・#1845）
    case VimSpecialKey::control_p:
        return acted(state, view, VimAction::move_up);
    case VimSpecialKey::arrow_down:
    case VimSpecialKey::control_n:
        return acted(state, view, VimAction::move_down);
    case VimSpecialKey::home:
        return acted(home_uncounted(state), view, VimAction::move_to_column);
    case VimSpecialKey::end:
        return acted(state, view, VimAction::move_line_end);
    case VimSpecialKey::control_r:
        return acted(state, view, VimAction::redo);
    case VimSpecialKey::page_up:
    case VimSpecialKey::control_b:
        return acted(state, view, VimAction::scroll_page_up);
    case VimSpecialKey::page_down:
    case VimSpecialKey::control_f:
        return acted(state, view, VimAction::scroll_page_down);
    case VimSpecialKey::control_d:
        return acted(state, view, VimAction::scroll_half_down);
    case VimSpecialKey::control_u:
        return acted(state, view, VimAction::scroll_half_up);
    case VimSpecialKey::control_v:
        return entered_visual(state, view.text, view.selection.caret, VimMode::visual_block);
    case VimSpecialKey::control_w:
        return window_started(state);
    case VimSpecialKey::control_a:
        return acted(state, view, VimAction::increment_number);
    case VimSpecialKey::control_x:
        return acted(state, view, VimAction::decrement_number);
    case VimSpecialKey::control_o:
        return acted(state, view, VimAction::jump_older);
    case VimSpecialKey::control_e:
        return acted(state, view, VimAction::scroll_line_down);
    case VimSpecialKey::control_y:
        return acted(state, view, VimAction::scroll_line_up);
    case VimSpecialKey::delete_key:
        return normal_deleted(state, view);
    // Vim の NORMAL の `Ctrl-t` はタグの列を戻る。Nib はタグの列を持たないので、Vim の空のタグの列
    // （E73）と同じく断ってマクロと回数の流し直しを止める（#2194 のレビュー n3）。
    case VimSpecialKey::control_t:
        return failed(cancelled(state), VimRepeatFailure::refused);
    }
    std::unreachable();
}

[[nodiscard]] std::optional<char32_t> character_search_target(VimSpecialKey key) noexcept
{
    switch (key)
    {
    case VimSpecialKey::enter:
        return carriage_return_character;
    case VimSpecialKey::control_r:
        return control_r_character;
    case VimSpecialKey::control_d:
        return control_d_character;
    case VimSpecialKey::control_u:
        return control_u_character;
    case VimSpecialKey::control_f:
        return control_f_character;
    case VimSpecialKey::control_b:
        return control_b_character;
    case VimSpecialKey::control_e:
        return control_e_character;
    case VimSpecialKey::control_y:
        return control_y_character;
    case VimSpecialKey::control_t:
        return control_t_character;
    case VimSpecialKey::control_n:
    case VimSpecialKey::control_p:
        return vim_completion_control_character(key);
    case VimSpecialKey::control_w:
        return vim_window_control_character(key);
    case VimSpecialKey::control_a:
    case VimSpecialKey::control_x:
        return vim_number_control_character(key);
    case VimSpecialKey::escape:
    case VimSpecialKey::backspace:
    case VimSpecialKey::arrow_left:
    case VimSpecialKey::arrow_right:
    case VimSpecialKey::arrow_up:
    case VimSpecialKey::arrow_down:
    case VimSpecialKey::home:
    case VimSpecialKey::end:
    case VimSpecialKey::page_up:
    case VimSpecialKey::page_down:
    case VimSpecialKey::control_v:
    case VimSpecialKey::control_o:
    case VimSpecialKey::delete_key:
        return std::nullopt;
    }
    std::unreachable();
}

[[nodiscard]] VimStep awaited_character(const VimState &state, const VimEditorView &view,
                                        VimCharacterSearchKind kind, char32_t target)
{
    const VimCharacterSearch search{kind, target};
    return completed_character_search(state, view, search, VimCharacterSearchInvocation::first);
}

[[nodiscard]] VimStep awaited_step(const VimState &state, const VimEditorView &view,
                                   VimCharacterSearchKind kind, VimKey key)
{
    if (std::holds_alternative<VimCharacter>(key))
    {
        return awaited_character(state, view, kind, std::get<VimCharacter>(key).code);
    }
    if (!std::holds_alternative<VimSpecialKey>(key))
    {
        return VimStep{finished_input_wait(state), VimNoEffect{}};
    }
    const VimSpecialKey special = std::get<VimSpecialKey>(key);
    const auto target = character_search_target(special);
    if (!target.has_value())
    {
        return VimStep{finished_input_wait(state), VimNoEffect{}};
    }
    return awaited_character(state, view, kind, target.value());
}

[[nodiscard]] VimStep awaited_step(const VimState &state, const VimEditorView &view,
                                   VimTextObjectScope scope, VimKey key)
{
    if (!std::holds_alternative<VimCharacter>(key))
    {
        return VimStep{finished_input_wait(state), VimNoEffect{}};
    }
    const auto object = vim_text_object_for(std::get<VimCharacter>(key).code);
    if (!object.has_value())
    {
        return failed(VimStep{finished_input_wait(state), VimNoEffect{}},
                      VimRepeatFailure::refused);
    }
    const VimTextObjectOutcome outcome = vim_text_object_range(
        view.text, view.selection, VimTextObjectRequest{scope, object.value(), state.mode},
        resolved_count(state));
    // 答えの種類が増えたら写し先が足りずコンパイルが落ちる（CPP-002）。範囲にならなかったときは
    // キャレットが動いても Vim はビープする（ADR 0046 の決定 3）。
    VimStep step = std::visit([&](const auto &value)
                              { return completed_text_object(state, view, value); }, outcome);
    if (std::holds_alternative<VimTextObjectCancel>(outcome))
    {
        return failed(std::move(step), VimRepeatFailure::not_found);
    }
    return step;
}

[[nodiscard]] VimStep completed_prefix(const VimState &state, const VimEditorView &view,
                                       VimAction action)
{
    switch (state.mode)
    {
    case VimMode::normal:
        return acted(state, view, action);
    case VimMode::insert:
        return VimStep{finished_input_wait(state), VimNoEffect{}};
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        return visual_acted(state, view, action);
    }
    std::unreachable();
}
} // namespace

namespace detail
{
// 跳び先 landing へ `` `{name} `` と同じ着地で飛ぶ（ADR 0163 の決定 5）。`''` を置き（jump）、
// VISUAL は選択を伸ばす。着地は view のマークの着地に置いて移動の表の 1 本（mark_exact）へ写す。
// state は待ちを終える前の値のまま渡す（この道が表示領域や文字組みを求めるようになっても、
// controller が流し直す鍵は同じ待ちに戻る）。
[[nodiscard]] VimStep exact_jump(const VimState &state, const VimEditorView &view, Offset landing)
{
    VimEditorView marked = view;
    marked.mark_landing = landing;
    return completed_prefix(state, marked, VimAction::move_mark_exact);
}
} // namespace detail

namespace
{
// g の後ろの鍵を表の文字へ。Ctrl-a と Ctrl-x は 0x01 と 0x18（`g Ctrl-a`・ADR 0015 の決定 14）。
// ほかの特別な鍵と検索の文字列は表に無い。
[[nodiscard]] std::optional<char32_t> g_key_code(const VimKey &key) noexcept
{
    if (const auto *const character = std::get_if<VimCharacter>(&key); character != nullptr)
    {
        return character->code;
    }
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    return special != nullptr ? vim_number_control_character(*special) : std::nullopt;
}

// g の後ろの鍵 → 動作。特別な鍵は先に特別な鍵の表（g<Home> g<End>・Issue #1522）を引く。
[[nodiscard]] std::optional<VimAction> g_action_of(const VimKey &key) noexcept
{
    if (const auto *const special = std::get_if<VimSpecialKey>(&key); special != nullptr)
    {
        if (const auto action = vim_g_action_for(*special); action.has_value())
        {
            return action;
        }
    }
    return g_key_code(key).and_then([](char32_t code) { return vim_g_action_for(code); });
}

// g の後ろの鍵（gg ge gE）。表に無い鍵は g と保留中のオペレータと回数を打ち消して失敗し、後ろの鍵を
// 打ち切る（Vim の nv_g_cmd の default の clearopbeep・`dgxx` `gxx` は本文を変えない・VISUAL は
// 選択のまま・実測）。打ち切らないと、オペレータを失った後ろの鍵が別の命令として本文を変える
// （`cgnX` の `X` が手前の文字を消した・#1617）。Esc は鳴らさずに打ち消すだけ（`g<Esc>G`）。
[[nodiscard]] VimStep g_prefix_step(const VimState &state, const VimEditorView &view, VimKey key)
{
    const std::optional<VimAction> action = g_action_of(key);
    if (!action.has_value())
    {
        return escaped_or_refused(state, key);
    }
    // `gd`（ADR 0190 の決定 8）。表に行が無かったときの歩に、問いの効果だけを添える。
    if (const auto query = vim_language_query_for(action.value()); query.has_value())
    {
        return detail::language_queried(state, query.value(), escaped_or_refused(state, key));
    }
    // `gl`（#1939）。同じく表に行が無かったときの歩に、札を出す効果だけを添える。
    if (action.value() == VimAction::language_diagnostic)
    {
        return detail::diagnostic_commanded(state, DiagnosticCommand::show,
                                            escaped_or_refused(state, key));
    }
    // `gr`（#1947）。次の 1 鍵を待つ（`grr` が参照の問い）。
    if (action.value() == VimAction::prefix_g_references)
    {
        return started_prefix(state, VimPrefix::g_references);
    }
    return completed_prefix(state, view, action.value());
}

// z の後ろの鍵を表の文字へ。<CR> は 0x0D（z<CR>）。ほかの特別な鍵と検索の文字列は表に無い 0。
[[nodiscard]] char32_t z_key_code(const VimKey &key) noexcept
{
    if (const auto *const character = std::get_if<VimCharacter>(&key); character != nullptr)
    {
        return character->code;
    }
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    return special != nullptr && *special == VimSpecialKey::enter ? carriage_return_character
                                                                  : char32_t{0};
}

// z の後ろの鍵（zl zh zL zH zs ze・ADR 0145 の決定 5。zt zz zb z<CR> z. z-・ADR 0146）。Esc は
// z を打ち消すだけ。表に無い鍵は Vim の nv_zet と同じく失敗して後ろを打ち切る。
[[nodiscard]] VimStep z_prefix_step(const VimState &state, const VimEditorView &view, VimKey key)
{
    if (const auto *const special = std::get_if<VimSpecialKey>(&key);
        special != nullptr && *special == VimSpecialKey::escape)
    {
        return VimStep{finished_input_wait(state), VimNoEffect{}};
    }
    const std::optional<VimAction> action = vim_z_action_for(z_key_code(key));
    if (action.has_value())
    {
        return completed_prefix(state, view, action.value());
    }
    return failed(VimStep{finished_input_wait(state), VimNoEffect{}}, VimRepeatFailure::refused);
}

// `Ctrl-w` の後ろの鍵 → 窓の命令。文字と特別な鍵は VimKeyTable の表の口を引き、検索の文字列は
// 表に無い。
[[nodiscard]] std::optional<VimWindowCommand> window_command_of(const VimKey &key) noexcept
{
    if (const auto *const character = std::get_if<VimCharacter>(&key); character != nullptr)
    {
        return vim_window_command_for(character->code);
    }
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    return special != nullptr ? vim_window_command_for(*special) : std::nullopt;
}

// `Ctrl-w` の後ろの大きさの鍵（ADR 0148 の 2026-11-22 の追補の決定 4）→ 枠の大きさの変え方。回数は
// 升の数で、回数が無ければ uncounted（既定は本物の Vim と同じ 1・設定 `pane_resize_step_vim` が on
// なら 1 回分の升・#1972）。`_` `|` は回数があればその数ちょうど。大きさの鍵でなければ値なし。
[[nodiscard]] std::optional<PaneSizing> window_resize_of(const VimState &state, const VimKey &key,
                                                         std::int32_t uncounted)
{
    const auto *const character = std::get_if<VimCharacter>(&key);
    const auto binding = character != nullptr ? vim_window_resize_for(character->code)
                                              : std::optional<VimWindowResizeBinding>{};
    if (!binding.has_value())
    {
        return std::nullopt;
    }
    const bool counted = state.count.has_value();
    return PaneSizing{
        counted ? binding.value().counted : binding.value().uncounted, binding.value().dimension,
        counted ? static_cast<std::int32_t>(std::min<std::size_t>(
                      count_of(state.count), std::numeric_limits<std::int32_t>::max()))
                : uncounted};
}
// `Ctrl-w` の後ろの桁（Vim の normal_cmd は `Ctrl-w` の後で count0 を opcount へ移して 0 から数え
// 直し、命令の前に掛ける・`2<C-w>3>` は 6・実測 2026-11-22）。`0` は後ろの桁を打っている間だけ桁。
// 桁でなければ値なし。
[[nodiscard]] std::optional<std::size_t> window_digit_of(const VimState &state, const VimKey &key)
{
    const auto *const character = std::get_if<VimCharacter>(&key);
    if (character == nullptr || character->code < U'0' || character->code > U'9')
    {
        return std::nullopt;
    }
    const bool typing =
        state.register_count.has_value() && state.register_count.value().typed.has_value();
    if (character->code == U'0' && !typing)
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(character->code - U'0');
}

// `Ctrl-w` の後ろの桁を足す。待ちは `Ctrl-w` のまま。前の回数（無ければ 1）と打ち直した桁は
// `"{name}` の後と同じ register_count に置き、回数は積（#1319 と同じ Vim の opcount）。
[[nodiscard]] VimStep window_counted(const VimState &state, std::size_t digit)
{
    const VimCount before = state.register_count.has_value() ? state.register_count.value().before
                                                             : state.count.value_or(VimCount{1});
    const VimCount typed = digit_appended(
        state.register_count.has_value() ? state.register_count.value().typed : std::nullopt,
        digit);
    VimState next = state;
    next.register_count = VimRegisterCount{before, typed};
    next.count = register_multiplied(before, typed);
    return VimStep{std::move(next), VimNoEffect{}};
}

// `Ctrl-w` の後ろの鍵（ADR 0148 の決定 7）。窓の命令を効果として返すだけで、モードと選択は
// 変えない（VISUAL のままで、枠を移るときに畳むのは controller）。回数は `Ctrl-w`
// の前と後ろの積で、 大きさの鍵（2026-11-22 の追補の決定
// 4）だけが升の数として読み、移る・分ける・閉じるは捨てる。 Esc
// は待ちを消すだけ。表に無い鍵は失敗して後ろを打ち切る。
[[nodiscard]] VimStep window_step(const VimState &state, const VimEditorView &view, VimKey key)
{
    if (const auto *const special = std::get_if<VimSpecialKey>(&key);
        special != nullptr && *special == VimSpecialKey::escape)
    {
        return VimStep{finished_input_wait(state), VimNoEffect{}};
    }
    if (const auto digit = window_digit_of(state, key); digit.has_value())
    {
        return window_counted(state, digit.value());
    }
    if (const auto resize = window_resize_of(state, key, view.uncounted_pane_cells);
        resize.has_value())
    {
        return VimStep{finished_input_wait(state), resize.value()};
    }
    const std::optional<VimWindowCommand> command = window_command_of(key);
    if (!command.has_value())
    {
        return failed(VimStep{finished_input_wait(state), VimNoEffect{}},
                      VimRepeatFailure::refused);
    }
    return VimStep{finished_input_wait(state), command.value()};
}

[[nodiscard]] bool is_escape(const VimKey &key) noexcept
{
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    return special != nullptr && *special == VimSpecialKey::escape;
}
} // namespace

namespace detail
{
// 待っていた鍵にならなかったときの判定の 1 本。Esc は回数・保留・待ち・選んだレジスタを消すだけで
// 失敗にせず（Vim の normal_cmd は 2 鍵目が ESC なら命令を呼ばずに clearop して終わる・鳴らない・
// 後ろの鍵が効く）、ほかは refused を返す（`m` `'` `` ` `` `[` `]` `"` `q` `@`・#1369）。
[[nodiscard]] VimStep escaped_or_refused(const VimState &state, const VimKey &key, VimStep refused)
{
    return is_escape(key) ? VimStep{finished_input_wait(state), VimNoEffect{}} : std::move(refused);
}

// ほかの鍵は待ちだけを消して失敗にする形。
[[nodiscard]] VimStep escaped_or_refused(const VimState &state, const VimKey &key)
{
    return escaped_or_refused(
        state, key,
        failed(VimStep{finished_input_wait(state), VimNoEffect{}}, VimRepeatFailure::refused));
}
} // namespace detail

namespace
{
// `m{name}`（ADR 0152 の決定 3）。今のキャレットを置いた新しい値を添え、本文も選択も動かさない
// （VISUAL のまま）。オペレータの後ろへは来ない（pending_step が打ち消す）。
[[nodiscard]] VimStep mark_set_step(const VimState &state, const VimEditorView &view,
                                    const VimKey &key)
{
    const auto *const character = std::get_if<VimCharacter>(&key);
    if (character == nullptr)
    {
        return escaped_or_refused(state, key);
    }
    VimStep step{finished_input_wait(state), VimNoEffect{}};
    const auto marks = vim_mark_set(*view.marks, character->code,
                                    vim_mark_position_of(view.text, view.selection.caret));
    if (!marks)
    {
        return failed(std::move(step), marks.error());
    }
    step.marks = marks.value();
    return step;
}

// `'{name}` `` `{name} ``（決定 3）。名前を解いて着地を view に置き、移動の表の 1 本
// （mark_line / mark_exact）へ写す。置いていないマークは E20、本文の外の行は E19 の失敗。
[[nodiscard]] VimStep mark_jump_step(const VimState &state, const VimEditorView &view,
                                     VimPrefix prefix, const VimKey &key)
{
    const auto *const character = std::get_if<VimCharacter>(&key);
    if (character == nullptr)
    {
        return escaped_or_refused(state, key);
    }
    VimStep unmoved{finished_input_wait(state), VimNoEffect{}};
    const auto mark = vim_mark_named(*view.marks, character->code);
    if (!mark)
    {
        return failed(std::move(unmoved), mark.error());
    }
    const auto landing = vim_mark_offset(view.text, mark.value());
    if (!landing.has_value())
    {
        return failed(std::move(unmoved), VimRepeatFailure::not_found);
    }
    VimEditorView marked = view;
    marked.mark_landing = landing.value();
    return completed_prefix(state, marked,
                            prefix == VimPrefix::mark_line ? VimAction::move_mark_line
                                                           : VimAction::move_mark_exact);
}

// `[` `]` の後ろの 1 鍵。族は未実装なので、どの鍵でも何も動かさずに失敗する（`[{` の `{` を
// 段落の移動として流さない・保留中のオペレータも打ち消す・#1334）。Esc は鳴らさずに打ち消すだけで
// 後ろの鍵が効く（`[<Esc>x` `d[<Esc>x` は x が消す・`z<Esc>` と同じ・実測・#1344）。`[d` `]d`
// は同じ失敗の歩に、診断の跳びの効果を回数つきで添える（#1939・Vim の `[d` は定義を表示するだけで
// 本文もキャレットも変えない）。
[[nodiscard]] VimStep bracket_step(const VimState &state, VimPrefix prefix, const VimKey &key)
{
    const auto *const character = std::get_if<VimCharacter>(&key);
    if (character == nullptr || character->code != U'd')
    {
        return escaped_or_refused(state, key);
    }
    return detail::diagnostic_commanded(state,
                                        prefix == VimPrefix::bracket_forward
                                            ? DiagnosticCommand::next
                                            : DiagnosticCommand::previous,
                                        escaped_or_refused(state, key));
}

// `gr` の後ろの 1 鍵（#1947・ADR 0191 の決定 4）。`r` は表に行が無かったときと同じ失敗の歩に参照の
// 問いの効果を添え（`gd` と同じ）、`n` は名前の変更の問い（#2004・ADR 0194 の決定 7・Neovim の
// `grn`）を、`a` はクイックフィックスの問い（#2005・ADR 0194 の決定 8・Neovim の `gra`）を同じ形で
// 添え、ほかの鍵は失敗する。Esc は鳴らさずに打ち消すだけ。
[[nodiscard]] std::optional<LanguageQueryKind> g_references_query(const VimKey &key) noexcept
{
    const auto *const character = std::get_if<VimCharacter>(&key);
    if (character == nullptr)
    {
        return std::nullopt;
    }
    switch (character->code)
    {
    case U'r':
        return LanguageQueryKind::references;
    case U'n':
        return LanguageQueryKind::rename;
    case U'a':
        return LanguageQueryKind::code_action;
    default:
        return std::nullopt;
    }
}

[[nodiscard]] VimStep g_references_step(const VimState &state, const VimKey &key)
{
    const auto query = g_references_query(key);
    if (!query.has_value())
    {
        return escaped_or_refused(state, key);
    }
    return detail::language_queried(state, query.value(), escaped_or_refused(state, key));
}

[[nodiscard]] VimStep awaited_step(const VimState &state, const VimEditorView &view,
                                   VimPrefix prefix, VimKey key)
{
    switch (prefix)
    {
    case VimPrefix::g:
        return g_prefix_step(state, view, key);
    case VimPrefix::r:
        return replacement_key(state, view, key);
    case VimPrefix::q:
        return started_macro(state, key);
    case VimPrefix::at:
        return replayed_macro(state, key);
    case VimPrefix::quote:
        return selected_register(state, key);
    case VimPrefix::z:
        return z_prefix_step(state, view, key);
    case VimPrefix::window_command:
        return window_step(state, view, key);
    case VimPrefix::mark:
        return mark_set_step(state, view, key);
    case VimPrefix::mark_line:
    case VimPrefix::mark_exact:
        return mark_jump_step(state, view, prefix, key);
    case VimPrefix::insert_register:
        return insert_register_step(state, view, key);
    case VimPrefix::insert_control_g:
        return detail::insert_control_g_step(state, view, key);
    case VimPrefix::bracket_back:
    case VimPrefix::bracket_forward:
        return bracket_step(state, prefix, key);
    case VimPrefix::leader:
        return detail::leader_step(state, view, key);
    case VimPrefix::leader_leader:
        return detail::leader_leader_step(state, view, key);
    case VimPrefix::g_references:
        return g_references_step(state, key);
    case VimPrefix::zet:
        return detail::zet_step(state, key);
    }
    std::unreachable();
}

// イージーモーションの次の 1 鍵（f F s の文字か印の鍵・ADR 0163 の決定
// 4・5・VimStepEasyMotion.cpp）。
[[nodiscard]] VimStep awaited_step(const VimState &state, const VimEditorView &view,
                                   EasyMotionKind kind, VimKey key)
{
    return detail::easymotion_awaited(state, view, kind, key);
}

[[nodiscard]] VimStep awaiting_step(const VimState &state, const VimEditorView &view, VimKey key)
{
    if (!state.input_wait.has_value())
    {
        std::unreachable();
    }
    // 1 鍵を待つ NORMAL / VISUAL の命令（`r` `f` `t` `g` `z` `"` `q` `@` `m` `'` `Ctrl-w`
    // とテキスト オブジェクト）は K_DEL を名前にも対象にも読まず、Vim の clearopbeep
    // で失敗して後ろを打ち切る （`r<Del>x` `f<Del>x` `g<Del>x`
    // は本文を変えない・実測・#1325）。INSERT の `Ctrl-r` の待ちは除く。
    if (const auto *const special = std::get_if<VimSpecialKey>(&key);
        special != nullptr && *special == VimSpecialKey::delete_key &&
        state.mode != VimMode::insert)
    {
        // VISUAL は clearop が選択を残すので待ちだけを消し、NORMAL はオペレータと回数も捨てる。
        VimStep refused = is_visual_mode(state.mode)
                              ? VimStep{finished_input_wait(state), VimNoEffect{}}
                              : cancelled(state);
        return failed(std::move(refused), VimRepeatFailure::refused);
    }
    return std::visit([&](const auto wait) { return awaited_step(state, view, wait, key); },
                      state.input_wait.value());
}

// 鍵の種類とモードの組（ADR 0012 の決定 4 / ADR 0032 の決定 3）。鍵の種類が増えたら
// std::visit の写し先が足りずコンパイルが落ちる（CPP-002）。
[[nodiscard]] VimStep pressed(const VimState &state, const VimEditorView &view, VimCharacter key)
{
    switch (state.mode)
    {
    case VimMode::normal:
        return normal_character(state, view, key);
    case VimMode::insert:
        return insert_character(state, view, key);
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        return visual_character(state, view, key);
    }
    std::unreachable();
}

[[nodiscard]] VimStep pressed(const VimState &state, const VimEditorView &view, VimSpecialKey key)
{
    switch (state.mode)
    {
    case VimMode::normal:
        return normal_special(state, view, key);
    case VimMode::insert:
        return insert_special(state, view, key);
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        return visual_special(state, view, key);
    }
    std::unreachable();
}

// 確定した検索は入力行からだけ来る。INSERT には届かない（斜線は文字・決定 2）。
[[nodiscard]] VimStep pressed(const VimState &state, const VimEditorView &view,
                              const VimSearchPattern &key)
{
    switch (state.mode)
    {
    case VimMode::insert:
        return VimStep{state, VimNoEffect{}};
    case VimMode::normal:
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        return searched_key(state, view, key);
    }
    std::unreachable();
}

[[nodiscard]] VimStep stepped(const VimState &state, const VimEditorView &view, VimKey key)
{
    if (state.input_wait.has_value())
    {
        return awaiting_step(state, view, key);
    }
    return std::visit([&](const auto &value) { return pressed(state, view, value); }, key);
}

} // namespace

namespace detail
{
// `\` `\\` の待ちに当たらなかった鍵（ADR 0163 の追補 2026-11-17 の
// 3）。待ちと回数・保留・レジスタの 名指しを捨てて鳴らし、その鍵を普通の鍵として流し直す（Vim の
// map の待ちが当たらなかったときと 同じ）。Esc は鳴らさない Esc
// として流す。表示領域と文字組みの要求はそのまま返す（controller が
// 待ちのある元の状態で同じ鍵を流し直す）。
[[nodiscard]] VimStep rerouted(const VimState &state, const VimEditorView &view, const VimKey &key)
{
    VimStep step = stepped(finished_input_wait(state), view, key);
    if (is_escape(key) || step.failure.has_value() || step.viewport_request ||
        step.layout_request.has_value() || step.row_request.has_value())
    {
        return step;
    }
    return failed(std::move(step), VimRepeatFailure::refused);
}
} // namespace detail

namespace
{
// ------------------------------------------ 組み立て中の入力を捨てる（Issue #92 / ADR 0032）

// 途中まで組み立てた入力を捨てた状態。engine の外の出来事（入力行の取消・外からの割り込み）の
// あとでは、回数・保留オペレータ・次キー待ち・INSERT の入力記録・組み立て中の `.` の記録は
// どれも続きを持てない。モード・直前の変更・検索と文字検索の記憶・無名レジスタは保つ。
// 捨てる範囲を決めるのはこの 1 か所だけである（ARC-001 / ARC-004）。
[[nodiscard]] VimState input_discarded(const VimState &state)
{
    VimState next = state;
    next.count = std::nullopt;
    next.pending = std::nullopt;
    next.input_wait = std::nullopt;
    next.selected_register = std::nullopt;
    next.register_count = std::nullopt;
    next.insert_repeat = std::nullopt;
    next.recording = std::nullopt;
    next.insert_start = std::nullopt;
    next.block_insert = std::nullopt;
    next.auto_indented = false;
    next.typed_space = false;
    next.arrow_keeps_insert = false;
    next.indent_marks = VimIndentMarks{};
    next.easy_motion = std::nullopt;
    next.completion_offer = nullptr;
    next.insert_completion = nullptr;
    return next;
}
} // namespace

VimState vim_cancelled_input(const VimState &state)
{
    // 入力行の取消は、割り込みが捨てるものに加えて欲しい列も捨て、モードを休止へ戻す（決定 1）。
    VimState next = input_discarded(state);
    next.wanted_column = std::nullopt;
    next.mode = rested_mode(state.mode);
    return next;
}

VimState vim_interrupted(const VimState &state)
{
    // INSERT の `Ctrl-o` の印も捨てる（ADR 0182 の決定 8）。
    VimState next = vim_operator_cleared(state);
    next.insert_restart = std::nullopt;
    return next;
}

VimState vim_operator_cleared(const VimState &state)
{
    return input_discarded(state);
}

bool vim_pending_splits_characters(const VimState &state) noexcept
{
    if (!state.pending.has_value())
    {
        return false;
    }
    switch (state.pending.value().operation)
    {
    case VimOperator::remove:
    case VimOperator::change:
    case VimOperator::yank:
        return true;
    case VimOperator::toggle_case:
    case VimOperator::lower_case:
    case VimOperator::upper_case:
    case VimOperator::shift_right:
    case VimOperator::shift_left:
    case VimOperator::comment:
        return false;
    }
    std::unreachable();
}

VimState vim_switched_document(const VimState &state, std::optional<VimWantedColumn> wanted_column,
                               std::optional<VimCount> scroll_lines)
{
    // VISUAL と INSERT は文書の上の出来事なので持ち越さない（ADR 0056 の決定 4）。
    VimState next = input_discarded(state);
    next.mode = VimMode::normal;
    next.insert_restart = std::nullopt;
    next.wanted_column = wanted_column;
    next.scroll_lines = scroll_lines;
    return next;
}

VimState vim_register_stored(const VimState &state, char name, const VimRegister &value)
{
    // 数字と `-` は置き換えるだけ（`:let @0=` に当たる・ADR 0050 の決定 7）。
    const auto numbered = vim_numbered_index(static_cast<char32_t>(name));
    if (numbered.has_value() || name == '-')
    {
        VimState next = state;
        VimRegisterSnapshot &target =
            numbered.has_value() ? next.numbered.registers.at(numbered.value()) : next.small_delete;
        target = VimRegisterSnapshot::from(value);
        return next;
    }
    const auto index = vim_register_index(static_cast<char32_t>(name));
    if (!index.has_value())
    {
        return state;
    }
    VimState next = state;
    VimRegisterSnapshot &target = next.registers.registers.at(index.value());
    target = VimRegisterSnapshot::from(
        name >= 'A' && name <= 'Z' ? appended_recording(target.value(), value.text) : value);
    return next;
}

bool vim_reads_unnamed_clipboard(const VimState &state, const VimKey &key) noexcept
{
    // VISUAL の `p` `P` も読む（Vim の nv_put_opt の adjust_clip_reg・#1418・矩形は #1461）。
    const bool puts = state.mode == VimMode::normal || state.mode == VimMode::visual ||
                      state.mode == VimMode::visual_line || state.mode == VimMode::visual_block;
    if (!state.clipboard_unnamed || state.selected_register.has_value() ||
        state.pending.has_value() || state.input_wait.has_value() || !puts)
    {
        return false;
    }
    // 鍵 → 動作は表の 1 本（CPP-012）。`p` `P` の文字を比べない。
    const auto *const character = std::get_if<VimCharacter>(&key);
    if (character == nullptr)
    {
        return false;
    }
    const auto action = vim_action_for(character->code);
    return action == VimAction::put_after || action == VimAction::put_before;
}

bool vim_put_reads_unnamed_clipboard(const VimState &state,
                                     std::optional<char> register_name) noexcept
{
    return state.clipboard_unnamed && !register_name.has_value();
}

namespace
{
// 鍵が `+` か `*`（クリップボードの名前）か（#1040）。INSERT の `Ctrl-r`
// は名前がそれのときだけ読む。
[[nodiscard]] bool names_clipboard(const VimKey &key) noexcept
{
    const auto *const character = std::get_if<VimCharacter>(&key);
    return character != nullptr && vim_register_names_clipboard(character->code);
}
} // namespace

bool vim_register_names_clipboard(char32_t name) noexcept
{
    const auto selection = register_selection_of(name);
    return selection.has_value() && selection.value().target == VimRegisterTarget::clipboard;
}

std::optional<std::string> vim_register_text_of(const VimState &state, std::string_view file_name,
                                                char32_t name)
{
    const auto selection = register_selection_of(name);
    if (!selection.has_value())
    {
        return std::nullopt;
    }
    return register_read(state, file_name, selection).text;
}

bool vim_reads_clipboard(const VimState &state, const VimKey &key) noexcept
{
    if (vim_reads_unnamed_clipboard(state, key))
    {
        return true;
    }
    if (state.selected_register.has_value() &&
        state.selected_register.value().target == VimRegisterTarget::clipboard)
    {
        return true;
    }
    if (!state.input_wait.has_value())
    {
        return false;
    }
    const auto *const prefix = std::get_if<VimPrefix>(&state.input_wait.value());
    if (prefix == nullptr)
    {
        return false;
    }
    return *prefix == VimPrefix::at ||
           (*prefix == VimPrefix::insert_register && names_clipboard(key));
}

bool vim_continues_count(const VimState &state, const VimKey &key) noexcept
{
    if (state.mode == VimMode::insert || state.input_wait.has_value())
    {
        return false;
    }
    const auto *const character = std::get_if<VimCharacter>(&key);
    return character != nullptr && character->code == U'0' && counts_as_digit(state, U'0');
}

VimState vim_command_line_remembered(const VimState &state, std::string line)
{
    if (line.empty())
    {
        return state;
    }
    VimState next = state;
    next.last_command_line = std::make_shared<const std::string>(std::move(line));
    return next;
}

VimState vim_clipboard_loaded(const VimState &state, VimRegister value)
{
    VimState next = state;
    next.clipboard = VimRegisterSnapshot::from(value);
    return next;
}

VimState vim_unnamed_loaded(const VimState &state, VimRegister value)
{
    // 自分が書いた本文なら種類（矩形・末尾が改行の文字単位）を保つ（追補（#848）の決定 G）。
    if (value.text == vim_clipboard_text_of(state.unnamed_register.value()))
    {
        return state;
    }
    VimState next = state;
    next.unnamed_register = VimRegisterSnapshot::from(value);
    return next;
}

std::size_t vim_search_count(const VimState &state) noexcept
{
    return resolved_count(state);
}

VimViewport vim_viewport_of(const VimEditorView &view) noexcept
{
    return view.viewport.value_or(VimViewport{LineNumber{1}, 1, 0});
}

namespace
{
// 範囲だけの行が解いた行（1 始まり・本文の中）を `{N}G` の回数として置いた状態。跳ぶ `:N` と
// オペレータ待ちの `:N`（#1549）が同じ着地を引く。
[[nodiscard]] VimState line_counted(const VimState &state, std::size_t line)
{
    VimState counted = state;
    counted.pending = std::nullopt;
    counted.count = VimCount{std::max(line, single_step)};
    return counted;
}

// 範囲だけの行の断り（E16・E20）の報せ。
[[nodiscard]] VimSearchNotice line_refusal(VimSearchNoticeKind kind)
{
    return VimSearchNotice{kind, {}, std::nullopt};
}
} // namespace

VimStep vim_line_jumped(const VimState &state, const VimEditorView &view,
                        const ExLineRequest &request)
{
    // 番地の無い要求（VISUAL の `:` が置く `'<,'>` だけの行）は動かさない（ADR 0022 の追補
    // #1526 / #2048・窓の Vim の実測）。
    if (request.range.addresses.empty())
    {
        return VimStep{detail::ex_rested(state), VimNoEffect{}};
    }
    if (ex_range_walks(request.range))
    {
        return detail::ex_located_step(
            state, view, request.range,
            [](const VimState &next, const VimEditorView &moved, const ExRange &lines)
            { return vim_line_jumped(next, moved, ExLineRequest{lines}); });
    }
    const auto line = detail::ex_line_resolved(view, request.range);
    if (!line)
    {
        return detail::ex_noticed(state, line_refusal(line.error()), VimRepeatFailure::refused);
    }
    // Vim 9.1 の `:N` は jump ではない（`:help jump-motions` に無い）ので `''` は置かない。
    VimStep step = landed_step(line_counted(state, line.value()), view, VimMotion::document_last);
    // 鍵ではないので `.` の直前の変更は保つ（`x:+2<CR>.` `x:7<CR>.` は `x` を繰り返す・
    // 実測 #2048）。
    step.next.last_change = state.last_change;
    return step;
}

namespace detail
{
// 矩形の `C` `D` は Vim の v_visop が curswant を MAXCOL にしてから流す（#1361・#1417）。
// do_pending_operator はその curswant を前の選択（b_visual.vi_curswant）に置き、get_op_vcol は
// 終わりの桁を一番長い行の行末にする（#1436）。前の選択と覚え直す仮想桁の両方がここを読む。
[[nodiscard]] VimState block_line_end_state(const VimState &state, VimAction action)
{
    if (state.mode != VimMode::visual_block ||
        (action != VimAction::change_to_line_end && action != VimAction::remove_to_line_end))
    {
        return state;
    }
    VimState left = state;
    left.wanted_column = VimWantedColumn{VimColumnWish::at_line_end, VirtualColumn{1}};
    return left;
}
} // namespace detail

namespace
{
// VISUAL を抜けた鍵が前の選択を置く 1 か所（ADR 0018 の追補・#1039）。Esc・オペレータ・`c` で
// INSERT へ入る道を区別せず、鍵の前が VISUAL で後が VISUAL でなければ鍵の前の選択を覚える
// （Vim の end_visual_mode と do_pending_operator）。`.` の VISUAL の再生は置かず、再生の鍵が
// VISUAL にいるあいだ印を持ち越す（Vim の redo_VIsual_busy・実測）。
// 文字単位と行単位の VISUAL の `p` `P` だけは、ここで置いた値を VimStep.visual_after が効果の後に
// 貼った本文の両端で置き直す（ADR 0018 の追補 #1418・Vim の nv_put_opt）。
// 前の選択に置く欲しい列（#1361）は block_line_end_state の 1 本（引数を待つ鍵の `C` `D` は
// 文字なので除く）。
[[nodiscard]] VimState visual_left_state(const VimState &state, const VimKey &key)
{
    const auto *const character = std::get_if<VimCharacter>(&key);
    if (state.input_wait.has_value() || character == nullptr)
    {
        return state;
    }
    const auto action = vim_action_for(character->code);
    return action.has_value() ? block_line_end_state(state, action.value()) : state;
}

[[nodiscard]] VimStep visual_remembered(const VimState &state, const VimEditorView &view,
                                        const VimKey &key, VimStep step)
{
    if (!is_visual_mode(state.mode))
    {
        return step;
    }
    const bool redoing = state.redoing_visual && vim_key_replayed(view.source);
    if (is_visual_mode(step.next.mode))
    {
        step.next.redoing_visual = redoing;
        return step;
    }
    if (redoing)
    {
        return step;
    }
    VimMarks marks = step.marks.value_or(*view.marks);
    marks.last_visual = visual_left(visual_left_state(state, key), view);
    step.marks = std::move(marks);
    return step;
}

// `"{name}` の前の回数は、回数と選んだレジスタが両方残るあいだだけ持つ（#1319）。オペレータへ
// 移った回数は pending が持ち、移動や命令で回数を使い終えれば Vim の opcount も 0 に戻る。
// `Ctrl-w` の後ろの桁（window_counted）も、`Ctrl-w` の待ちが残るあいだは同じ形で持つ。
[[nodiscard]] VimStep register_count_kept(VimStep step)
{
    const auto *const prefix = step.next.input_wait.has_value()
                                   ? std::get_if<VimPrefix>(&step.next.input_wait.value())
                                   : nullptr;
    const bool window_waiting = prefix != nullptr && *prefix == VimPrefix::window_command;
    if (!step.next.count.has_value() ||
        (!step.next.selected_register.has_value() && !window_waiting))
    {
        step.next.register_count = std::nullopt;
    }
    return step;
}
} // namespace

VimStep vim_pointer_selected(const VimState &state, const VimEditorView &view, Selection selection,
                             VimMode mode)
{
    // 一度 NORMAL へ離れた形で前の選択を覚えさせ（visual_remembered は VISUAL
    // を抜ける歩だけ書く）、 それから押しの VISUAL を置く。input_discarded は last_change
    // とレジスタとマクロの録画を保つ。
    VimState left = input_discarded(state);
    left.mode = VimMode::normal;
    VimStep step = visual_remembered(state, view, VimKey{VimSpecialKey::escape},
                                     VimStep{std::move(left), VimNoEffect{}});
    step.next.mode = mode;
    step.next.wanted_column = std::nullopt;
    step.next.redoing_visual = false;
    step.effect = VimSelect{selection};
    return step;
}

VimStep vim_step(const VimState &state, const VimEditorView &view, VimKey key)
{
    // 開いている INSERT の補完は、補完の鍵でない鍵の前に確定する（#1845・Vim の ins_compl_prep・
    // 確定は状態だけを変える）。確定した状態は補完を持たないので、入り直しは 1 回で止まる。
    if (detail::completion_ends(state, key))
    {
        return vim_step(detail::completion_settled(state), view, std::move(key));
    }
    auto step = detail::arrow_keep_settled(
        state,
        register_count_kept(auto_indent_noted(
            state, view.text,
            insert_start_kept(state, stepped(insert_started(state, view, key), view, key), key),
            key)));
    if (step.layout_request.has_value() || step.row_request.has_value() || step.viewport_request)
    {
        return step;
    }
    step = visual_remembered(state, view, key, std::move(step));
    return insert_restart_noted(
        state, view,
        change_marked(view, macro_recorded(state, view,
                                           vim_recorded(state, view, std::move(step), key), key)),
        key);
}

namespace
{
// 検索か `;` を含む番地へのオペレータ（`d:/pat/`・#2084）。範囲を歩いて行の番地に替え、同じ道へ
// 流す。オペレータの始まりは歩く前のキャレットのまま（Vim の oap->start）で、`;` が動かした
// カーソルが残るのは断ったときだけ。
[[nodiscard]] VimStep located_command_operated(const VimState &state, const VimEditorView &view,
                                               const VimCommandMotion &motion, const ExRange &range)
{
    VimExLocation located = detail::ex_range_located(state, view, range);
    const VimState next = detail::ex_location_remembered(state, located);
    VimCommandMotion placed = motion;
    placed.line = ExLineRequest{located.range};
    VimStep step = located.failure.has_value()
                       ? detail::ex_noticed(vim_operator_cleared(next), located.failure.value(),
                                            VimRepeatFailure::refused)
                       : vim_command_operated(next, view, placed);
    if (!step.failure.has_value())
    {
        located.cursor.reset();
    }
    return detail::ex_location_noted(std::move(step), view, located);
}
} // namespace

VimStep vim_command_operated(const VimState &state, const VimEditorView &view,
                             const VimCommandMotion &motion)
{
    if (!state.pending.has_value())
    {
        return VimStep{state, VimNoEffect{}};
    }
    if (motion.line.has_value() && ex_range_walks(motion.line.value().range))
    {
        return located_command_operated(state, view, motion, motion.line.value().range);
    }
    // 行き先は `:N` と同じ着地（document_last）で、跳ばない命令はキャレットのまま。範囲は検索の
    // 後ろのオペレータと同じ exclusive の 1 本の規則を通り、空の範囲も同じ道（Vim の nv_colon の
    // MCHAR・inclusive = FALSE → do_pending_operator）。`:` は jump ではないので `''` を置かない。
    // `d:s/a/b/` は置換が先にキャレットを動かすので、範囲は置換の前のキャレット（origin）から今の
    // キャレットまで（ADR 0168 の追補 16・実測）。
    const Offset caret = motion.origin.value_or(view.selection.caret);
    // 番地の無い要求（`d:'<,'>`）は跳ばない（今のキャレットまでの空の範囲・窓の Vim の
    // 実測 #2048）。
    const bool jumps = motion.line.has_value() && !motion.line.value().range.addresses.empty();
    const auto line = jumps ? detail::ex_line_resolved(view, motion.line.value().range)
                            : std::expected<std::size_t, VimSearchNoticeKind>{std::size_t{0}};
    if (!line)
    {
        // 行に解けない番地（`d:'a` のマークが無い・`d:-9`）はオペレータを捨てて断る（Vim の
        // clearopbeep・実測 #2048）。
        return detail::ex_noticed(vim_operator_cleared(state), line_refusal(line.error()),
                                  VimRepeatFailure::refused);
    }
    const Offset destination =
        jumps ? landing_of(view, line_counted(state, line.value()), VimMotion::document_last).offset
              : view.selection.caret;
    VimStep step = performed(state, view, operator_start(caret, destination),
                             exclusive_range(view.text, characters_between(caret, destination)));
    // INSERT の `Ctrl-o` の印は鍵の出口と同じ 1 本で進める（ADR 0182 の決定 2・4）。確定の鍵は
    // `<CR>` で、`<C-o>d:5<CR>` は命令が終わって due に、打った `<C-o>c:5<CR>` は OP_CHANGE の
    // KeyTyped で 印を消す（Vim 9.1 の実測・まとめ枝 #1563）。
    return insert_restart_noted(
        state, view,
        change_marked(view, command_motion_recorded(state, view, std::move(step), motion.typed)),
        VimKey{VimSpecialKey::enter});
}
} // namespace nenenib::core
