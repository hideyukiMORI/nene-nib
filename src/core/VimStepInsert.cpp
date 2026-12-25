#include "VimStepDetail.hpp"

#include "CaretMotion.hpp"
#include "CaretMove.hpp"
#include "DocumentCaret.hpp"
#include "IndentGuide.hpp"
#include "LineEnding.hpp"
#include "Selection.hpp"
#include "Utf8.hpp"
#include "VimAction.hpp"
#include "VimBlockInsert.hpp"
#include "VimCaret.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimIndent.hpp"
#include "VimInsertStart.hpp"
#include "VimRegisterTarget.hpp"
#include "VimRegisterText.hpp"
#include "VimRepeatFailure.hpp"
#include "VimReplay.hpp"
#include "VimScrollDirection.hpp"
#include "VimWhichWrap.hpp"
#include "VimWordClass.hpp"
#include "VimWordMotion.hpp"
#include "VimWrapKey.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::core
{
using detail::backward_characters;
using detail::block_copied_body;
using detail::block_insert_edit;
using detail::block_insert_moved;
using detail::display_view;
using detail::erased_nothing;
using detail::failed;
using detail::finished_input_wait;
using detail::insert_character;
using detail::insert_paused;
using detail::insert_special;
using detail::last_code_point_size;
using detail::line_feed;
using detail::line_of;
using detail::page_stays;
using detail::page_step;
using detail::pauses_insert;
using detail::register_read;
using detail::register_selection_of;
using detail::repeated;
using detail::requested_layout;
using detail::requested_viewport;
using detail::single_step;
using detail::started_prefix;

namespace
{
// INSERT の移動の鍵がキャレットを to へ動かす。挿入の反復はここで切れる（ADR 0028 の決定 3）。
[[nodiscard]] VimStep insert_moved_to(const VimState &state, Offset to)
{
    VimState next = state;
    next.insert_repeat = std::nullopt;
    return VimStep{std::move(next), VimMoveTo{to}};
}

[[nodiscard]] VimStep insert_moved(const VimState &state, const TextBuffer &text, Offset caret,
                                   CaretMotion motion)
{
    return insert_moved_to(
        state,
        moved_caret(text, caret, CaretMoveRequest{motion, single_step, CaretUnit::code_point}));
}

// INSERT の矢印が読む窓の初めの大きさ（行の全体は写さない・長い結合文字の列では倍に広げる）。
constexpr std::size_t arrow_window_bytes = 64;
constexpr std::size_t longest_code_point_bytes = 4;
// 索引を持つ本文の `Ctrl-w` が読む窓の初めの大きさ（#1258・語が長ければ倍に広げる）。
constexpr std::size_t erase_window_bytes = 64;
// autoindent の字下げの空白を数える窓の初めの大きさ（#1086・行の全体は写さない・長ければ倍に）。
constexpr std::size_t blank_window_bytes = 64;
// 字下げに数える文字（Vim の get_indent_str と VIM_ISWHITE は空白と Tab だけ）。memchr を引く
// string の find 系は core の外のシンボルになるので、1 文字ずつ比べる（ARC-003）。
[[nodiscard]] constexpr bool is_indent_blank(char unit) noexcept
{
    return unit == ' ' || unit == '\t';
}

} // namespace

namespace detail
{
std::size_t trailing_blank_bytes(const TextBuffer &text, Offset floor, Offset caret)
{
    std::size_t count = 0;
    std::size_t window = blank_window_bytes;
    while (caret.value - count > floor.value)
    {
        const Offset end{caret.value - count};
        const Offset begin{end.value - std::min(window, end.value - floor.value)};
        const std::string piece = text.text_range(begin, end);
        const auto last = std::ranges::find_if_not(piece.rbegin(), piece.rend(), is_indent_blank);
        if (last != piece.rend())
        {
            return count + static_cast<std::size_t>(last - piece.rbegin());
        }
        count += piece.size();
        window *= 2;
    }
    return count;
}
} // namespace detail

namespace
{
using detail::trailing_blank_bytes;

// 字下げを写した行を離れるときに消す範囲と、消した後のカーソル（Vim の stop_insert の did_ai の
// 歩き・#1086）。キャレットの下が空白なら前向きに、行の終わりまで空白なら行末から後ろ向きに空白と
// Tab を消す。非空白に当たった所で止まり、その文字が行の最後の 1 バイトの文字ならカーソルは行末
// （Vim の `++curwin->w_cursor.col`）。どちらも消す範囲の後ろの本文の位置で、Esc はここから 1 文字
// 左へ戻る。
using AutoIndentTrim = std::pair<OffsetRange, Offset>;
[[nodiscard]] AutoIndentTrim auto_indent_trim(const TextBuffer &text, Offset caret)
{
    const LineNumber line = line_of(text, caret);
    const Offset end = text.line_end(line);
    const std::size_t after = detail::leading_blank_bytes(text, caret, end);
    if (caret.value + after < end.value)
    {
        const bool onto_end = caret.value + after + 1 == end.value;
        return {OffsetRange{caret, Offset{caret.value + after}},
                Offset{caret.value + (onto_end ? single_step : 0)}};
    }
    const Offset begin{caret.value - trailing_blank_bytes(text, text.line_start(line), caret)};
    return {OffsetRange{begin, end}, begin};
}

// 消す範囲を消してキャレットを final（消す範囲より前か頭）に置く効果（#1086）。final から消す範囲
// までの本文は元のまま書き戻し、INSERT の 1 単位に吸収する。消すものが無ければ動くだけ。
[[nodiscard]] VimEffect trimmed_effect(const TextBuffer &text, OffsetRange removed, Offset final)
{
    if (is_empty(removed))
    {
        return VimMoveTo{final};
    }
    const Offset from{std::min(final.value, removed.begin.value)};
    return VimReplaceRange{OffsetRange{from, removed.end}, text.text_range(from, removed.begin),
                           final, EditBoundary::absorb, VimLineMarks::shifted};
}

// 消した後のカーソルから 1 文字左（行頭なら動かない・Vim の ins_esc の oneleft）。行末へ寄せた
// カーソル（caret の 1 バイトの文字の後ろ）は caret へ戻る。
[[nodiscard]] Offset trimmed_left(const TextBuffer &text, Offset caret, Offset cursor)
{
    if (cursor == text.line_start(line_of(text, caret)))
    {
        return cursor;
    }
    return cursor.value > caret.value ? caret : backward_characters(text, cursor, single_step);
}

// 字下げを消してカーソルの桁が変わったとき、欲しい列は消す前のキャレットの桁のまま（Vim の
// ins_esc は stop_insert の前後で桁が変わると w_set_curswant を立てない・`o<Esc>j` は字下げの
// 桁へ・実測）。
[[nodiscard]] VimState trimmed_wanted(VimState next, const TextBuffer &text, Offset caret)
{
    next.wanted_column =
        VimWantedColumn{VimColumnWish::at_column, caret_virtual_column(text, caret)};
    return next;
}

// 字下げを写した印のまま Esc を打った（#1086）。消すものもカーソルの動きも無ければ今の Esc のまま。
[[nodiscard]] VimStep auto_indent_escaped(const VimState &state, const VimEditorView &view,
                                          VimStep step)
{
    if (!state.auto_indented)
    {
        return step;
    }
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const auto [removed, cursor] = auto_indent_trim(text, caret);
    if (cursor == caret && is_empty(removed))
    {
        return step;
    }
    const Offset final = trimmed_left(text, caret, cursor);
    step.next = trimmed_wanted(std::move(step.next), text, caret);
    step.insert_left = cursor.value - final.value;
    step.effect = trimmed_effect(text, removed, final);
    return step;
}

// 字下げを写した印のまま上下の矢印で行を離れた（Vim の ins_up ins_down の start_arrow →
// stop_insert・#1086）。離れた行の字下げを消し、行き先は消す前の本文で決めた位置（下の行なら消した
// ぶん詰める）。
[[nodiscard]] VimStep auto_indent_left_line(const VimState &state, const VimEditorView &view,
                                            VimStep step)
{
    const auto *const moved = std::get_if<VimMoveTo>(&step.effect);
    if (!state.auto_indented || moved == nullptr)
    {
        return step;
    }
    const auto [removed, cursor] = auto_indent_trim(view.text, view.selection.caret);
    if (is_empty(removed))
    {
        return step;
    }
    const std::size_t length = removed.end.value - removed.begin.value;
    const Offset target = moved->caret;
    const Offset landing{target.value > removed.begin.value ? target.value - length : target.value};
    step.effect = VimReplaceRange{removed, std::string{}, landing, EditBoundary::absorb,
                                  VimLineMarks::shifted};
    return step;
}

// 端で動かない矢印か（行頭の `<Left>`・行の内容の終わりの `<Right>`・#1136。'whichwrap' の `[`
// `]` があれば最初の行の頭と最後の行の内容の終わりだけ・#2213。最初の行の
// `<Up>`・最後の行の `<Down>`・端の `<PageUp>` `<PageDown>`・#1149）。Vim の ins_left ins_right
// ins_up ins_down ins_pageup ins_pagedown はここでビープだけを返し start_arrow を呼ばないので、
// 回数の反復も `.` の記録も始めの位置も変えない（ADR 0049 / ADR 0028 の追補）。縦は論理行
// （Vim の cursor_up / cursor_down の FAIL）で、折り返しの画面行は見ない。
// 判定はこの 1 本で、矢印と PgUp / PgDn の case と始めの位置が共用する。
[[nodiscard]] bool arrow_stays(const VimEditorView &view, const VimKey &key)
{
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    if (special == nullptr)
    {
        return false;
    }
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const LineNumber line = line_of(text, caret);
    switch (*special)
    {
    case VimSpecialKey::arrow_left:
        return caret.value <= text.line_start(line).value &&
               !(vim_wraps(view.whichwrap, VimWrapKey::insert_left) && line.value > 1);
    case VimSpecialKey::arrow_right:
        return caret.value >= text.line_end(line).value &&
               !(vim_wraps(view.whichwrap, VimWrapKey::insert_right) &&
                 line.value < text.line_count());
    case VimSpecialKey::arrow_up:
        return line.value <= 1;
    case VimSpecialKey::arrow_down:
        return line.value >= text.line_count();
    case VimSpecialKey::page_up:
        return page_stays(view, VimScrollDirection::up);
    case VimSpecialKey::page_down:
        return page_stays(view, VimScrollDirection::down);
    case VimSpecialKey::escape:
    case VimSpecialKey::enter:
    case VimSpecialKey::backspace:
    case VimSpecialKey::home:
    case VimSpecialKey::end:
    case VimSpecialKey::control_r:
    case VimSpecialKey::control_d:
    case VimSpecialKey::control_u:
    case VimSpecialKey::control_f:
    case VimSpecialKey::control_b:
    case VimSpecialKey::control_v:
    case VimSpecialKey::control_w:
    case VimSpecialKey::control_a:
    case VimSpecialKey::control_x:
    case VimSpecialKey::control_o:
    case VimSpecialKey::control_e:
    case VimSpecialKey::control_y:
    case VimSpecialKey::delete_key:
    case VimSpecialKey::control_n:
    case VimSpecialKey::control_p:
    case VimSpecialKey::control_t:
        return false;
    }
    std::unreachable();
}

// INSERT の `<Up>` `<Down>`（Vim の ins_up ins_down）。端では何も変えずに INSERT を続け
// （#1149）、ほかは論理行を 1 つ動いて反復を切る（ADR 0028 の決定 3）。
[[nodiscard]] VimStep insert_vertical(const VimState &state, const VimEditorView &view,
                                      VimSpecialKey key, CaretMotion motion)
{
    if (arrow_stays(view, VimKey{key}))
    {
        return VimStep{state, VimNoEffect{}};
    }
    return auto_indent_left_line(state, view,
                                 insert_moved(state, view.text, view.selection.caret, motion));
}

// 回数の鍵の列に key を足す（#1093）。回数の無い INSERT では何もしない。
[[nodiscard]] VimState insert_recorded(const VimState &state, VimKey key)
{
    VimState next = state;
    if (next.insert_repeat.has_value())
    {
        VimInsertRepeat &repeat = next.insert_repeat.value();
        repeat.keys = repeat.keys.appended(key);
    }
    return next;
}

// `<C-g>U` の後の同じ行の中の左右の移動（Vim の start_arrow_with_change の end_change が偽・
// #2128 の段 1）。INSERT を切らないので、回数の反復を残して `<C-g>` `U` と矢印を鍵の列に足し
// （Vim の redo にも同じ 3 つが入る）、undo の単位を切らない移動を返す。`.` の記録は
// insert_recording が kept_move で足す。
[[nodiscard]] VimStep insert_kept_move(const VimState &state, VimSpecialKey arrow, Offset to)
{
    VimState next = insert_recorded(state, VimKey{VimCharacter{detail::control_g_code}});
    next = insert_recorded(next, VimKey{VimCharacter{U'U'}});
    next = insert_recorded(next, VimKey{arrow});
    return VimStep{std::move(next), VimMoveTo{to, VimMoveUndo::kept}};
}

// 左右の矢印の行き先へ動く。`<C-g>U` の後なら INSERT を切らない（insert_kept_move）。
[[nodiscard]] VimStep insert_arrowed(const VimState &state, const VimEditorView &view,
                                     VimSpecialKey arrow, Offset to)
{
    if (detail::arrow_kept(state, view, VimKey{arrow}))
    {
        return insert_kept_move(state, arrow, to);
    }
    return insert_moved_to(state, to);
}

// INSERT の `<Left>`（Vim の ins_left と oneleft・#1136）。'whichwrap' に `[` が無ければ（既定の
// b,s）行頭では止まり、何も変えずに INSERT を続ける（回数もそのまま・ADR 0049 の追補）。`[` が
// あれば行頭から前の行の内容の終わりへ移る（Vim の coladvance(MAXCOL)・#2213）。ほかは Vim の
// 1 文字ぶん戻る（ADR 0053 の追補）。
[[nodiscard]] VimStep insert_left(const VimState &state, const VimEditorView &view)
{
    if (arrow_stays(view, VimKey{VimSpecialKey::arrow_left}))
    {
        return VimStep{state, VimNoEffect{}};
    }
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const LineNumber line = line_of(text, caret);
    const Offset line_start = text.line_start(line);
    if (caret == line_start)
    {
        return insert_moved_to(state, text.line_end(LineNumber{line.value - 1}));
    }
    std::size_t window = arrow_window_bytes;
    for (;;)
    {
        const Offset begin{caret.value - std::min(window, caret.value - line_start.value)};
        const std::string content = text.text_range(begin, caret);
        const Offset start = vim_character_start(content, Offset{content.size()});
        if (start.value > 0 || begin == line_start)
        {
            return insert_arrowed(state, view, VimSpecialKey::arrow_left,
                                  Offset{begin.value + start.value});
        }
        window *= 2;
    }
}

// INSERT の `<Right>`（Vim の ins_right と mb_ptr2len・#1136）。'whichwrap' に `]` が無ければ行の
// 内容の終わり（改行の手前）では止まり、何も変えない。`]` があればそこから次の行の頭へ移る
// （#2213）。ほかは Vim の 1 文字ぶん進む。
[[nodiscard]] VimStep insert_right(const VimState &state, const VimEditorView &view)
{
    if (arrow_stays(view, VimKey{VimSpecialKey::arrow_right}))
    {
        return VimStep{state, VimNoEffect{}};
    }
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const LineNumber line = line_of(text, caret);
    const Offset line_end = text.line_end(line);
    if (caret == line_end)
    {
        return insert_moved_to(state, text.line_start(LineNumber{line.value + 1}));
    }
    return insert_arrowed(state, view, VimSpecialKey::arrow_right,
                          vim_character_after(text, caret, line_end));
}

// 消す鍵（Backspace・Ctrl-w・Ctrl-u）を回数の鍵の列に足す（#1093）。何も消せずに止まった鍵
// （本文の先頭・Vim のビープ）は Vim の redo にも載らないので足さない（`3i<C-u>x` は xxx）。
// 判定は `.` の記録と同じ erased_nothing の 1 本。
[[nodiscard]] VimStep erase_recorded(VimStep step, VimSpecialKey key)
{
    const VimKey pressed{key};
    if (!erased_nothing(pressed, step.effect))
    {
        step.next = insert_recorded(step.next, pressed);
    }
    return step;
}

// 行頭で前の行とつなぐ（`backspace` の eol・#1040）。Backspace も `Ctrl-w` も `Ctrl-u` もここを
// 通り、1 鍵では改行だけを消す。INSERT を始めた行をつないだら、始めの位置はつないだ点へ移る
// （`jI<C-w>x<C-w>` は x だけを消す・oracle で実測）。
[[nodiscard]] VimStep joined_back(const VimState &state, const TextBuffer &text, Offset caret,
                                  LineNumber line)
{
    const LineNumber above{line.value - 1};
    const Offset end = text.line_end(above);
    VimState next = state;
    if (next.insert_start.has_value() && next.insert_start.value().line == line)
    {
        next.insert_start = VimInsertStart{above, end.value - text.line_start(above).value, false};
    }
    return VimStep{std::move(next), VimRemoveRange{OffsetRange{end, caret}}};
}

// INSERT の Backspace。挿入を始めた位置より前も消せる（oracle の backspace=indent,eol,start）。
[[nodiscard]] VimStep insert_erased(const VimState &state, const TextBuffer &text, Offset caret)
{
    if (caret.value == 0)
    {
        return VimStep{state, VimNoEffect{}};
    }
    const LineNumber line = line_of(text, caret);
    if (caret == text.line_start(line))
    {
        return joined_back(state, text, caret, line);
    }
    return VimStep{
        state, VimRemoveRange{OffsetRange{backward_characters(text, caret, single_step), caret}}};
}

// INSERT の `<Del>`（Vim の ins_del・#1325）。行の内容の終わりでは次の行とつなぎ（backspace の
// eol・do_join の insert_space は FALSE なので `gJ` と同じく空白を足さず、次の行の字下げも残す）、
// 最後の行の終わりでは何も消さない（vim_beep で、鍵は redo に載る）。ほかはキャレットの下の Vim の
// 1 文字（del_char → del_chars の utfc_ptr2len・結合文字を含む）を消し、キャレットは動かない。
[[nodiscard]] VimStep insert_deleted_forward(const VimState &state, const TextBuffer &text,
                                             Offset caret)
{
    const LineNumber line = line_of(text, caret);
    const Offset line_end = text.line_end(line);
    if (caret.value < line_end.value)
    {
        return VimStep{
            state, VimRemoveRange{OffsetRange{caret, vim_character_after(text, caret, line_end)}}};
    }
    if (line.value >= text.line_count())
    {
        return VimStep{state, VimNoEffect{}};
    }
    return VimStep{
        state, VimRemoveRange{OffsetRange{line_end, text.line_start(LineNumber{line.value + 1})}}};
}

// `<Del>` は何も消せなくても redo に載る（ins_del の AppendCharToRedobuff）ので、回数の鍵の列にも
// 必ず足す（erase_recorded の「止まった鍵は足さない」を通さない）。
[[nodiscard]] VimStep insert_deleted_recorded(const VimState &state, const TextBuffer &text,
                                              Offset caret)
{
    VimStep step = insert_deleted_forward(state, text, caret);
    step.next = insert_recorded(step.next, VimKey{VimSpecialKey::delete_key});
    return step;
}

// 始めの桁が今の本文で 1 文字の頭か（#1234）。Vim の ins_bs は 1 文字ずつ dec_cursor で戻り、
// 桁が Insstart_orig.col と等しくなった所でだけ止まる。手前を消して打ち直した本文（回数の 2 周目
// の `<C-w>ＡＢ`）では始めの桁が全角の途中に来ることがあり、そこは歩いても踏まないので止まらない。
// 読むのは始めの桁の前後の数バイトだけ（1 行 16 MiB の行・#1040）。
[[nodiscard]] bool erase_lands_on(const TextBuffer &text, Offset floor, Offset caret)
{
    const Offset before{floor.value - 1};
    const Offset after{std::min(caret.value, floor.value + longest_code_point_bytes)};
    const std::string window = text.text_range(before, after);
    const Offset at{1};
    return is_boundary(window, at) && !vim_character_continues(window, at);
}

// `Ctrl-w` `Ctrl-u` が戻れる左端（Vim の ins_bs の mincol と Insstart_orig・#1040）。キャレットが
// 始めの行で始めの桁より右にあり、その桁が文字の頭ならそこ、ほかは行頭（字下げで止まるのは
// autoindent の `Ctrl-u` だけで、呼び手の indent_floor が重ねる・始めの桁が文字の途中なら Vim も
// 行頭まで歩く・#1234）。
[[nodiscard]] Offset erase_floor(const VimState &state, const TextBuffer &text, Offset caret,
                                 LineNumber line)
{
    const Offset line_start = text.line_start(line);
    if (!state.insert_start.has_value())
    {
        return line_start;
    }
    const VimInsertStart start = state.insert_start.value();
    if (start.line != line || start.byte_column == 0 ||
        start.byte_column >= caret.value - line_start.value)
    {
        return line_start;
    }
    const Offset floor{line_start.value + start.byte_column};
    return erase_lands_on(text, floor, caret) ? floor : line_start;
}

// autoindent の `Ctrl-u` の左端（Vim の ins_bs の BACKSPACE_LINE と b_p_ai・#1086）。行の最初の
// 非空白がキャレットより左ならそこでも止まる（始めの位置の止まりと重ねて右の方）。字下げの中か
// 字下げの直後のキャレットは止まらず行頭まで消す（`A<CR>xy<C-u><C-u>` は 2
// 回目で字下げを消す・実測）。
[[nodiscard]] Offset indent_floor(const TextBuffer &text, Offset caret, Offset line_start,
                                  Offset floor)
{
    const Offset first{line_start.value + detail::leading_blank_bytes(text, line_start, caret)};
    return first.value < caret.value && first.value > floor.value ? first : floor;
}

// 仮想桁の索引を持つ本文の `Ctrl-w` の左端（#1258）。floor が行頭に戻ると floor から写すのは行の
// 全体になるので（1 行 16 MiB の行）、キャレットの手前の窓だけを読んで vim_word_erase_begin
// に渡し、
// 窓の頭で止まった（語が窓より長い）か止めた所の手前の文字が窓の頭から始まる（窓の頭は文字の頭
// とは限らない）ときだけ窓を倍にして読み直す。窓が floor に届けば floor から写した答えと同じ。
// 持たない本文は今のまま floor から写す（ADR 0035 の追補）。
[[nodiscard]] Offset indexed_word_erase_begin(const TextBuffer &text, Offset floor, Offset caret)
{
    std::size_t window = erase_window_bytes;
    for (;;)
    {
        const Offset begin{caret.value - std::min(window, caret.value - floor.value)};
        const std::string content = text.text_range(begin, caret);
        const std::size_t index = vim_word_erase_begin(content, 0);
        if (begin == floor || (index > 0 && vim_character_start(content, Offset{index}).value > 0))
        {
            return Offset{begin.value + index};
        }
        window *= 2;
    }
}

// INSERT の `Ctrl-w` と `Ctrl-u`（#1040）。行頭では前の行とつなぎ、ほかは左端まで（`Ctrl-w` は語の
// 境でも）消す。`.` の記録と回数の鍵の列には鍵のまま残り、再生も同じ消し方をする（Vim の redo
// と同じ・#1093）。
[[nodiscard]] VimStep insert_cut(const VimState &state, const VimEditorView &view, bool by_word)
{
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    if (caret.value == 0)
    {
        return VimStep{state, VimNoEffect{}};
    }
    const LineNumber line = line_of(text, caret);
    const Offset line_start = text.line_start(line);
    if (caret == line_start)
    {
        return joined_back(state, text, caret, line);
    }
    Offset floor = erase_floor(state, text, caret, line);
    if (view.autoindent && !by_word)
    {
        floor = indent_floor(text, caret, line_start, floor);
    }
    Offset begin = floor;
    if (by_word && text.has_virtual_columns())
    {
        begin = indexed_word_erase_begin(text, floor, caret);
    }
    else if (by_word)
    {
        // 消しうるのは floor から先だけなので、行頭からは写さない（1 行 16 MiB の行・#1040）。
        const std::string content = text.text_range(floor, caret);
        begin = Offset{floor.value + vim_word_erase_begin(content, 0)};
    }
    return VimStep{state, VimRemoveRange{OffsetRange{begin, caret}}};
}

// 鍵 1 つが打った本文（#1093）。文字はその文字、改行の鍵は改行で、ほかの鍵は本文にならない。
// 鍵の種類が増えたら std::visit がここで落ちる（CPP-002）。
[[nodiscard]] std::optional<std::string> typed_piece(VimCharacter key)
{
    std::string text;
    append_utf8(text, key.code);
    return text;
}

[[nodiscard]] std::optional<std::string> typed_piece(VimSpecialKey key)
{
    if (key == VimSpecialKey::enter)
    {
        return std::string{"\n"};
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<std::string> typed_piece(const VimSearchPattern &)
{
    return std::nullopt;
}

// 鍵の列が打った本文だけ（文字と改行）なら、その本文（#1093）。消す鍵を含む列は前の周の本文
// まで消すので、流し直さないと決まらない（空を返す）。
[[nodiscard]] std::optional<std::string> typed_text(const std::vector<VimKey> &keys)
{
    std::string text;
    for (const VimKey &key : keys)
    {
        auto piece = std::visit([](const auto &value) { return typed_piece(value); }, key);
        if (!piece.has_value())
        {
            return std::nullopt;
        }
        text += piece.value();
    }
    return text;
}

// 流し直す 1 鍵（#1093）。打った鍵と同じ関数を通る。鍵の種類が増えたら std::visit がここで
// 落ちる（CPP-002）。
[[nodiscard]] VimStep replayed_key(const VimState &state, const VimEditorView &view,
                                   VimCharacter key)
{
    // 列に待ちを開く鍵が載るのは `<C-g>U` の後の左右の移動だけ（insert_kept_move・#2128 の段 1）。
    // 待ちの後の `U` は打った鍵と同じ insert_control_g_step を通す。
    if (state.input_wait.has_value() &&
        std::holds_alternative<VimPrefix>(state.input_wait.value()) &&
        std::get<VimPrefix>(state.input_wait.value()) == VimPrefix::insert_control_g)
    {
        return detail::insert_control_g_step(state, view, VimKey{key});
    }
    return insert_character(state, view, key);
}

[[nodiscard]] VimStep replayed_key(const VimState &state, const VimEditorView &view,
                                   VimSpecialKey key)
{
    return insert_special(state, view, key);
}

// 検索の型は INSERT の鍵の列に載らない（INSERT で受けても何もしない・searched_key と同じ）。
[[nodiscard]] VimStep replayed_key(const VimState &state, const VimEditorView &,
                                   const VimSearchPattern &)
{
    return VimStep{state, VimNoEffect{}};
}

// 流し直した 1 鍵の効果を本文の写しへ写す（#1093）。列の鍵の効果は挿入・改行・範囲の削除の
// どれか（何も消せない鍵は列に載らない）で、controller と同じに改行は文書の形で入れる。
[[nodiscard]] std::pair<TextBuffer, Offset> replayed_effect(const TextBuffer &text, Offset caret,
                                                            const VimEffect &effect)
{
    if (const auto *const typed = std::get_if<VimInsertString>(&effect))
    {
        return {text.insert(caret, typed->utf8), Offset{caret.value + typed->utf8.size()}};
    }
    if (std::holds_alternative<VimNewLine>(effect))
    {
        const std::string_view newline = newline_of(text.line_ending());
        return {text.insert(caret, newline), Offset{caret.value + newline.size()}};
    }
    if (const auto *const removed = std::get_if<VimRemoveRange>(&effect))
    {
        return {text.erase(removed->range.begin, removed->range.end), removed->range.begin};
    }
    // autoindent の改行（#1086）。本文の改行は文書の形で入れ、キャレットも文書の改行で数え直す。
    if (const auto *const replaced = std::get_if<VimReplaceRange>(&effect))
    {
        const std::string_view newline = newline_of(text.line_ending());
        std::string body;
        for (const char unit : replaced->utf8)
        {
            body += unit == '\n' ? newline : std::string_view{&unit, 1};
        }
        return {text.replaced(replaced->range.begin, replaced->range.end, body),
                document_caret_after(replaced->range.begin, replaced->utf8, replaced->caret,
                                     text.line_ending())};
    }
    // `<C-g>U` の後の左右の移動（#2128 の段 1）。本文は変えずにキャレットだけ動く。
    if (const auto *const moved = std::get_if<VimMoveTo>(&effect))
    {
        return {text, moved->caret};
    }
    return {text, caret};
}

// 流し直した 1 鍵の後の、元の本文の尾（手を付けていない後ろの部分）が始まる写しの上の位置
// （#2128 の段 1）。挿入は尾より手前なら尾を送り、尾の中なら挿した所から後ろを尾にする。削除と
// 置き換えは、消す範囲が尾に掛かれば消した頭から後ろを尾にする。移動は尾を変えない。`<C-g>U` の
// 左右の移動が無い列では、尾は流し直しのキャレットと同じ所に来る。sizes は効果の前と後の本文の
// バイト数。
using ByteSizes = std::pair<std::size_t, std::size_t>;
[[nodiscard]] Offset untouched_tail(const VimEffect &effect, Offset caret, ByteSizes sizes,
                                    Offset tail)
{
    const auto [before, after] = sizes;
    const std::size_t grown = after - std::min(after, before);
    const std::size_t shrunk = before - std::min(after, before);
    OffsetRange cut{caret, caret};
    if (const auto *const removed = std::get_if<VimRemoveRange>(&effect))
    {
        cut = removed->range;
    }
    else if (const auto *const replaced = std::get_if<VimReplaceRange>(&effect))
    {
        cut = replaced->range;
    }
    else if (!std::holds_alternative<VimInsertString>(effect) &&
             !std::holds_alternative<VimNewLine>(effect))
    {
        return tail;
    }
    const std::size_t erased = cut.end.value - cut.begin.value;
    const Offset kept = cut.end.value > tail.value ? cut.begin : Offset{tail.value - erased};
    return Offset{kept.value + erased + grown - shrunk};
}

// [begin, end) の本文を LF の改行で写す（#1093）。効果の本文は LF で数え、controller が文書の
// 改行へ直す（CRLF の文書でも行の中身だけを写す）。
[[nodiscard]] std::string lf_text(const TextBuffer &text, Offset begin, Offset end)
{
    const LineNumber last = line_of(text, end);
    std::string body;
    for (LineNumber line = line_of(text, begin);; line = LineNumber{line.value + 1})
    {
        const Offset from{std::max(begin.value, text.line_start(line).value)};
        if (line == last)
        {
            body += text.text_range(from, end);
            return body;
        }
        body += text.text_range(from, text.line_end(line));
        body.push_back('\n');
    }
}

// 鍵 1 つを種類ごとの replayed_key へ写す（#1093）。
[[nodiscard]] VimStep replayed_key(const VimState &state, const VimEditorView &view,
                                   const VimKey &key)
{
    return std::visit([&](const auto &value) { return replayed_key(state, view, value); }, key);
}

// 流し直した 1 鍵の後の消した手前の端（#1093）。autoindent の改行はキャレットの手前の空白も切る
// ので、その置き換えの頭も数える（#1086）。
[[nodiscard]] Offset touched_low(const VimEffect &effect, Offset caret, Offset low)
{
    const auto *const cut = std::get_if<VimReplaceRange>(&effect);
    const Offset touched =
        cut == nullptr ? caret : Offset{std::min(caret.value, cut->range.begin.value)};
    return Offset{std::min(low.value, touched.value)};
}

// 鍵の列を残りの周だけ本文の写しへ流し直した本文・キャレット・消した手前の端・元の本文の尾の
// 始まり（untouched_tail）と、最後の周の後に字下げを写した印が残ったか（#1093・#1086）。周の
// 終わりに本文が文書の上限（view.document_limit）を超えたら、残りの周を流さずに
// too_large（#1341）。 写しの本文は文書の改行の形で入るので、CRLF の改行も 2
// バイトに数える。`<C-g>U` の印は打った鍵と 同じく 1 鍵で消える（arrow_keep_settled・#2128 の段
// 1）。
using ReplayedRounds = std::tuple<TextBuffer, Offset, Offset, Offset, bool>;
[[nodiscard]] std::expected<ReplayedRounds, VimRepeatFailure>
replayed_rounds(const VimState &state, const VimEditorView &view, std::size_t remaining,
                const std::vector<VimKey> &keys)
{
    VimState replaying = state;
    replaying.insert_repeat = std::nullopt;
    replaying.arrow_keeps_insert = false;
    TextBuffer text = view.text;
    Offset caret = view.selection.caret;
    Offset low = caret;
    Offset tail = caret;
    for (std::size_t round = 0; round < remaining; ++round)
    {
        for (const VimKey &key : keys)
        {
            const Selection here = collapsed_at(caret);
            VimEditorView replay_view{text, here, view.viewport};
            replay_view.document_limit = view.document_limit;
            replay_view.file_name = view.file_name;
            replay_view.autoindent = view.autoindent;
            replay_view.indent = view.indent;
            // whichwrap は写さない: 行をまたぐ矢印で入力の記録が切れるので、繰り返す鍵の
            // `<Left>` `<Right>` は `<C-g>U` の後の同じ行の中の移動だけ（fixture
            // `ww-insert-count-with-left-*`・#2213 のレビュー n2）。
            VimStep keyed = detail::arrow_keep_settled(
                replaying, detail::auto_indent_noted(
                               replaying, text, replayed_key(replaying, replay_view, key), key));
            replaying = std::move(keyed.next);
            auto replayed = replayed_effect(text, caret, keyed.effect);
            tail = untouched_tail(keyed.effect, caret,
                                  ByteSizes{text.size_bytes(), replayed.first.size_bytes()}, tail);
            text = std::move(replayed.first);
            caret = replayed.second;
            low = touched_low(keyed.effect, caret, low);
        }
        if (text.size_bytes() > view.document_limit)
        {
            return std::unexpected(VimRepeatFailure::too_large);
        }
    }
    return ReplayedRounds{std::move(text), caret, low, tail, replaying.auto_indented};
}

// 流し直しの最後の周が字下げを写した行で終わったら、Esc と同じにその字下げを消す（#1086・
// `3o<Esc>` の最後の行も空・実測）。消すのはキャレットが行末で、消す範囲がキャレットで終わる
// ときだけ（尾を変えない）。欲しい列は消す前の桁。
using TrimmedReplay = std::tuple<TextBuffer, Offset, Offset, Offset>;
[[nodiscard]] TrimmedReplay replay_trimmed(ReplayedRounds rounds, VimStep &step)
{
    auto &[text, caret, low, tail, indented] = rounds;
    if (indented)
    {
        const auto [removed, cursor] = auto_indent_trim(text, caret);
        if (!is_empty(removed) && removed.end == caret)
        {
            step.next = trimmed_wanted(std::move(step.next), text, caret);
            TextBuffer trimmed = text.erase(removed.begin, removed.end);
            tail = untouched_tail(VimRemoveRange{removed}, caret,
                                  ByteSizes{text.size_bytes(), trimmed.size_bytes()}, tail);
            text = std::move(trimmed);
            caret = removed.begin;
            low = Offset{std::min(low.value, caret.value)};
        }
    }
    return TrimmedReplay{std::move(text), caret, low, tail};
}

// 回数の残りの周で鍵の列を流し直す（#1093・Vim の start_redo_ins）。2 周目からの消す鍵は前の周
// が入れた本文も、行頭なら前の行との改行（backspace の eol）も消すので、本文の写しの上で 1 鍵
// ずつ打った鍵と同じ insert_character / insert_special を通す。始めの位置（insert_start）は周を
// またいで持ち越す（Vim の Insstart_orig も同じ INSERT のまま）。効果は、消した手前の端から Esc
// のキャレットまでを流し直した本文に置き換える 1 つで、undo は INSERT の 1 単位に吸収する。
[[nodiscard]] VimStep replayed_insert(const VimEditorView &view, VimStep step,
                                      const TrimmedReplay &replayed)
{
    const Offset escaped = view.selection.caret;
    const auto &[text, caret, low, tail] = replayed;
    // 尾は手を付けていない元の本文の後ろで、`<Del>` が前方を消した周の分だけ元の本文の Esc の
    // 位置より先まで食う（#1325）。置き換えの終わりは尾の長さから決める。`<C-g>U` の左右の移動が
    // 無ければ尾は流し直しのキャレットと同じ所（#2128 の段 1）。
    const Offset consumed{view.text.size_bytes() - (text.size_bytes() - tail.value)};
    // 流し直しが手前も前方も消さず何も残さず、キャレットも動かなければ、本文は Esc の前のまま
    // （`2o<C-w>`）。
    if (low == escaped && caret == escaped && tail == escaped && consumed == escaped)
    {
        return step;
    }
    // Esc は 1 文字左へ戻る。流し直しが何も残さずに止まった所では、戻り先の文字が消した手前の端
    // より前にあるので、置き換えの範囲をその文字の頭から取る（本文は前と同じ文字）。
    const std::size_t retreat = caret.value - backward_characters(text, caret, single_step).value;
    const Offset begin{std::min(low.value, caret.value - retreat)};
    std::string body = lf_text(text, begin, tail);
    const std::size_t to_caret = caret == tail ? body.size() : lf_text(text, begin, caret).size();
    const Offset rest{begin.value + to_caret - retreat};
    step.insert_left = retreat;
    step.effect = VimReplaceRange{OffsetRange{begin, consumed}, std::move(body), rest,
                                  EditBoundary::absorb, VimLineMarks::shifted};
    return step;
}

// 打った本文を周ごとに数え直すか（本文の続きでは作れないか）。autoindent と smartindent の改行は
// 周ごとに字下げを数え直し（#1086・#2194）、空白になる `<Tab>` は周ごとに桁から数え直す（#1991 の
// 段 B）。
[[nodiscard]] bool recounted_per_round(const VimEditorView &view, std::string_view typed) noexcept
{
    const bool soft_tab = view.indent.expand_tab || vim_soft_tab_columns(view.indent) != 0;
    return (detail::opens_indented(view) && typed.contains('\n')) ||
           (soft_tab && typed.contains('\t'));
}

[[nodiscard]] VimStep plain_left_insert(const VimState &state, const VimEditorView &view)
{
    const Offset caret = view.selection.caret;
    const Offset back = backward_characters(view.text, caret, single_step);
    VimStep step{vim_resting_from(state, state.unnamed_register), VimMoveTo{back}};
    // `'^` は 1 つ左へ戻る前のキャレット（Vim の b_last_insert・#1039）。
    step.insert_left = caret.value - back.value;
    if (!state.insert_repeat.has_value())
    {
        return auto_indent_escaped(state, view, std::move(step));
    }
    const VimInsertRepeat &repeat = state.insert_repeat.value();
    const std::vector<VimKey> keys = repeat.keys.owned_keys();
    if (keys.empty())
    {
        return auto_indent_escaped(state, view, std::move(step));
    }
    auto typed = typed_text(keys);
    if (!typed.has_value() || recounted_per_round(view, typed.value()))
    {
        auto replayed = replayed_rounds(state, view, repeat.remaining, keys);
        if (!replayed.has_value())
        {
            return failed(std::move(step), replayed.error());
        }
        const auto rounds = replay_trimmed(std::move(replayed).value(), step);
        return replayed_insert(view, std::move(step), rounds);
    }
    // 打った本文だけの列は、流し直しても本文を残りの回数だけ続けたものと同じなので 1 回で作る。
    auto result = repeated(typed.value(), repeat.remaining, view.text, view.document_limit);
    if (!result.has_value())
    {
        // 残りの周の本文が文書の上限を超える（`999999999ix<Esc>` の 1 GB 超）。1 周目の本文は
        // 残し、残りは確保せずに断る（#1341）。
        return failed(std::move(step), result.error());
    }
    std::string body = std::move(result).value();
    const std::size_t retreat = body.back() == '\n' ? 0 : last_code_point_size(body);
    const Offset rest{caret.value + body.size() - retreat};
    step.insert_left = retreat;
    step.effect = VimInsertAt{caret, std::move(body), rest, EditBoundary::absorb};
    return step;
}

// 置き換えた後の 1 行目は、頭の本文・置き換えの本文の最後の行・続きの本文の 3 つをつないだもの
// （#1107）。頭と続きは Esc の前の本文の範囲で、続きは置き換えの終わりから行末まで。
using SplicedLine = std::tuple<OffsetRange, std::string_view, OffsetRange>;

// 流し直しの置き換えの後の 1 行目（#1093・#1107）。Vim の op_insert は回数の周を終えたカーソルが
// 1 行目に無ければ写さない。流し直しのキャレットは置き換えの本文の最後の行にあるので、前の行と
// つないでから改行で 1 行目の番号へ戻った列（`<BS><CR>`）も、その行が 1 行目なら写す（実測
// `j0<C-v>j2Iz<C-u><C-u><CR>y`）。置き換えが 1 行目の行末を越えるときも写さない（空）。
[[nodiscard]] std::optional<SplicedLine> replaced_first_line(const VimBlockInsert &insert,
                                                             const TextBuffer &text,
                                                             const VimReplaceRange &replaced)
{
    const Offset start = text.line_start(insert.first);
    const Offset end = text.line_end(insert.first);
    const std::string_view utf8 = replaced.utf8;
    const auto newlines = static_cast<std::size_t>(std::ranges::count(utf8, '\n'));
    if (replaced.range.end.value < start.value || end.value < replaced.range.end.value ||
        line_of(text, replaced.range.begin).value + newlines != insert.first.value)
    {
        return std::nullopt;
    }
    const std::size_t last = utf8.rfind('\n');
    if (last == std::string_view::npos)
    {
        return SplicedLine{OffsetRange{start, replaced.range.begin}, utf8,
                           OffsetRange{replaced.range.end, end}};
    }
    return SplicedLine{OffsetRange{start, start}, utf8.substr(last + 1),
                       OffsetRange{replaced.range.end, end}};
}

// つないだ行の [from, from + length) だけを読む（#1107）。頭と続きは本文から要るぶんだけ写し、
// 巨大な 1 行目でも行の全体を写さない（写す長さは伸びたぶんに比例する）。
[[nodiscard]] std::string spliced_slice(const TextBuffer &text, const SplicedLine &line,
                                        std::size_t from, std::size_t length)
{
    const auto &[head, middle, tail] = line;
    std::string slice;
    std::size_t skip = from;
    const auto take = [&](std::size_t size)
    {
        const std::size_t skipped = std::min(skip, size);
        skip -= skipped;
        return std::pair{skipped, std::min(length - slice.size(), size - skipped)};
    };
    const auto read = [&](OffsetRange part)
    {
        const auto [skipped, taken] = take(part.end.value - part.begin.value);
        const Offset begin{part.begin.value + skipped};
        slice += text.text_range(begin, Offset{begin.value + taken});
    };
    read(head);
    const auto [skipped, taken] = take(middle.size());
    slice += middle.substr(skipped, taken);
    read(tail);
    return slice;
}

// 矩形の 1 行目が INSERT の前より伸びたぶん（ほかの行へ写す本文）と、回数の繰り返しの 1 行目の
// 編集（#1042・#1093）。回数の繰り返しは本文の後ろへ足す VimInsertAt か、消す鍵を含む流し直しの
// VimReplaceRange で、流し直しは置き換えた後の 1 行目から伸びたぶんを読む（Vim の op_insert も
// 回数の周を終えた 1 行目を写す）。伸びていない 1 行目は写さない（空）。長さは本文を写さずに
// 数え、写すのは伸びたぶんだけ（#1107）。
[[nodiscard]] std::optional<std::pair<std::string, std::vector<VimBlockEdit>>>
first_line_growth(const VimBlockInsert &insert, const TextBuffer &text, const VimEffect &effect)
{
    const Offset start = text.line_start(insert.first);
    const Offset end = text.line_end(insert.first);
    SplicedLine line{OffsetRange{start, end}, std::string_view{}, OffsetRange{end, end}};
    std::vector<VimBlockEdit> edits;
    std::string tail;
    if (const auto *replaced = std::get_if<VimReplaceRange>(&effect))
    {
        auto spliced = replaced_first_line(insert, text, *replaced);
        if (!spliced.has_value())
        {
            return std::nullopt;
        }
        line = spliced.value();
        edits.push_back(VimBlockEdit{replaced->range, replaced->utf8});
    }
    const auto &[head, middle, rest] = line;
    const std::size_t length =
        (head.end.value - head.begin.value) + middle.size() + (rest.end.value - rest.begin.value);
    // 読み始めが入る前の 1 行目の外なら（行の外を読む）写さない（#1687）。
    if (length <= insert.line_bytes || insert.at_byte > insert.line_bytes)
    {
        return std::nullopt;
    }
    if (const auto *repeat = std::get_if<VimInsertAt>(&effect))
    {
        edits.push_back(VimBlockEdit{OffsetRange{repeat->at, repeat->at}, repeat->utf8});
        tail = repeat->utf8;
    }
    std::string body = spliced_slice(text, line, insert.at_byte, length - insert.line_bytes);
    body += tail;
    return std::pair{std::move(body), std::move(edits)};
}

// `A` の 1 行目で右の端が切った 1 バイトの文字（入口で覚えた `carried`・#1189）。写す本文の頭に
// 付ける。読むのは 1 行目の行頭から `at_byte` の手前の 1 バイトだけで、行を写さない。切って
// いなければ空。
[[nodiscard]] std::string block_carried_text(const TextBuffer &text, const VimBlockInsert &insert)
{
    if (insert.carried == 0)
    {
        return {};
    }
    const Offset at{text.line_start(insert.first).value + insert.at_byte};
    return text.text_range(Offset{at.value - insert.carried}, at);
}

// 1 行目の編集の後ろへ、残りの行に写す編集を足す。写す本文が空（`I` の打った本文が左の桁に
// 届かない・#1196）ならほかの行は変えない。
[[nodiscard]] std::vector<VimBlockEdit> copied_line_edits(const TextBuffer &text,
                                                          const VimBlockInsert &insert,
                                                          std::string_view body,
                                                          std::vector<VimBlockEdit> edits)
{
    if (body.empty())
    {
        return edits;
    }
    const std::size_t last = std::min(insert.first.value + insert.lines, text.line_count() + 1);
    for (std::size_t index = single_step; insert.first.value + index < last; ++index)
    {
        auto edit = block_insert_edit(text, LineNumber{insert.first.value + index}, insert, body);
        if (edit.has_value())
        {
            edits.push_back(std::move(edit).value());
        }
    }
    return edits;
}

// 写す本文を矩形の行へ写した後も文書が上限に収まるか（PR #1348 の再レビュー M1）。1 行に足すのは
// 写す本文と多くとも max(桁, tabstop) の空白（`A` が届かない行の手前の埋めと、桁の途中で割る
// Tab）で、1 行目の回数の繰り返しも写す本文より長くないので、行の数（1 行目を含む）を掛けて比べる。
[[nodiscard]] bool block_copy_fits(const TextBuffer &text, const VimBlockInsert &insert,
                                   std::string_view body, std::size_t limit) noexcept
{
    const std::size_t last = std::min(insert.first.value + insert.lines, text.line_count() + 1);
    const std::size_t piece = detail::written_bytes(body, text) +
                              std::max(insert.column.value, text.tab_stop().columns());
    return detail::fits_repeated(piece, last - insert.first.value, detail::count_room(text, limit));
}

// 写すのが上限を超えたときの Esc（#1341）。1 行目は 1 周目の本文だけを残して 1 文字左へ戻り
// （plain_left_insert が断ったときと同じ）、断った印を添える。
[[nodiscard]] VimStep first_round_only(const VimEditorView &view, VimStep step)
{
    const Offset caret = view.selection.caret;
    const Offset back = backward_characters(view.text, caret, single_step);
    step.effect = VimMoveTo{back};
    step.insert_left = caret.value - back.value;
    return failed(std::move(step), VimRepeatFailure::too_large);
}

// 矩形の INSERT の Esc（ADR 0035 の追補 #1042）。1 行目が入る前より伸びたぶんを打った本文として
// 読み（回数の繰り返しもその後ろに足す）、残りの行の同じ桁へ写して 1 行目の INSERT と 1 つの undo
// 単位にする。何も打たなかったら写さない。`I` `A` は Esc の行が 1 行目でなければ（改行を打った）
// 写さず（固定 Vim の op_insert）、`c` `C` は行を問わず今の行番号の行へ写す（op_change・どちらも
// 実測）。キャレットは `I` `A` なら矩形の左上（Esc の位置が手前ならそこ）、`c` `C` なら Esc
// のふつうの位置で、`'^` は打ち終えた 所のまま。
[[nodiscard]] std::optional<VimStep> block_copied(const VimBlockInsert &insert,
                                                  const VimEditorView &view, VimStep step)
{
    const TextBuffer &text = view.text;
    const bool left_first_line = line_of(text, view.selection.caret) != insert.first;
    if (insert.caret.has_value() && left_first_line)
    {
        return step;
    }
    auto growth = first_line_growth(insert, text, step.effect);
    if (!growth.has_value())
    {
        return step;
    }
    std::string body = block_carried_text(text, insert);
    body += growth.value().first;
    body = block_copied_body(insert, std::move(body), text.tab_stop());
    // 写す本文が字の途中で始まるか切れるなら写さない（Nib は不正な UTF-8 を作らない・#1687）。
    if (leading_continuations(body) != 0 || whole_code_points(body) != body.size())
    {
        return step;
    }
    if (!block_copy_fits(text, insert, body, view.document_limit))
    {
        return std::nullopt;
    }
    std::vector<VimBlockEdit> edits = std::move(growth.value().second);
    Offset resting = view.selection.caret;
    // ここへ来る繰り返しの本文は改行を含まない（改行を含む `I` `A` は上の問いで返り、VISUAL の `c`
    // `C` は回数を流し直さない）ので、LF で数えたキャレットのまま文書の位置になる（#1173・契約
    // verify_vim_block_count_insert_at_line_endings）。
    if (const auto *repeat = std::get_if<VimInsertAt>(&step.effect))
    {
        resting = repeat->caret;
    }
    if (const auto *replaced = std::get_if<VimReplaceRange>(&step.effect))
    {
        // 置き換えのキャレットは LF で数えるので、文書の位置の insert.caret と比べる前に直す
        // （前の行とつないでから改行で 1 行目へ戻った流し直し・CRLF・#1107）。
        resting = document_caret_after(replaced->range.begin, replaced->utf8, replaced->caret,
                                       text.line_ending());
    }
    if (const auto *moved = std::get_if<VimMoveTo>(&step.effect))
    {
        resting = moved->caret;
    }
    edits = copied_line_edits(text, insert, body, std::move(edits));
    // `I` `A` は矩形の左上へ戻る。打つ間に左上より前へ動いて打ったなら Esc の位置のまま（実測
    // `<Home>`）。
    const Offset caret{std::min(insert.caret.value_or(resting).value, resting.value)};
    const std::size_t inserted_end = resting.value + step.insert_left.value_or(0);
    step.insert_left = inserted_end > caret.value ? inserted_end - caret.value : 0;
    step.effect = VimInsertBlock{std::move(edits), caret, EditBoundary::absorb};
    return step;
}

[[nodiscard]] VimStep left_insert(const VimState &state, const VimEditorView &view)
{
    VimStep step = plain_left_insert(state, view);
    if (!state.block_insert.has_value())
    {
        return step;
    }
    const VimBlockInsert &insert = state.block_insert.value();
    if (auto copied = block_copied(insert, view, step))
    {
        return std::move(copied).value();
    }
    // 回数ぶんの本文を全部の行へ写すと上限を超える（`<C-v>G600000Ix<Esc>`）。1 周目だけを写し
    // 直し、それも超えれば写さない（#1341）。
    VimStep first = first_round_only(view, std::move(step));
    return block_copied(insert, view, first).value_or(first);
}

[[nodiscard]] VimStep insert_page_moved(const VimState &state, const VimEditorView &view,
                                        VimScrollDirection direction)
{
    const auto action = direction == VimScrollDirection::down ? VimAction::scroll_page_down
                                                              : VimAction::scroll_page_up;
    if (auto request = requested_viewport(state, view, action))
    {
        return std::move(request).value();
    }
    // 端で送れない PgUp / PgDn は何も変えずに INSERT を続け（反復も `.` の記録も切らない・#1149）、
    // 失敗の印を添える（#1246）。Vim の ins_pageup / ins_pagedown の呼ぶ onepage は FAIL の周で
    // beep_flush するので、`:normal!` と再生の残りの鍵を捨てる（NORMAL の #1228 と同じ条件）。
    // 端の `<Up>` `<Down>` は ins_up / ins_down の vim_beep だけで、残りを捨てない。
    const VimSpecialKey key =
        direction == VimScrollDirection::down ? VimSpecialKey::page_down : VimSpecialKey::page_up;
    if (arrow_stays(view, VimKey{key}))
    {
        return failed(VimStep{state, VimNoEffect{}}, VimRepeatFailure::not_moved);
    }
    VimState next = state;
    next.insert_repeat = std::nullopt;
    // 格子の画面行の単位は NORMAL と同じ解決を通す（ADR 0144 の決定 5）。論理行の道は今日のまま。
    if (view.layout.enabled && view.layout.unit == VimScrollUnit::row)
    {
        const auto displayed = display_view(next, view, action);
        if (!displayed)
        {
            return requested_layout(state, displayed.error());
        }
        return page_step(next, displayed.value(), direction);
    }
    return page_step(next, view, direction);
}
// autoindent と smartindent の INSERT の改行（`<CR>` と `<NL>`・Vim の ins_eol → open_line・#1086・
// #2194）。新しい行の字下げはキャレットの手前の本文から opened_indent
// が決め、キャレットの後ろの空白と Tab は捨てる（OPENLINE の
// skipwhite）。字下げを写した印のまま打った改行は、手前の行の終わりの 空白も切る（trunc_line と
// truncate_spaces・`A<CR><CR>` の 2 行目は空・実測）。印を立てる（did_ai）。
[[nodiscard]] VimStep auto_indented_newline(const VimState &state, const VimEditorView &view,
                                            VimKey key)
{
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const LineNumber line = line_of(text, caret);
    const Offset start = text.line_start(line);
    auto [indent, marks] = detail::opened_indent(state, view, true, true);
    const std::size_t trimmed = state.auto_indented ? trailing_blank_bytes(text, start, caret) : 0;
    const std::size_t skipped = detail::leading_blank_bytes(text, caret, text.line_end(line));
    const Offset begin{caret.value - trimmed};
    std::string body = "\n" + indent;
    const Offset rest{begin.value + body.size()};
    VimState next = insert_recorded(state, std::move(key));
    next.auto_indented = true;
    next.indent_marks = marks;
    return VimStep{std::move(next),
                   VimReplaceRange{OffsetRange{begin, Offset{caret.value + skipped}},
                                   std::move(body), rest, EditBoundary::absorb,
                                   VimLineMarks::shifted}};
}

// `Ctrl-t` `Ctrl-d`（#2194・Vim の ins_shift）。字下げが変わらなくても redo と回数の鍵の列に載る
// （ins_shift の AppendCharToRedobuff）。
[[nodiscard]] VimStep shift_recorded(const VimState &state, const VimEditorView &view,
                                     VimSpecialKey key)
{
    VimStep step = detail::insert_shifted(state, view, key);
    step.next = insert_recorded(step.next, VimKey{key});
    return step;
}
} // namespace

namespace detail
{
std::size_t leading_blank_bytes(const TextBuffer &text, Offset from, Offset limit)
{
    std::size_t count = 0;
    std::size_t window = blank_window_bytes;
    while (from.value + count < limit.value)
    {
        const Offset begin{from.value + count};
        const Offset end{std::min(limit.value, begin.value + window)};
        const std::string piece = text.text_range(begin, end);
        const auto first = std::ranges::find_if_not(piece, is_indent_blank);
        if (first != piece.end())
        {
            return count + static_cast<std::size_t>(first - piece.begin());
        }
        count += piece.size();
        window *= 2;
    }
    return count;
}

[[nodiscard]] VimStep insert_special(const VimState &state, const VimEditorView &view,
                                     VimSpecialKey key)
{
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    switch (key)
    {
    case VimSpecialKey::escape:
        return left_insert(state, view);
    case VimSpecialKey::enter:
        return detail::opens_indented(view)
                   ? auto_indented_newline(state, view, VimKey{key})
                   : VimStep{insert_recorded(state, VimKey{key}), VimNewLine{}};
    case VimSpecialKey::backspace:
        return erase_recorded(
            detail::soft_tab_erased(state, view).value_or(insert_erased(state, text, caret)), key);
    case VimSpecialKey::arrow_left:
        return insert_left(state, view);
    case VimSpecialKey::arrow_right:
        return insert_right(state, view);
    case VimSpecialKey::arrow_up:
        return insert_vertical(state, view, key, CaretMotion::previous_line);
    case VimSpecialKey::arrow_down:
        return insert_vertical(state, view, key, CaretMotion::next_line);
    case VimSpecialKey::home:
        return insert_moved(state, text, caret, CaretMotion::line_start);
    case VimSpecialKey::end:
        return insert_moved(state, text, caret, CaretMotion::line_end);
    case VimSpecialKey::control_w:
        return erase_recorded(insert_cut(state, view, true), key);
    case VimSpecialKey::control_u:
        return erase_recorded(insert_cut(state, view, false), key);
    case VimSpecialKey::delete_key:
        return insert_deleted_recorded(state, text, caret);
    case VimSpecialKey::control_r:
        return started_prefix(state, VimPrefix::insert_register);
    case VimSpecialKey::control_t:
    case VimSpecialKey::control_d:
        return shift_recorded(state, view, key);
    case VimSpecialKey::control_f:
    case VimSpecialKey::control_b:
    // INSERT の Ctrl+V は窓が OS の貼付のまま扱うのでここへ来ない（ADR 0035 の決定 9）。
    case VimSpecialKey::control_v:
    // INSERT の Ctrl-a（直前の挿入）と Ctrl-x（補完のモード）は未対応で、何もしない（ADR 0015 の
    // 決定 14）。窓は INSERT では写さない。
    case VimSpecialKey::control_a:
    case VimSpecialKey::control_x:
        return VimStep{state, VimNoEffect{}};
    // 補完の鍵（#1845）。`Ctrl-e` `Ctrl-y` は補完が閉じていれば今までどおり何もしない。
    case VimSpecialKey::control_n:
    case VimSpecialKey::control_p:
    case VimSpecialKey::control_e:
    case VimSpecialKey::control_y:
        return detail::completion_keyed(state, view, key);
    case VimSpecialKey::control_o:
        return insert_paused(state, view);
    case VimSpecialKey::page_up:
        return insert_page_moved(state, view, VimScrollDirection::up);
    case VimSpecialKey::page_down:
        return insert_page_moved(state, view, VimScrollDirection::down);
    }
    std::unreachable();
}

[[nodiscard]] VimStep insert_character(const VimState &state, const VimEditorView &view,
                                       VimCharacter key)
{
    if (key.code == line_feed)
    {
        return detail::opens_indented(view)
                   ? auto_indented_newline(state, view, VimKey{key})
                   : VimStep{insert_recorded(state, VimKey{key}), VimNewLine{}};
    }
    // 'expandtab' か 'softtabstop' の `<Tab>`（#1991 の段 B・Vim の ins_tab）。
    if (key.code == U'\t')
    {
        auto soft = detail::soft_tab_inserted(state, view);
        if (soft.has_value())
        {
            soft.value().next = insert_recorded(soft.value().next, VimKey{key});
            return std::move(soft).value();
        }
    }
    // `Ctrl-g` は次の鍵を待つ前置き（Vim の ins_ctrl_g・#2193 の段 2）。本文に BEL を入れない。
    if (key.code == control_g_code)
    {
        return started_prefix(state, VimPrefix::insert_control_g);
    }
    // 'smartindent' の `{` `}` `#`（#2194・Vim の ins_try_si）。
    auto smart = detail::smart_indented_character(state, view, key);
    if (smart.has_value())
    {
        smart.value().next = insert_recorded(smart.value().next, VimKey{key});
        return std::move(smart).value();
    }
    std::string utf8;
    append_utf8(utf8, key.code);
    return VimStep{insert_recorded(state, VimKey{key}), VimInsertString{std::move(utf8)}};
}

namespace
{
// `Ctrl-r` の本文の 1 切れ（vim_register_typed_pieces）の効果と、通った後の状態。Tab は
// soft_tab_inserted を通る（畳みは挿入の始めの桁を下げる・打った `<Tab>` と同じ・fixture
// soft-tab-register-fold-then-ctrl-u）。文書の上限で断った Tab は値なし。
[[nodiscard]] std::optional<VimStep>
register_piece(const VimState &state, const VimEditorView &typing, std::string_view piece)
{
    if (piece == "\n")
    {
        return VimStep{state, VimNewLine{}};
    }
    if (piece != "\t")
    {
        return VimStep{state, VimInsertString{std::string(piece)}};
    }
    VimStep soft = detail::soft_tab_inserted(state, typing)
                       .value_or(VimStep{state, VimInsertString{std::string(piece)}});
    if (std::holds_alternative<VimNoEffect>(soft.effect))
    {
        return std::nullopt;
    }
    return soft;
}

// `Ctrl-r` の本文の Tab（#1991 の段 B の追い・レビュー m2）。Vim の insert_reg は本文を打った鍵と
// 同じに流す（stuffescaped は Tab に Ctrl-V を前置しない）ので、'expandtab' か 'softtabstop' が効く
// 間は Tab が ins_tab を通って空白になる（1 周目・回数・`.` のどれも・oracle で実測）。本文の写しの
// 上で切れごとに入れ、触れた手前の端からを 1 つの置き換えにする。Tab が文書の上限で断られたら、
// 何も入れずにほかの上限と同じ too_large で断る。
[[nodiscard]] VimStep register_soft_tabbed(const VimState &state, const VimEditorView &view,
                                           std::string_view body)
{
    TextBuffer text = view.text;
    const Offset original = view.selection.caret;
    Offset caret = original;
    Offset low = caret;
    VimState next = state;
    for (const std::string_view piece : vim_register_typed_pieces(body))
    {
        const Selection here = collapsed_at(caret);
        VimEditorView typing{text, here, view.viewport};
        typing.document_limit = view.document_limit;
        typing.file_name = view.file_name;
        typing.indent = view.indent;
        auto step = register_piece(next, typing, piece);
        if (!step.has_value())
        {
            return failed(VimStep{state, VimNoEffect{}}, VimRepeatFailure::too_large);
        }
        next = std::move(step.value().next);
        auto replayed = replayed_effect(text, caret, step.value().effect);
        text = std::move(replayed.first);
        caret = replayed.second;
        low = touched_low(step.value().effect, caret, low);
    }
    std::string written = lf_text(text, low, caret);
    const Offset landing{low.value + written.size()};
    return VimStep{std::move(next),
                   VimReplaceRange{OffsetRange{low, original}, std::move(written), landing,
                                   EditBoundary::absorb, VimLineMarks::shifted}};
}
} // namespace

} // namespace detail

std::vector<std::string_view> vim_register_typed_pieces(std::string_view body)
{
    std::vector<std::string_view> pieces;
    std::size_t at = 0;
    while (at < body.size())
    {
        const std::size_t stop = body.find_first_of("\t\n", at);
        const std::size_t end = stop == at ? at + 1 : std::min(stop, body.size());
        pieces.push_back(body.substr(at, end - at));
        at = end;
    }
    return pieces;
}

namespace detail
{
// INSERT の `Ctrl-g {鍵}`（Vim の ins_ctrl_g・#2193 の段 2）。`u` は undo の区切りで、INSERT の
// 中の移動と同じ道（VimMoveTo で controller が単位を切る）に今のキャレットのまま乗せる。入力の
// 記録（`.` と回数）と始めの位置（Vim は Insstart_orig を動かさない）は変えない。`U` は次の鍵が
// 同じ行の中の `<Left>` `<Right>` なら INSERT を切らない印を立てる（Vim の dont_sync_undo の
// MAYBE・#2128 の段 1・arrow_kept）。`j` `k`（始めの桁へ上下）・ほかの鍵は作らず、次の鍵ごと
// 捨てる（Esc も待ちを取り消すだけで INSERT のまま・Vim の実測）。待ちの間の割り込みは `Ctrl-r`
// と同じ入力の待ち。
[[nodiscard]] VimStep insert_control_g_step(const VimState &state, const VimEditorView &view,
                                            const VimKey &key)
{
    VimState next = finished_input_wait(state);
    const auto *const character = std::get_if<VimCharacter>(&key);
    if (character != nullptr && character->code == U'U')
    {
        next.arrow_keeps_insert = true;
        return VimStep{std::move(next), VimNoEffect{}};
    }
    if (character == nullptr || character->code != U'u')
    {
        return VimStep{std::move(next), VimNoEffect{}};
    }
    return VimStep{std::move(next), VimMoveTo{view.selection.caret}};
}

// `<C-g>U` の直後の、同じ行の中で動く `<Left>` `<Right>` か（Vim の ins_left の oneleft が OK・
// ins_right の gchar_cursor が NUL でない枝・i_CTRL-G_U）。行の端で動かない矢印（ビープ）と
// 'whichwrap' で行をまたぐ矢印（Vim は start_arrow で INSERT を切る）は含まない。
bool arrow_kept(const VimState &state, const VimEditorView &view, const VimKey &key)
{
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    if (!state.arrow_keeps_insert || state.mode != VimMode::insert ||
        state.input_wait.has_value() || special == nullptr)
    {
        return false;
    }
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const LineNumber line = line_of(text, caret);
    if (*special == VimSpecialKey::arrow_left)
    {
        return caret.value > text.line_start(line).value;
    }
    if (*special == VimSpecialKey::arrow_right)
    {
        return caret.value < text.line_end(line).value;
    }
    return false;
}

bool kept_move(const VimEffect &effect) noexcept
{
    const auto *const moved = std::get_if<VimMoveTo>(&effect);
    return moved != nullptr && moved->undo == VimMoveUndo::kept;
}

// 印は立てた鍵の次の 1 鍵だけ効く（Vim の edit の `dont_sync_undo == MAYBE ? TRUE : FALSE` と
// ins_left / ins_right の終わりの FALSE）。鍵の前に立っていた印は消し、この鍵が立てた印だけ残す。
VimStep arrow_keep_settled(const VimState &before, VimStep step)
{
    if (before.arrow_keeps_insert)
    {
        step.next.arrow_keeps_insert = false;
    }
    return step;
}

} // namespace detail

namespace
{
// INSERT の `Ctrl-r .`（#769）。本文を差し込まず、挿入の鍵をそのまま流す（Vim の insert_reg は
// stuff_inserted で先読みへ積む・`<BS>` も消す鍵として効く・実測）。流した鍵は打った鍵と同じく
// `.` と `".` に残る。まだ挿入していないか空なら何も入れない。
[[nodiscard]] VimStep inserted_again(const VimState &state, VimState next)
{
    if (state.last_insert == nullptr || state.last_insert->empty())
    {
        return VimStep{std::move(next), VimNoEffect{}};
    }
    // 再生の上限を超える鍵は流す前に断り、1 行知らせる。
    // 半端な挿入を残さない（D75）。INSERT のまま。
    if (state.last_insert->size() > vim_replay_key_limit)
    {
        return detail::failed(VimStep{std::move(next), VimNoEffect{}}, VimRepeatFailure::too_large);
    }
    // 流すのは `.` の記録と同じ鍵（文字として入れた制御文字も文字のまま入る）。
    return VimStep{std::move(next),
                   VimReplay{*state.last_insert, std::nullopt, VimReplayKind::repeat, single_step}};
}
} // namespace

namespace detail
{

// INSERT の `Ctrl-r {name}`（#1040）。名前 → 選択は `"` `@` と同じ register_selection_of、読みは
// register_read の 1 本。本文は 1 回の挿入で入れ（undo は INSERT の 1 単位のまま）、回数の入力記録
// にも本文の文字として足す（#1093）。名前にならない鍵・空のレジスタは何も入れず INSERT
// を続ける（Vim の実測）。
[[nodiscard]] VimStep insert_register_step(const VimState &state, const VimEditorView &view,
                                           const VimKey &key)
{
    VimState next = finished_input_wait(state);
    const auto *const character = std::get_if<VimCharacter>(&key);
    const auto selection =
        register_selection_of(character == nullptr ? char32_t{} : character->code);
    if (!selection.has_value())
    {
        return VimStep{std::move(next), VimNoEffect{}};
    }
    if (selection.value().target == VimRegisterTarget::last_insert)
    {
        return inserted_again(state, std::move(next));
    }
    std::string body = register_read(state, view.file_name, selection).text;
    if (body.empty())
    {
        return VimStep{std::move(next), VimNoEffect{}};
    }
    const Offset caret = view.selection.caret;
    const Offset rest{caret.value + body.size()};
    const bool soft_tab = view.indent.expand_tab || vim_soft_tab_columns(view.indent) != 0;
    VimStep step = body.contains('\t') && soft_tab
                       ? register_soft_tabbed(next, view, body)
                       : VimStep{next, VimInsertAt{caret, body, rest, EditBoundary::absorb}};
    if (step.failure.has_value())
    {
        return step;
    }
    for (Offset at{0}; at.value < body.size(); at = next_code_point(body, at))
    {
        step.next = insert_recorded(step.next, VimKey{VimCharacter{code_point_at(body, at)}});
    }
    return step;
}

// INSERT の消す鍵（Backspace・Ctrl-w・Ctrl-u）か（#1093）。鍵の種類が増えたら std::visit が
// erased_nothing で落ちる（CPP-002）。
namespace
{
[[nodiscard]] bool erases_in_insert(VimCharacter) noexcept
{
    return false;
}

[[nodiscard]] bool erases_in_insert(const VimSearchPattern &) noexcept
{
    return false;
}

[[nodiscard]] bool erases_in_insert(VimSpecialKey key) noexcept
{
    switch (key)
    {
    case VimSpecialKey::backspace:
    case VimSpecialKey::control_w:
    case VimSpecialKey::control_u:
        return true;
    case VimSpecialKey::escape:
    case VimSpecialKey::enter:
    case VimSpecialKey::arrow_left:
    case VimSpecialKey::arrow_right:
    case VimSpecialKey::arrow_up:
    case VimSpecialKey::arrow_down:
    case VimSpecialKey::home:
    case VimSpecialKey::end:
    case VimSpecialKey::page_up:
    case VimSpecialKey::page_down:
    case VimSpecialKey::control_r:
    case VimSpecialKey::control_d:
    case VimSpecialKey::control_f:
    case VimSpecialKey::control_b:
    case VimSpecialKey::control_v:
    case VimSpecialKey::control_a:
    case VimSpecialKey::control_x:
    case VimSpecialKey::control_o:
    case VimSpecialKey::control_e:
    case VimSpecialKey::control_y:
    case VimSpecialKey::delete_key:
    case VimSpecialKey::control_n:
    case VimSpecialKey::control_p:
    case VimSpecialKey::control_t:
        return false;
    }
    std::unreachable();
}
} // namespace

// 端で動かなかった矢印か（#1136・#1149）。動く矢印と Home / End は VimMoveTo を、PgUp / PgDn は
// VimNavigate を返すので、記録を取り直す鍵（restarts_insert）が効果なしで返ったのは arrow_stays
// の鍵だけ。Vim の ins_left / ins_right / ins_up / ins_down / ins_pageup / ins_pagedown はビープで
// 返り start_arrow を呼ばないので、`.` の記録を取り直さない。
[[nodiscard]] bool moved_nothing(const VimKey &key, const VimEffect &effect) noexcept
{
    return std::holds_alternative<VimNoEffect>(effect) && restarts_insert(key);
}

// 何も消せずに止まった消す鍵（本文の先頭の Backspace・Ctrl-w・Ctrl-u・Vim のビープ）か（#1093）。
// Vim の ins_bs はビープで返る鍵を redo に足さないので、回数の鍵の列にも `.` の記録にも載せない。
[[nodiscard]] bool erased_nothing(const VimKey &key, const VimEffect &effect) noexcept
{
    return std::holds_alternative<VimNoEffect>(effect) &&
           std::visit([](const auto &value) { return erases_in_insert(value); }, key);
}

// INSERT で `.` の記録を区切る鍵（決定 4）。ADR 0028 の決定 3 が挿入の反復を切るのと同じ境界で、
// Vim も移動のあとの入力を新しい挿入として扱う（Home / End / 矢印で実測）。`i` から取り直すのは
// 区切った後に打った最初の移動でない鍵（#1137・insert_recording）。
[[nodiscard]] bool restarts_insert(VimKey key) noexcept
{
    if (!std::holds_alternative<VimSpecialKey>(key))
    {
        return false;
    }
    switch (std::get<VimSpecialKey>(key))
    {
    case VimSpecialKey::arrow_left:
    case VimSpecialKey::arrow_right:
    case VimSpecialKey::arrow_up:
    case VimSpecialKey::arrow_down:
    case VimSpecialKey::home:
    case VimSpecialKey::end:
    case VimSpecialKey::page_up:
    case VimSpecialKey::page_down:
        return true;
    case VimSpecialKey::escape:
    case VimSpecialKey::enter:
    case VimSpecialKey::backspace:
    case VimSpecialKey::control_r:
    case VimSpecialKey::control_d:
    case VimSpecialKey::control_u:
    case VimSpecialKey::control_f:
    case VimSpecialKey::control_b:
    case VimSpecialKey::control_v:
    case VimSpecialKey::control_w:
    case VimSpecialKey::control_a:
    case VimSpecialKey::control_x:
    case VimSpecialKey::control_o:
    case VimSpecialKey::control_e:
    case VimSpecialKey::control_y:
    case VimSpecialKey::delete_key:
    case VimSpecialKey::control_n:
    case VimSpecialKey::control_p:
    case VimSpecialKey::control_t:
        return false;
    }
    std::unreachable();
}

namespace
{
// 移動の後に打った最初の鍵の前の始めの位置（Vim の stop_arrow と update_Insstart_orig・#1040）。
// キャレットの桁が始めの桁以下なら（行は比べない）始めをキャレットへ移し、右なら動かさない
// （`Axy<Left><Left><Left>z<C-w>` は z だけ・`jAxy<Up>z<C-u>` は行頭まで・oracle で実測）。
[[nodiscard]] VimInsertStart arrow_stopped(VimInsertStart start, VimInsertStart caret) noexcept
{
    if (caret.byte_column > start.byte_column)
    {
        start.moved = false;
        return start;
    }
    return caret;
}
} // namespace

namespace
{
// 始めの位置の印を立てない移動の鍵か。端で動かない矢印と PgUp / PgDn（Vim は start_arrow を
// 呼ばない）と、`<C-g>U` の後の左右の移動（start_arrow_common は end_change が偽なら arrow_used
// を立てず、Insstart を動かさない・#2128 の段 1）。
[[nodiscard]] bool arrow_keeps_start(const VimState &state, const VimEditorView &view,
                                     const VimKey &key)
{
    return arrow_stays(view, key) || arrow_kept(state, view, key);
}
} // namespace

// INSERT の鍵の前に始めの位置を整える（#1040）。最初の鍵ではキャレットから置き（INSERT へ入る
// 命令の効果は controller が写すので、入った後の最初の鍵で読むのが Vim の Insstart と同じ位置）、
// 移動の鍵では印を立て、印の後の最初の移動でない鍵で arrow_stopped を通す。
[[nodiscard]] VimState insert_started(const VimState &state, const VimEditorView &view,
                                      const VimKey &key)
{
    // `Ctrl-o` は打鍵ではない（Vim の ins_ctrl_o は stop_arrow を呼ばない・ADR 0182 の決定 6）。
    if (state.mode != VimMode::insert || pauses_insert(state, key))
    {
        return state;
    }
    VimState next = state;
    const Offset caret = view.selection.caret;
    const LineNumber line = line_of(view.text, caret);
    const VimInsertStart here{line, caret.value - view.text.line_start(line).value, false};
    const bool moving = !state.input_wait.has_value() && restarts_insert(key);
    VimInsertStart start = state.insert_start.value_or(here);
    if (moving && arrow_keeps_start(state, view, key))
    {
        // 端で動かない矢印と PgUp / PgDn は印を立てず、前の印も止めない（Vim は start_arrow
        // を呼ばない）。`<C-g>U` の後の左右の移動も同じ（arrow_keeps_start）。
        next.insert_start = start;
        return next;
    }
    // 矩形の INSERT の覚えは、移動の後に打った最初の鍵（Vim の stop_arrow・Esc は呼ばない）で
    // 打ち始めへ置き直す（#1687）。
    if (next.block_insert.has_value())
    {
        const auto *const special = std::get_if<VimSpecialKey>(&key);
        const bool escaping = special != nullptr && *special == VimSpecialKey::escape;
        const bool stopped = start.moved && !moving && !state.input_wait.has_value() && !escaping;
        next.block_insert = block_insert_moved(next.block_insert.value(), view, key, stopped);
    }
    if (moving)
    {
        start.moved = true;
    }
    else if (start.moved)
    {
        start = arrow_stopped(start, here);
    }
    next.insert_start = start;
    return next;
}

// 効果を見た後に始めの位置の印を戻す（#1137）。何も消せずにビープした消す鍵は Vim の ins_bs が
// stop_arrow に届く前に返るので、insert_started が止めた印も位置も鍵の前のまま（`.` の記録の
// 有無に依らない・`ix<Left><BS>y<Esc>.` は `y` だけ）。行の端の矢印は insert_started が arrow_stays
// で先に決める。
[[nodiscard]] VimStep insert_start_kept(const VimState &before, VimStep step, const VimKey &key)
{
    if (erased_nothing(key, step.effect))
    {
        step.next.insert_start = before.insert_start;
    }
    return step;
}

namespace
{
// 改行の鍵（`<CR>` と `<NL>`）か。印は autoindent の改行が自分で立てる。
[[nodiscard]] bool breaks_line(const VimKey &key) noexcept
{
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    const auto *const character = std::get_if<VimCharacter>(&key);
    return (special != nullptr && *special == VimSpecialKey::enter) ||
           (character != nullptr && character->code == line_feed);
}

// 消す鍵の後も印を保つか（Vim の ins_bs の終わりの `if (curwin->w_cursor.col <= 1) did_ai =
// FALSE`）。
// 何も消せずにビープした鍵はそこへ届かないので保つ。消した後の桁は消す範囲の頭の行の中の桁（行頭で
// つないだら上の行の終わり）。
[[nodiscard]] bool erase_keeps_indent(const TextBuffer &text, const VimEffect &effect)
{
    if (std::holds_alternative<VimNoEffect>(effect))
    {
        return true;
    }
    // 'softtabstop' の `<BS>` が空白で埋め直した置き換え（#1991 の段 B）は、埋めた後の桁で決める。
    if (const auto *const padded = std::get_if<VimReplaceRange>(&effect); padded != nullptr)
    {
        const Offset landing = padded->caret;
        return landing.value - text.line_start(line_of(text, landing)).value > single_step;
    }
    const auto *const removed = std::get_if<VimRemoveRange>(&effect);
    if (removed == nullptr)
    {
        return false;
    }
    const Offset begin = removed->range.begin;
    return begin.value - text.line_start(line_of(text, begin)).value > single_step;
}

// 鍵の後も印を保つか（#1086）。改行は自分で決め、`Ctrl-r` は名前を待つ間と空のレジスタ（何も
// 入れない）で保つ。端で動かない矢印（Vim は start_arrow を呼ばない）と、消す鍵の桁の規則でも保つ。
// ほかの鍵（打った文字・動いた矢印と Home End・`<Del>`・Esc・`Ctrl-o`）は消す。
[[nodiscard]] bool keeps_auto_indent(const VimState &before, const TextBuffer &text,
                                     const VimStep &step, const VimKey &key)
{
    if (breaks_line(key))
    {
        return true;
    }
    if (before.input_wait.has_value())
    {
        return std::holds_alternative<VimNoEffect>(step.effect);
    }
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    if (special != nullptr && *special == VimSpecialKey::control_r)
    {
        return true;
    }
    if (moved_nothing(key, step.effect))
    {
        return true;
    }
    if (std::visit([](const auto &value) { return erases_in_insert(value); }, key))
    {
        return erase_keeps_indent(text, step.effect);
    }
    // `Ctrl-t` `Ctrl-d` の後は行が空白だけなら保つ（Vim の ins_shift の `did_ai &&
    // *skipwhite(ml_get_curline()) != NUL`・#2194）。
    // 判定は insert_shifted が置いた印。
    const auto *const shifting = std::get_if<VimSpecialKey>(&key);
    if (shifting != nullptr &&
        (*shifting == VimSpecialKey::control_t || *shifting == VimSpecialKey::control_d))
    {
        return step.next.auto_indented;
    }
    return false;
}

// 打ったばかりの空白の印（VimState.typed_space・Vim の inserted_space・#1991 の段 B・ADR 0196 の
// 2026-12-10 の追補の決定 4）を鍵の後に立てるか消す 1 か所。立てるのは空白を入れた空白の鍵、保つの
// はほかの文字・`<BS>`（'softtabstop' の枝は soft_tab_erased が自分で消す）・`<C-w>`・`<Del>`・
// 補完の鍵・端で動かない矢印（Vim は arrow_used を立てない）。ほかは消す（Vim の edit の各枝）。
[[nodiscard]] bool keeps_typed_space(VimSpecialKey key) noexcept
{
    return key == VimSpecialKey::backspace || key == VimSpecialKey::control_w ||
           key == VimSpecialKey::delete_key || key == VimSpecialKey::control_n ||
           key == VimSpecialKey::control_p || key == VimSpecialKey::control_e ||
           key == VimSpecialKey::control_y;
}

[[nodiscard]] VimStep typed_space_noted(const VimState &before, VimStep step, const VimKey &key)
{
    if (before.mode != VimMode::insert || before.input_wait.has_value())
    {
        step.next.typed_space = false;
        return step;
    }
    if (const auto *const character = std::get_if<VimCharacter>(&key); character != nullptr)
    {
        const auto *const inserted = std::get_if<VimInsertString>(&step.effect);
        const bool space = character->code == U' ' && inserted != nullptr && inserted->utf8 == " ";
        const bool breaks = character->code == U'\t' || character->code == line_feed;
        step.next.typed_space = space || (before.typed_space && !breaks);
        return step;
    }
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    const bool kept =
        special == nullptr || keeps_typed_space(*special) || moved_nothing(key, step.effect);
    step.next.typed_space = step.next.typed_space && kept;
    return step;
}

// 'smartindent' と `Ctrl-d` の印（VimState.indent_marks・#2194）を鍵の後に保つか消す。改行は印を
// 自分で立てる。直前に打った文字（`0 Ctrl-d` の `0`）は打った文字の鍵でだけ覚える。`}` `#` `{` が
// 字下げを直せる印は、何も打たずに鍵が素通りした（名前を待つ `Ctrl-r`・端で動かない矢印・何も
// 消せない消す鍵）ときだけ保ち、打った文字・消した鍵・`Ctrl-t` `Ctrl-d`・動いた矢印などで消す（Vim
// の insertchar・ins_bs・ins_shift・stop_insert）。
[[nodiscard]] VimStep indent_marks_noted(const VimState &before, VimStep step, const VimKey &key)
{
    if (before.mode != VimMode::insert || breaks_line(key))
    {
        return step;
    }
    VimIndentMarks &marks = step.next.indent_marks;
    const auto *const character = std::get_if<VimCharacter>(&key);
    marks.last_typed =
        character != nullptr && !before.input_wait.has_value() ? character->code : char32_t{};
    const auto *const special = std::get_if<VimSpecialKey>(&key);
    const bool passed =
        (before.input_wait.has_value() && std::holds_alternative<VimNoEffect>(step.effect)) ||
        (special != nullptr && *special == VimSpecialKey::control_r) ||
        moved_nothing(key, step.effect) || erased_nothing(key, step.effect);
    if (!passed)
    {
        marks.can_adjust = false;
        marks.indented = false;
        marks.can_back = false;
    }
    return step;
}
} // namespace

VimStep auto_indent_noted(const VimState &before, const TextBuffer &text, VimStep step,
                          const VimKey &key)
{
    step = typed_space_noted(before, std::move(step), key);
    step = indent_marks_noted(before, std::move(step), key);
    if (!before.auto_indented || before.mode != VimMode::insert ||
        keeps_auto_indent(before, text, step, key))
    {
        return step;
    }
    step.next.auto_indented = false;
    return step;
}

// `Ctrl-o` の手前の印（#1086）。Vim の ins_esc は restart_edit のときも stop_insert(esc = TRUE) を
// 呼ぶので、字下げは Esc と同じに消える（`o<C-o>0x` は x だけ・実測）。始め直す位置の行末かは消した
// 後の行で決め、欲しい列は消す前の桁（`o<C-o>k` は字下げの桁へ・実測）。
std::optional<VimStep> auto_indent_paused(const VimState &state, const VimEditorView &view,
                                          VimStep step)
{
    if (!state.auto_indented || !step.next.insert_restart.has_value())
    {
        return std::nullopt;
    }
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const auto [removed, cursor] = auto_indent_trim(text, caret);
    if (cursor == caret && is_empty(removed))
    {
        return std::nullopt;
    }
    const LineNumber line = line_of(text, caret);
    const std::size_t length = removed.end.value - removed.begin.value;
    const bool at_end = cursor.value >= text.line_end(line).value - length;
    const Offset final = at_end ? trimmed_left(text, caret, cursor) : cursor;
    step.next.insert_restart.value().at_line_end = at_end;
    step.next = trimmed_wanted(std::move(step.next), text, caret);
    step.insert_left = cursor.value - final.value;
    step.effect = trimmed_effect(text, removed, final);
    return step;
}
} // namespace detail
} // namespace nenenib::core
