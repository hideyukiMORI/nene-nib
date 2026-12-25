#include "VimStepDetail.hpp"

#include "DocumentCaret.hpp"
#include "ExViewVerb.hpp"
#include "IndentGuide.hpp"
#include "Utf8.hpp"
#include "VimAction.hpp"
#include "VimCaret.hpp"
#include "VimCase.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimCharacterSearchInvocation.hpp"
#include "VimIndent.hpp"
#include "VimKeyTable.hpp"
#include "VimMotionRange.hpp"
#include "VimNumberedRule.hpp"
#include "VimViewCommand.hpp"
#include "VimWhichWrap.hpp"
#include "VimWrapKey.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
using detail::adjusted_for_exclusive;
using detail::backward_characters;
using detail::block_of;
using detail::cancelled;
using detail::caret_on_line;
using detail::case_changed;
using detail::cased_text;
using detail::changed;
using detail::character_search_position;
using detail::characters_between;
using detail::column_one_yank;
using detail::commented;
using detail::CommentedLines;
using detail::completed_character_search;
using detail::count_of;
using detail::count_room;
using detail::deleted_register;
using detail::failed;
using detail::finished_input_wait;
using detail::forward_characters;
using detail::inclusive_end;
using detail::joined;
using detail::jumped_by;
using detail::keeps_the_line_break;
using detail::landing_of;
using detail::leading_blank_bytes;
using detail::line_of;
using detail::lines_below;
using detail::motion_range;
using detail::motion_step;
using detail::moved_by;
using detail::operated;
using detail::operated_on_lines;
using detail::operated_to_line_end;
using detail::operation_of;
using detail::operator_start;
using detail::opposite;
using detail::pending_operator;
using detail::performed;
using detail::refused_register;
using detail::registers_written;
using detail::removed_exactly;
using detail::repeated_character_search;
using detail::resolved_count;
using detail::resolved_motion_count;
using detail::restored_at;
using detail::searches_forward;
using detail::ShiftBy;
using detail::shifted;
using detail::shifted_line;
using detail::single_step;
using detail::started_character_search;
using detail::started_prefix;
using detail::swapped_characters;
using detail::text_object_action;
using detail::to_line_end;
using detail::visual_restore;
using detail::wanted_column_of;
using detail::whole_lines_for_delete;
using detail::with_clipboard;
using detail::WrittenRegisters;
using detail::yanked;

namespace
{
constexpr char carriage_return = '\r';

constexpr char line_feed_byte = '\n';

// キャレットの下に空白でない文字があるか（Vim の gchar_cursor() != NUL && !VIM_ISWHITE）。
// 行の内容の終わり（NUL の桁）と空行は「文字が無い」ので偽。cw の特例が効く条件そのもの。
[[nodiscard]] bool word_under_caret(const TextBuffer &text, Offset caret)
{
    const LineNumber line = line_of(text, caret);
    if (caret.value >= text.line_end(line).value)
    {
        return false;
    }
    const std::string under = text.text_range(caret, forward_characters(text, caret, single_step));
    return under != " " && under != "\t";
}

// ---------------------------------------------------------------- オペレータ（決定 2・3）

// レジスタの本文は LF だけ（決定 3）。落とすのは CRLF の文書の改行の '\r' だけで、LF の文書の
// literal CR は文字なので残る（ADR 0036 の決定 2。行の切り方と同じ規則）。
[[nodiscard]] std::string without_newline_carriage_returns(std::string_view text, LineEnding ending)
{
    std::string result;
    result.reserve(text.size());
    for (std::size_t index = 0; index < text.size(); ++index)
    {
        const bool of_newline = ending == LineEnding::crlf && text.at(index) == carriage_return &&
                                index + 1 < text.size() && text.at(index + 1) == line_feed_byte;
        if (!of_newline)
        {
            result.push_back(text.at(index));
        }
    }
    return result;
}

[[nodiscard]] VimRegister register_of(const TextBuffer &text, const VimMotionRange &range)
{
    std::string body = without_newline_carriage_returns(
        text.text_range(range.range.begin, range.range.end), text.line_ending());
    switch (range.kind)
    {
    case VimRegisterKind::uninitialized:
    case VimRegisterKind::block:
        // Motion ranges are constructed only as characterwise or linewise.
        std::unreachable();
    case VimRegisterKind::lines:
        // 行単位のレジスタは必ず改行で終わる（Vim は最終行にも付ける）。
        body.push_back('\n');
        return VimRegister{std::move(body), VimRegisterKind::lines};
    case VimRegisterKind::characters:
        break;
    }
    switch (range.yank_shape)
    {
    case VimYankShape::by_kind:
        return VimRegister{std::move(body), VimRegisterKind::characters};
    case VimYankShape::whole_lines:
        // 1 桁目から 1 桁目までの範囲の本文は、終わりの行の手前までの行を改行ごと持つ（#1364）。
        return VimRegister{std::move(body), VimRegisterKind::lines};
    }
    std::unreachable();
}

// 空の文字単位の範囲はレジスタを書き換えない（空行の D が実測でそう振る舞う）。ただし行末への
// 移動と語のテキストオブジェクトの範囲を `c` が消すときは空の本文を書く（Vim の op_delete は
// OP_DELETE だけ空行で先に返り、op_change は空を yank する・#960・#979・ADR 0050 の追補）。
[[nodiscard]] std::optional<VimRegister>
register_after(const TextBuffer &text, const VimMotionRange &range, VimOperator operation)
{
    if (range.kind == VimRegisterKind::characters && is_empty(range.range))
    {
        if (operation == VimOperator::change && range.empty_change == VimEmptyChange::writes_empty)
        {
            return VimRegister{std::string{}, VimRegisterKind::characters};
        }
        return std::nullopt;
    }
    return register_of(text, range);
}

// yank 系の `"A` の追記（ADR 0048 の決定 4）。どちらかが行単位なら行単位で、文字単位の後ろへ
// 行を繋ぐときは間に改行を、行単位の後ろへ文字を繋ぐときは末尾に改行を足す。未使用なら新しい
// 値そのもの。矩形が絡む追記は書かない（Vim と違う・後続）。
[[nodiscard]] std::optional<VimRegister> appended_register(const VimRegister &old,
                                                           const VimRegister &value)
{
    switch (old.kind)
    {
    case VimRegisterKind::uninitialized:
        return value;
    case VimRegisterKind::block:
        return std::nullopt;
    case VimRegisterKind::characters:
    case VimRegisterKind::lines:
        break;
    }
    switch (value.kind)
    {
    case VimRegisterKind::uninitialized:
        return old;
    case VimRegisterKind::block:
        return std::nullopt;
    case VimRegisterKind::characters:
    case VimRegisterKind::lines:
        break;
    }
    if (old.kind == value.kind)
    {
        return VimRegister{old.text + value.text, old.kind};
    }
    std::string text = old.kind == VimRegisterKind::characters ? old.text + "\n" + value.text
                                                               : old.text + value.text + "\n";
    return VimRegister{std::move(text), VimRegisterKind::lines};
}

// 名指しの書き込み（ADR 0050 の決定 3 の 1）。名前つきは表へ（追記なら ADR 0048 の決定 4 で
// 繋ぐ・繋げなければ refused）、数字はその位置へ、`"-` は小削除へ置き換える。`""` と選択の無い
// yank は `"0` へ置く。選択の無い削除・変更はここでは何も書かない。`"_` は呼び出し元が先に返す。
// `"+` `"*` は表へ置かない（OS へ出す本文は registers_written が組にして返す・ADR 0051 の決定 6）。
// 名前つき（a〜z）への書き込み。追記なら ADR 0048 の決定 4 で繋ぎ、繋げなければ refused。
[[nodiscard]] std::expected<VimState, VimRepeatFailure>
letter_written(VimState state, const VimRegisterSelection &selection,
               const VimRegisterSnapshot &value)
{
    VimRegisterSnapshot &target = state.registers.registers.at(
        vim_register_index(static_cast<char32_t>(selection.name)).value_or(0));
    if (!selection.append)
    {
        target = value;
        return state;
    }
    const std::optional<VimRegister> written = appended_register(target.value(), value.value());
    if (!written.has_value())
    {
        return std::unexpected(VimRepeatFailure::refused);
    }
    target = VimRegisterSnapshot::from(written.value());
    return state;
}

[[nodiscard]] std::expected<VimState, VimRepeatFailure>
named_written(VimState state, const VimRegisterSnapshot &value, VimOperator operation)
{
    if (!state.selected_register.has_value())
    {
        switch (operation)
        {
        case VimOperator::yank:
            state.numbered.registers.at(0) = value;
            return state;
        case VimOperator::remove:
        case VimOperator::change:
        // 大小文字と字下げはレジスタを書かない（ADR 0015 の決定 10・11）。ここへは来ない。
        case VimOperator::toggle_case:
        case VimOperator::lower_case:
        case VimOperator::upper_case:
        case VimOperator::shift_right:
        case VimOperator::shift_left:
        case VimOperator::comment:
            return state;
        }
        std::unreachable();
    }
    const VimRegisterSelection selection = state.selected_register.value();
    const auto name = static_cast<char32_t>(selection.name);
    switch (selection.target)
    {
    case VimRegisterTarget::black_hole:
        return state;
    case VimRegisterTarget::unnamed:
        state.numbered.registers.at(0) = value;
        return state;
    case VimRegisterTarget::numbered:
        state.numbered.registers.at(vim_numbered_index(name).value_or(0)) = value;
        return state;
    case VimRegisterTarget::small_delete:
        state.small_delete = value;
        return state;
    case VimRegisterTarget::clipboard:
        return state;
    // `":` `".` `"/` `"%` は読むだけ（Vim の op_yank / op_delete は valid_yank_reg(…, TRUE) が偽で
    // ビープし、本文もレジスタも変えない・#2192 と #769 の実測）。書き手のこの 1 か所で断るので、
    // NORMAL・VISUAL・矩形・Ex の行のどの道も呼び出し元の refused_register で止まる。
    case VimRegisterTarget::last_command_line:
    case VimRegisterTarget::last_insert:
    case VimRegisterTarget::last_search:
    case VimRegisterTarget::file_name:
        return std::unexpected(VimRepeatFailure::refused);
    case VimRegisterTarget::named:
        return letter_written(std::move(state), selection, value);
    }
    std::unreachable();
}

// レジスタの値が 1 行に収まらないか（行単位か、本文に改行を含む・ADR 0050 の決定 4）。複数行の
// 矩形の本文は行の区切りの改行を含む。「`"1` へ行くか」はこの 1 か所が値から決める。
[[nodiscard]] bool spans_lines(const VimRegister &value) noexcept
{
    return value.kind == VimRegisterKind::lines || value.text.contains('\n');
}

// `"1` の規則（決定 3 の 2）。削除と変更で、値が 1 行に収まらないか検索の移動なら、`"1`〜`"8` を
// `"2`〜`"9` へ繰り下げて（`"9` は捨てる）`"1` へ今回の値を置く。
[[nodiscard]] VimState shifted_into_first(VimState state, const VimRegisterSnapshot &value,
                                          VimOperator operation, VimNumberedRule rule)
{
    if (operation == VimOperator::yank ||
        (rule == VimNumberedRule::by_extent && !spans_lines(value.value())))
    {
        return state;
    }
    auto &numbered = state.numbered.registers;
    std::shift_right(std::next(numbered.begin()), numbered.end(), 1);
    numbered.at(1) = value;
    return state;
}

// `"-` の規則（決定 3 の 3）。選択の無い削除と変更で、値が 1 行に収まるときだけ小削除へ置く。
[[nodiscard]] VimState small_delete_written(VimState state, const VimRegisterSnapshot &value,
                                            VimOperator operation)
{
    if (operation == VimOperator::yank || state.selected_register.has_value() ||
        spans_lines(value.value()))
    {
        return state;
    }
    state.small_delete = value;
    return state;
}

// 無名へ写す値（決定 3 の 4）。追記なら表の追記後の全体、ほかは今回の値。
[[nodiscard]] VimRegisterSnapshot unnamed_written(const VimState &state,
                                                  const VimRegisterSnapshot &value)
{
    if (!state.selected_register.has_value())
    {
        return value;
    }
    const VimRegisterSelection selection = state.selected_register.value();
    if (selection.target != VimRegisterTarget::named || !selection.append)
    {
        return value;
    }
    return state.registers.registers.at(
        vim_register_index(static_cast<char32_t>(selection.name)).value_or(0));
}

// OS へ出す本文（決定 6・追補（#848）の決定 C）。名指しの書き込みの書き先が OS のクリップボード
// のときと、`:set clipboard=unnamed` でレジスタを選ばずに無名へ書くとき（`"a` の名指しは Vim と
// 同じく出さない）。どちらでも 1 回だけ。
[[nodiscard]] std::optional<VimRegister> clipboard_written(const VimState &state,
                                                           const VimRegister &value)
{
    if (!state.selected_register.has_value())
    {
        return state.clipboard_unnamed ? std::optional<VimRegister>{value} : std::nullopt;
    }
    if (state.selected_register.value().target != VimRegisterTarget::clipboard)
    {
        return std::nullopt;
    }
    return value;
}
} // namespace

namespace detail
{
// 削除・変更・yank の書き先（ADR 0050 の決定 3・ADR 0048 の決定 3 を改める）。書き手はすべて
// ここを通る（ARC-001）。`"_` と値が無い（空の文字単位の範囲）ときと空の 1 行の矩形の削除は
// どのレジスタも変えず、ほかは「名指しの書き込み → `"1` の規則 → `"-` の規則 → 無名」の順に
// 埋める。`"+` `"*` の名指しの書き込みは状態へ置かず、OS へ出す本文として組の second に返す（ADR
// 0051 の決定 6）。
// `:set clipboard=unnamed` でレジスタを選ばない書きも、無名と同じ本文を second に返す（追補の決定
// C）。 命令が完了した状態を返すので、選んだレジスタと写しはここで消える。
[[nodiscard]] std::expected<WrittenRegisters, VimRepeatFailure>
registers_written(const VimState &state, const std::optional<VimRegister> &value,
                  VimOperator operation, VimNumberedRule rule)
{
    const bool black_hole = state.selected_register.has_value() &&
                            state.selected_register.value().target == VimRegisterTarget::black_hole;
    // 空の 1 行だけの矩形の削除は消すものが無い（Vim の op_delete は 1 行で行が空なら yank の前に
    // 返る・ADR 0050 の追補 #1159）。2 行以上の矩形は本文が改行を含むので空にならない。
    const bool nothing_deleted = value.has_value() && operation == VimOperator::remove &&
                                 value.value().kind == VimRegisterKind::block &&
                                 value.value().text.empty();
    if (!value.has_value() || black_hole || nothing_deleted)
    {
        return WrittenRegisters{vim_resting_from(state, state.unnamed_register), std::nullopt};
    }
    const VimRegisterSnapshot snapshot = VimRegisterSnapshot::from(value.value());
    auto named = named_written(state, snapshot, operation);
    if (!named.has_value())
    {
        return std::unexpected(named.error());
    }
    const VimState written = small_delete_written(
        shifted_into_first(std::move(named).value(), snapshot, operation, rule), snapshot,
        operation);
    return WrittenRegisters{vim_resting_from(written, unnamed_written(written, snapshot)),
                            clipboard_written(state, value.value())};
}

// Vim の op_delete は ML_EMPTY（行が 1 つも無いバッファ）ならレジスタより先に返り、op_change も
// それを呼ぶ（#1742）。行単位と矩形の値は、行が無い本文では書かない。文字単位の空の値
// （`C` `c$` `ciw`）は書く。改行で終わらない本文では「空の 1 行」と同じ形で、そこでは Vim も
// 空を書く（ADR 0050 の追補の残る差・#980）。
[[nodiscard]] std::optional<VimRegister> deleted_register(const VimEditorView &view,
                                                          std::optional<VimRegister> value)
{
    if (vim_has_no_lines(view) && value.has_value() &&
        value.value().kind != VimRegisterKind::characters)
    {
        return std::nullopt;
    }
    return value;
}

// OS へ出す本文を 1 打鍵の結果に添える（ADR 0051 の決定 6）。状態と効果は変えない。
[[nodiscard]] VimStep with_clipboard(VimStep step, std::optional<VimRegister> clipboard)
{
    step.clipboard = std::move(clipboard);
    return step;
}

// 書けなかった命令（矩形が絡む追記・決定 4）と名前にならない鍵（決定 2）。回数と保留と選んだ
// レジスタを捨ててビープする。VISUAL は選択を保ったまま残る（ほかの効かない鍵と同じ）。ただし
// 読むだけのレジスタ（`":` `".` `"/` `"%`）へ書いた VISUAL のオペレータは、Vim が VISUAL を終えて
// からオペレータを断るので NORMAL へ戻る（#2192 と #769 の実測・キャレットは動かさない）。
[[nodiscard]] VimStep refused_register(const VimState &state)
{
    VimState next = vim_resting_from(state, state.unnamed_register);
    if (state.selected_register.has_value() && reads_only(state.selected_register.value().target))
    {
        return failed(VimStep{std::move(next), VimNoEffect{}}, VimRepeatFailure::refused);
    }
    switch (state.mode)
    {
    case VimMode::normal:
    case VimMode::insert:
        break;
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        next.mode = state.mode;
        break;
    }
    return failed(VimStep{std::move(next), VimNoEffect{}}, VimRepeatFailure::refused);
}
} // namespace detail

namespace detail
{
bool reads_only(VimRegisterTarget target) noexcept
{
    switch (target)
    {
    case VimRegisterTarget::named:
    case VimRegisterTarget::unnamed:
    case VimRegisterTarget::black_hole:
    case VimRegisterTarget::numbered:
    case VimRegisterTarget::small_delete:
    case VimRegisterTarget::clipboard:
        return false;
    case VimRegisterTarget::last_command_line:
    case VimRegisterTarget::last_insert:
    case VimRegisterTarget::last_search:
    case VimRegisterTarget::file_name:
        return true;
    }
    std::unreachable();
}

// 行を消す範囲。最終行を消すときだけ 1 つ前の行の末尾から始める（改行を 1 つだけ消すため）。
// 行単位の `d` と VISUAL の `p` `P`（#1418）が共用する。
[[nodiscard]] OffsetRange removed_lines_range(const TextBuffer &text, const VimMotionRange &range)
{
    const LineNumber first = line_of(text, range.range.begin);
    const LineNumber last = line_of(text, range.range.end);
    const bool through_end = last.value >= text.line_count();
    const Offset begin = through_end && first.value > 1 ? text.line_end(LineNumber{first.value - 1})
                                                        : range.range.begin;
    return OffsetRange{begin, text.line_terminator_end(last)};
}
} // namespace detail

namespace detail
{
// u と Ctrl-r の戻り先を 1 打鍵の結果に添える（ADR 0052 の決定 7）。状態と効果は変えない。
[[nodiscard]] VimStep restored_at(VimStep step, Offset restore)
{
    step.restore = restore;
    return step;
}

[[nodiscard]] VimStep change_noted(VimStep step, std::optional<VimChange> change)
{
    step.change = change.has_value() ? std::optional{VimChangeMark{change.value(), std::nullopt}}
                                     : std::nullopt;
    return step;
}

[[nodiscard]] VimStep change_placed(VimStep step, TextPosition at)
{
    step.change = VimChangeMark{VimChange::changed, at};
    return step;
}

// Vim の op_delete は ML_EMPTY（Nib の 0 バイトの文書）なら何もせず、空の範囲（exclusive な移動の
// oap->empty）なら u_save_cursor だけして返り、inclusive な範囲が空の行に掛かった `d` は u_save の
// 前に返る（ops.c）。op_change は ML_EMPTY でも u_save_cursor を呼び、行単位なら空の行の中身を
// 消して changed_* を呼ぶ（空の行の `cc`）。文字単位の空の範囲の `c` は u_save
// だけ（空の行の `C`）。VISUAL の範囲は空の行でも改行を覆うので空にならない
// （`vd` は U ＋ C・実測）。
[[nodiscard]] VimStep empty_removal_noted(VimStep step, const TextBuffer &text,
                                          const VimMotionRange &range, VimOperator operation)
{
    if (!is_empty(range.range) || step.failure.has_value())
    {
        return step;
    }
    const bool change = operation == VimOperator::change;
    if (text.size_bytes() == 0 || range.kind != VimRegisterKind::lines)
    {
        const bool inclusive = range.empty_change == VimEmptyChange::writes_empty;
        const bool saves = change || (text.size_bytes() > 0 && !inclusive);
        return change_noted(std::move(step),
                            saves ? std::optional{VimChange::saved_only} : std::nullopt);
    }
    return change_noted(std::move(step), change ? VimChange::changed : VimChange::saved_only);
}
} // namespace detail

namespace
{
// `c` の戻り先（ADR 0052 の決定 9）。行単位で 2 行以上なら、範囲の戻り先の 1 行下の同じバイトの
// 桁（Vim の op_change は残りの行を消す間だけカーソルを 1 行下げて最初の保存をする・実測）。
[[nodiscard]] Offset change_restore(const TextBuffer &text, const VimMotionRange &range)
{
    const Offset restore = range.restore.value_or(range.range.begin);
    const LineNumber first = line_of(text, range.range.begin);
    if (range.kind != VimRegisterKind::lines || line_of(text, range.range.end) == first)
    {
        return restore;
    }
    const LineNumber line = line_of(text, restore);
    return vim_line_and_column(text, LineNumber{line.value + single_step},
                               restore.value - text.line_start(line).value);
}
} // namespace

namespace detail
{
// VISUAL の u と Ctrl-r の戻り先（ADR 0052 の決定 10）で、大小文字の後のキャレット（#1109）。
// Vim の do_pending_operator が置く oap->start。文字単位は選択の先頭。行単位は先頭行の上で、
// 固定の端が先頭行なら行頭（1 行だけの `Vd` も・実測）、動く端だけが先頭行ならその位置。`.` の
// 再生（redo_VIsual_busy）は行頭へ寄せず、選び直しの錨＝`.` を打った位置（`wV~jl.` は 2 行目の
// 2 桁目・実測）。矩形は左上（block_operated と replaced_block が書く）。
[[nodiscard]] Offset visual_restore(const VimState &state, const TextBuffer &text,
                                    const Selection &selection)
{
    const Offset first =
        selection.anchor.value < selection.caret.value ? selection.anchor : selection.caret;
    if (state.mode != VimMode::visual_line)
    {
        return first;
    }
    if (state.redoing_visual)
    {
        return selection.anchor;
    }
    const LineNumber line = line_of(text, first);
    return line_of(text, selection.anchor) == line ? text.line_start(line) : selection.caret;
}

} // namespace detail

namespace
{
// 1 行目から最後の行までを消したら行が残らない（Vim の op_delete が ML_EMPTY にする・ADR 0188 の
// 決定 3 (a)）。バイトの範囲ではなく行で決める（最後が空の行の本文で、空の行を残す削除と全部の
// 行の削除は同じバイトの範囲になる）。行が 1 つも無い本文は出口の lines_emptied が外す。
[[nodiscard]] VimStep lines_left_marked(VimStep step, const TextBuffer &text,
                                        const VimMotionRange &range)
{
    if (detail::line_of(text, range.range.begin).value == 1 &&
        detail::line_of(text, range.range.end).value >= text.line_count())
    {
        step.lines_left = VimLinesLeft::none;
    }
    return step;
}
} // namespace

namespace detail
{

// 範囲をそのまま消す。VISUAL の `d` `x` はここへ直接来る（Vim の op_delete の「奇妙な Vi の
// 振る舞い」は `!oap->is_VIsual` で守られていて、選択からの削除には掛からない。Issue #53 で実測）。
[[nodiscard]] VimStep removed_exactly(const VimState &state, const VimEditorView &view,
                                      const VimMotionRange &range)
{
    const TextBuffer &text = view.text;
    auto written = registers_written(
        state, deleted_register(view, register_after(text, range, VimOperator::remove)),
        VimOperator::remove, range.numbered);
    if (!written.has_value())
    {
        return refused_register(state);
    }
    auto [next, clipboard] = std::move(written).value();
    switch (range.kind)
    {
    case VimRegisterKind::uninitialized:
    case VimRegisterKind::block:
        // Motion ranges are constructed only as characterwise or linewise.
        std::unreachable();
    case VimRegisterKind::characters:
        return restored_at(with_clipboard(VimStep{std::move(next), VimRemoveRange{range.range}},
                                          std::move(clipboard)),
                           range.restore.value_or(range.range.begin));
    case VimRegisterKind::lines:
        return lines_left_marked(
            restored_at(with_clipboard(VimStep{std::move(next),
                                               VimRemoveLines{removed_lines_range(text, range)}},
                                       std::move(clipboard)),
                        range.restore.value_or(range.range.begin)),
            text, range);
    }
    std::unreachable();
}
} // namespace detail

namespace
{
[[nodiscard]] VimStep removed(const VimState &state, const VimEditorView &view,
                              const VimMotionRange &range)
{
    const VimMotionRange whole = whole_lines_for_delete(view.text, range);
    return detail::empty_removal_noted(removed_exactly(state, view, whole), view.text, whole,
                                       VimOperator::remove);
}
} // namespace

namespace
{
// 行単位の `c` の autoindent（Vim の op_change が op_delete に任せる MLINE の b_p_ai・#1086）。
// レジスタは行の全体のまま、消すのは 1 行目の最初の非空白から（beginline(BL_WHITE)・字下げの
// 空白と Tab はそのまま残し作り直さない）で、字下げを写した印を立てる（did_ai）。字下げだけの行
// では何も消さないが、Vim の truncate_line は changed_bytes を呼ぶので変更として数える。
[[nodiscard]] VimStep indent_kept_change(const TextBuffer &text, const VimMotionRange &range,
                                         VimState next, std::optional<VimRegister> clipboard)
{
    const Offset begin = range.range.begin;
    const Offset first_end = text.line_end(line_of(text, begin));
    const Offset kept{begin.value + leading_blank_bytes(text, begin, first_end)};
    next.auto_indented = true;
    const OffsetRange removed{kept, Offset{std::max(kept.value, range.range.end.value)}};
    if (is_empty(removed))
    {
        // 消すものが無くてもキャレットは字下げの後ろ（空の範囲の削除は controller が写さない）。
        // `'.` も字下げの後ろ（Vim の truncate_line の changed_bytes(lnum, ai_col)・空の単位は
        // 印の位置に `'.` を置く・#2231 の 2 回目のレビュー m1）。
        return detail::change_placed(
            restored_at(
                with_clipboard(VimStep{std::move(next), VimMoveTo{kept}}, std::move(clipboard)),
                change_restore(text, range)),
            text.position_of(kept));
    }
    return restored_at(
        with_clipboard(VimStep{std::move(next), VimRemoveRange{removed}}, std::move(clipboard)),
        change_restore(text, range));
}
} // namespace

namespace detail
{
// c。効果は削除そのままで、次の状態が INSERT（決定 2）。行単位でも改行は残す＝行が 1 本残る。
[[nodiscard]] VimStep changed(const VimState &state, const VimEditorView &view,
                              const VimMotionRange &range)
{
    const TextBuffer &text = view.text;
    auto written = registers_written(
        state, deleted_register(view, register_after(text, range, VimOperator::change)),
        VimOperator::change, range.numbered);
    if (!written.has_value())
    {
        return refused_register(state);
    }
    auto [next, clipboard] = std::move(written).value();
    next.mode = VimMode::insert;
    if (range.kind == VimRegisterKind::lines)
    {
        next.indent_marks = opened_marks(view);
    }
    if (view.autoindent && range.kind == VimRegisterKind::lines)
    {
        return indent_kept_change(text, range, std::move(next), std::move(clipboard));
    }
    return restored_at(
        with_clipboard(VimStep{std::move(next), VimRemoveRange{range.range}}, std::move(clipboard)),
        change_restore(text, range));
}
} // namespace detail

namespace
{
// y のあとのキャレット。行単位VISUALは下向き・単一行なら先頭、上向きなら現在位置。
// NORMALの行単位は呼び手が operator_start で決めた位置そのもの（Vim の oap->start・欲しい列から
// 引き直さない・Issue #1294）。VISUAL終了時の行末の寄せはcontrollerの共通経路を使う。
[[nodiscard]] Offset yanked_caret(const TextBuffer &text, const VimState &state, Offset caret,
                                  const VimMotionRange &range)
{
    switch (range.kind)
    {
    case VimRegisterKind::uninitialized:
    case VimRegisterKind::block:
        // Motion ranges are constructed only as characterwise or linewise.
        std::unreachable();
    case VimRegisterKind::characters:
        return range.range.begin;
    case VimRegisterKind::lines:
        if (state.mode == VimMode::visual_line)
        {
            return line_of(text, caret) == line_of(text, range.range.end) ? range.range.begin
                                                                          : caret;
        }
        return caret;
    }
    std::unreachable();
}
} // namespace

namespace detail
{
// オペレータの後のキャレット（Vim の do_pending_operator は動く前の位置と移動の着地を LT_POS で
// (行, 桁) に比べ、早い方を oap->start としてカーソルに置く）。行単位の y の呼び手はすべてここを
// 通る: yy Y y_ は line_yank_from、移動の y は operated、検索の y は search_operated（#1294）。
// 本文の位置の順は (行, 桁) の順と同じ。
[[nodiscard]] Offset operator_start(Offset before, Offset landing) noexcept
{
    return landing.value < before.value ? landing : before;
}

[[nodiscard]] VimStep yanked(const VimState &state, const TextBuffer &text, Offset caret,
                             const VimMotionRange &range)
{
    auto written =
        registers_written(state, register_of(text, range), VimOperator::yank, range.numbered);
    if (!written.has_value())
    {
        return refused_register(state);
    }
    auto [next, clipboard] = std::move(written).value();
    return with_clipboard(
        VimStep{std::move(next), VimMoveTo{yanked_caret(text, state, caret, range)}},
        std::move(clipboard));
}
} // namespace detail

namespace
{
// ------------------------------------------- 大小文字と字下げと行の結合（決定 9〜11）

// 範囲が覆う最後の行。文字単位の範囲が次の行の行頭で終わるとき（`v$` が改行まで選んだとき）は、
// その行に文字が無いので前の行まで（Vim の oap->end の行）。
[[nodiscard]] LineNumber last_covered_line(const TextBuffer &text, const VimMotionRange &range)
{
    const LineNumber first = line_of(text, range.range.begin);
    const LineNumber last = line_of(text, range.range.end);
    const bool at_next_line_start = range.kind == VimRegisterKind::characters &&
                                    last.value > first.value &&
                                    range.range.end == text.line_start(last);
    return at_next_line_start ? LineNumber{last.value - single_step} : last;
}

// 大小文字が書き換える本文の範囲（決定 10）。行単位は覆う行の内容の全体、文字単位は範囲そのもの。
// 文字単位の空の範囲（1 桁目の `h` `0`・最初の非空白での `^`）も Vim は実行する（cpo-E が既定で
// 無い・op_tilde は oap->empty を見ない・#1064）。exclusive の終わりを 1 文字戻した位置までの
// 個数なので、本文の先頭なら着地の 1 文字、2 行目以降の 1 桁目は前の行の末尾へ戻るので行の
// 残り全体、それ以外の桁は 0 文字になる（Vim 9.1 の実測）。
[[nodiscard]] OffsetRange case_span(const TextBuffer &text, const VimMotionRange &range)
{
    if (range.kind == VimRegisterKind::lines)
    {
        return OffsetRange{text.line_start(line_of(text, range.range.begin)),
                           text.line_end(last_covered_line(text, range))};
    }
    const Offset at = range.range.begin;
    if (!is_empty(range.range) || at != text.line_start(line_of(text, at)))
    {
        return range.range;
    }
    return OffsetRange{at, at.value == 0 ? forward_characters(text, at, single_step)
                                         : text.line_end(line_of(text, at))};
}

// 1 code point の大小の写し（決定 10・Issue #781）。写像は Unicode の簡単な写像の表の 1 つ
// （VimCase）で、写像の無い code point はそのまま。
[[nodiscard]] char32_t cased(char32_t value, VimOperator operation) noexcept
{
    switch (operation)
    {
    case VimOperator::toggle_case:
        return vim_toggled(value);
    case VimOperator::lower_case:
        return vim_to_lower(value);
    case VimOperator::upper_case:
        return vim_to_upper(value);
    case VimOperator::remove:
    case VimOperator::change:
    case VimOperator::yank:
    case VimOperator::shift_right:
    case VimOperator::shift_left:
    case VimOperator::comment:
        return value;
    }
    std::unreachable();
}
} // namespace

namespace detail
{
// Vim の 1 文字（ADR 0053）ごとに基底の code point だけを写し、続く結合文字はバイト列のまま残す
// （Vim の swapchar が見るのは基底の文字だけ・結合文字つきの é は É ＋結合文字になる）。
// 1 対多はここの 1 か所だけで、`gU` と VISUAL の `U` は `ß` を `SS` にする（Vim の swapchar の
// OP_UPPER の特別扱い・`~` `g~` `gu` は変えない・どちらも 2 バイト・Issue #990）。
[[nodiscard]] std::string cased_text(std::string_view text, VimOperator operation)
{
    constexpr char32_t sharp_s = U'ß';
    std::string result;
    result.reserve(text.size());
    Offset at{0};
    while (at.value < text.size())
    {
        const Offset end = vim_character_end(text, at);
        const Offset marks = next_code_point(text, at);
        const char32_t base = code_point_at(text, at);
        if (operation == VimOperator::upper_case && base == sharp_s)
        {
            result.append("SS");
        }
        else
        {
            append_utf8(result, cased(base, operation));
        }
        result.append(text.substr(marks.value, end.value - marks.value));
        at = end;
    }
    return result;
}

} // namespace detail

namespace
{
// 大小文字の後のキャレット（決定 10 の追補・#1170）。写像はバイト数を変える（`İ` → `i`・`ɐ` →
// `Ɐ`）ので、置き換える前の絶対の位置ではなく、置き換えた後の本文の行と桁で数える。Vim は
// oap->start を行とバイトの桁で持ち、置き換えた後の行で同じバイトの桁を行の最後の文字までに
// 詰め（check_cursor_col）、文字の途中なら頭へ寄せる（mb_adjust_cursor）（Vim 9.1 で実測）。
// 返すのは置き換えた本文（LF 換算）の中の位置を span.begin に足したもの（VimReplaceRange.caret）。
[[nodiscard]] Offset cased_caret(const TextBuffer &text, OffsetRange span, std::string_view body,
                                 Offset caret)
{
    if (caret.value <= span.begin.value || body.empty())
    {
        return caret;
    }
    const LineNumber line = line_of(text, caret);
    std::size_t start = 0;
    for (std::size_t passed = line_of(text, span.begin).value; passed < line.value; ++passed)
    {
        start = std::min(body.find('\n', start), body.size() - 1) + 1;
    }
    const std::size_t column =
        caret.value - std::max(text.line_start(line).value, span.begin.value);
    const std::string_view row = body.substr(start, body.find('\n', start) - start);
    if (row.empty())
    {
        return Offset{span.begin.value + start};
    }
    const Offset point = previous_code_point(row, Offset{std::min(column, row.size() - 1) + 1});
    return Offset{span.begin.value + start +
                  vim_character_start(row, vim_character_end(row, point)).value};
}
} // namespace

namespace detail
{
// 大小文字の置き換え（決定 10）。範囲は case_span の 1 本。本文は LF 換算で、controller が文書の
// 改行へ直して 1 Edit にする。u の戻り先は範囲の戻り先（行単位はキャレットと着地の小さい方・
// ないときは範囲の先頭・Vim の oap->start）で、キャレットはそれを置き換えた後の本文の行と桁へ
// 写した位置（cased_caret・#1170）。書き換える本文が空でも変更と
// して返す（`.` の記録に残り、キャレットは範囲の先頭へ・#1064）。どの文字も大小が変わらなければ
// （英字の無い範囲・既にその大小・空の行）、Vim の op_tilde は u_save だけして changed_* を呼ばない
// ので、本文を置き換えない空の置き換え（着地の位置に置く。`.` の記録は効果の種類で決まるので
// 種類は保つ）を返し、印は saved_only（ADR 0181 の決定 2）。
[[nodiscard]] VimStep case_changed(const VimState &state, const TextBuffer &text,
                                   const VimMotionRange &range, VimOperator operation)
{
    const OffsetRange span = case_span(text, range);
    const Offset caret = range.restore.value_or(range.range.begin);
    const std::string before =
        without_newline_carriage_returns(text.text_range(span.begin, span.end), text.line_ending());
    std::string body = cased_text(before, operation);
    const Offset landing = cased_caret(text, span, body, caret);
    VimState next = vim_resting_from(state, state.unnamed_register);
    if (body == before)
    {
        const Offset at = document_caret_after(span.begin, body, landing, text.line_ending());
        return change_noted(
            restored_at(VimStep{std::move(next),
                                VimReplaceRange{OffsetRange{at, at}, std::string{}, at,
                                                EditBoundary::separate, VimLineMarks::kept}},
                        caret),
            VimChange::saved_only);
    }
    return restored_at(
        VimStep{std::move(next), VimReplaceRange{span, std::move(body), landing,
                                                 EditBoundary::separate, VimLineMarks::kept}},
        caret);
}
} // namespace detail

namespace
{
// 行の字下げの桁（Tab と空白の表示の桁・Vim の get_indent）と、字下げのバイト数。数えは core の
// indent_cells と indent_bytes の 1 本ずつ（ADR 0193 の決定 7）。
[[nodiscard]] std::pair<std::size_t, std::size_t> indent_of(std::string_view line,
                                                            TabStop stop) noexcept
{
    return {indent_cells(line, stop), indent_bytes(line)};
}
} // namespace

namespace
{
// 'shiftround' の字下げの桁（Vim の shift_line の round）。今の桁を shiftwidth の倍数へ丸めてから
// 残りの回数ぶん動かす（`<` は端数があれば丸めが 1 段に数える）。左は 0 で止まる。
[[nodiscard]] std::optional<std::size_t> rounded_columns(std::size_t columns, ShiftBy shift,
                                                         std::size_t width) noexcept
{
    const auto [operation, amount] = shift;
    const std::size_t steps = columns / width;
    if (operation == VimOperator::shift_left)
    {
        const std::size_t moved = columns % width != 0 ? amount - single_step : amount;
        return (steps > moved ? steps - moved : 0) * width;
    }
    const std::size_t largest = std::numeric_limits<std::size_t>::max();
    if (amount > largest - steps || steps + amount > largest / width)
    {
        return std::nullopt;
    }
    return (steps + amount) * width;
}
} // namespace

namespace detail
{
std::optional<std::size_t> shifted_columns(std::size_t columns, ShiftBy shift,
                                           const VimIndent &indent) noexcept
{
    const std::size_t width = vim_shift_columns(indent);
    if (indent.shift_round)
    {
        return rounded_columns(columns, shift, width);
    }
    const auto [operation, amount] = shift;
    if (amount > (std::numeric_limits<std::size_t>::max() - columns) / width)
    {
        return std::nullopt;
    }
    const std::size_t moved = width * amount;
    if (operation == VimOperator::shift_left)
    {
        return columns < moved ? 0 : columns - moved;
    }
    return columns + moved;
}

// 1 行の字下げを動かして作り直す（決定 11・Vim の shift_line と set_indent・#2088）。空行は動かさ
// ない（Vim の op_shift）。作り直す字下げは vim_indent_text の 1 本（noexpandtab は tabstop ごとの
// Tab と残りの空白、expandtab は全部空白）。作った行が limit バイトを超えるなら、作る前に値なし
// （#1341・ADR 0159 の決定 7。NORMAL の `>>` も `<<` の expandtab も同じ道で断る）。
[[nodiscard]] std::optional<std::string> shifted_line(std::string_view line, ShiftBy shift,
                                                      const VimIndent &indent, std::size_t limit)
{
    if (line.empty())
    {
        return std::string{};
    }
    const auto [columns, bytes] = indent_of(line, indent.tab_stop);
    const auto moved = shifted_columns(columns, shift, indent);
    const std::size_t rest = line.size() - bytes;
    if (!moved.has_value() || vim_indent_size(moved.value(), indent) > limit ||
        rest > limit - vim_indent_size(moved.value(), indent))
    {
        return std::nullopt;
    }
    std::string result = vim_indent_text(moved.value(), indent);
    result.append(line.substr(bytes));
    return result;
}
} // namespace detail

namespace
{
// 置き換えた本文の最初の行の最初の非空白（Vim の beginline(BL_SOL | BL_FIX)）。空白だけの行は
// 最後の文字・空行は行頭。
[[nodiscard]] std::size_t first_line_first_non_blank(std::string_view body)
{
    const std::size_t index = indent_bytes(body);
    const bool at_line_end = index == body.size() || body.at(index) == '\n';
    return at_line_end && index > 0 ? previous_code_point(body, Offset{index}).value : index;
}
} // namespace

namespace detail
{
// noexpandtab で 1 行に足すのは多くとも shiftwidth × 回数 / tabstop + tabstop + 1 バイト（既定の
// shiftwidth と tabstop が 8 なら回数 + 9）で、動かす桁の数 + 1 も越えない（字下げは元の列より
// 動かす桁ぶんの空白を足した列より長くならない・大きな tabstop で断りすぎない）。行単位の `>`
// は回数ぶんの Tab しか増やさず、矩形の `>` は割った空白（1 バイト・多くとも tabstop 桁）を Tab と
// tabstop 未満の空白に作り直す（Vim の set_indent）。expandtab は shiftwidth × 回数 + 1
// バイト（shiftround は丸めで増やさない）。元の Tab を空白に開く分は行に依るので、作る道（shifted
// と shifted_block）が作りながら数える（#2088）。 `Vj999999999>` は 2 行に約 1 GB
// ずつの字下げを作るので、作る前に断る（#1341）。
[[nodiscard]] bool shift_fits(const VimEditorView &view, std::size_t lines, ShiftBy shift) noexcept
{
    const VimIndent &indent = view.indent;
    const auto [operation, amount] = shift;
    if (operation != VimOperator::shift_right)
    {
        return true;
    }
    const std::size_t width = vim_shift_columns(indent);
    if (amount > (std::numeric_limits<std::size_t>::max() - TabStop::highest) / width - single_step)
    {
        return false;
    }
    const std::size_t stop = indent.tab_stop.columns();
    const std::size_t moved = amount * width;
    const std::size_t growth =
        single_step + (indent.expand_tab ? moved : moved / stop + std::min(stop, moved));
    return fits_repeated(growth, lines, count_room(view.text, view.document_limit));
}

// VISUAL の `>` が覆う行の数で shift_fits を引く（#1341）。
[[nodiscard]] bool range_shift_fits(const VimEditorView &view, const VimMotionRange &range,
                                    ShiftBy shift) noexcept
{
    const TextBuffer &text = view.text;
    const std::size_t lines =
        last_covered_line(text, range).value - line_of(text, range.range.begin).value + single_step;
    return shift_fits(view, lines, shift);
}

// > < の置き換え（決定 11）。範囲が覆う行を 1 行ずつ作り直し、最初の行から最後の行の内容の終わり
// までを 1 つの置き換えにする（undo 1 単位）。キャレットは最初の行の最初の非空白、u の戻り先は
// 範囲の戻り先。
// 作り直した字下げが文書を増やす量は、文書の上限の残り（count_room）までにする（#1341・#2088）。
// 行ごとに、作る前に「元の行 + 残り」を上限として shifted_line に渡す（NORMAL の `>>` は
// 前の見積もりを通らないので、ここが確保の前の断り。expandtab は `<` でも元の Tab を空白に
// 開いて増える）。
[[nodiscard]] VimStep shifted(const VimState &state, const VimEditorView &view,
                              const VimMotionRange &range, ShiftBy shift)
{
    const TextBuffer &text = view.text;
    const LineNumber first = line_of(text, range.range.begin);
    const LineNumber last = last_covered_line(text, range);
    const std::size_t room = count_room(text, view.document_limit);
    std::size_t grown = 0;
    std::string body;
    for (std::size_t line = first.value; line <= last.value; ++line)
    {
        const std::string before = text.line_text(LineNumber{line});
        const auto moved = shifted_line(before, shift, view.indent, before.size() + (room - grown));
        if (!moved.has_value())
        {
            return failed(cancelled(state), VimRepeatFailure::too_large);
        }
        grown += moved.value().size() > before.size() ? moved.value().size() - before.size() : 0;
        if (line != first.value)
        {
            body.push_back('\n');
        }
        body += moved.value();
    }
    const OffsetRange span{text.line_start(first), text.line_end(last)};
    const Offset caret{span.begin.value + first_line_first_non_blank(body)};
    // Vim の op_shift は空の行と字下げの無い行の `<` でも changed_lines を呼ぶ（ADR 0181）。範囲が
    // 空（空の行だけ）でも changed で、controller が空の単位を積む。
    return change_noted(
        restored_at(VimStep{vim_resting_from(state, state.unnamed_register),
                            VimReplaceRange{span, std::move(body), caret, EditBoundary::separate,
                                            VimLineMarks::kept}},
                    range.restore.value_or(range.range.begin)),
        VimChange::changed);
}
} // namespace detail

namespace
{
// 1 つの code point が空白（Space か Tab）か。矩形の字下げが動かすのはこの 2 つだけ（Vim の
// VIM_ISWHITE）。
[[nodiscard]] bool is_blank(char32_t value) noexcept
{
    return value == U' ' || value == U'\t';
}

// 桁 `from` から `to` まで（どちらも 0 始まり）を埋める空白。noexpandtab は止まりを越えるたびに
// Tab、残りを空白（Vim の tabstop_fromto）。expandtab は全部空白（#2088・実測）。
[[nodiscard]] std::string blank_between(std::size_t from, std::size_t to, const VimIndent &indent)
{
    if (indent.expand_tab)
    {
        return std::string(to - from, ' ');
    }
    std::string blank;
    std::size_t at = from;
    while (at + indent.tab_stop.advance(at) <= to)
    {
        blank.push_back('\t');
        at += indent.tab_stop.advance(at);
    }
    blank.append(to - at, ' ');
    return blank;
}

// 行の中を桁を数えながら歩く位置（バイトと 0 始まりの桁）。
using BlockWalk = std::pair<std::size_t, std::size_t>;

// 1 文字進む。
[[nodiscard]] BlockWalk walked(std::string_view line, BlockWalk at, TabStop stop)
{
    const char32_t value = code_point_at(line, Offset{at.first});
    return {next_code_point(line, Offset{at.first}).value,
            at.second + column_advance(value, at.second, stop)};
}

// 空白の続く限り進む。
[[nodiscard]] BlockWalk past_blanks(std::string_view line, BlockWalk at, TabStop stop)
{
    while (at.first < line.size() && is_blank(code_point_at(line, Offset{at.first})))
    {
        at = walked(line, at, stop);
    }
    return at;
}

// 矩形の左の桁 `left`（0 始まり）より手前で終わる文字を歩き終えた位置と、その直前に続く空白の
// 始まり（空白で終わらなければ同じ位置）。端に掛かった文字は歩かない。
[[nodiscard]] std::pair<BlockWalk, BlockWalk> before_block(std::string_view line, std::size_t left,
                                                           TabStop stop)
{
    BlockWalk at{0, 0};
    BlockWalk run = at;
    while (at.first < line.size())
    {
        const BlockWalk next = walked(line, at, stop);
        if (next.second > left)
        {
            break;
        }
        if (!is_blank(code_point_at(line, Offset{at.first})))
        {
            run = next;
        }
        at = next;
    }
    return {at, run};
}

// `>` の 1 行（Vim の shift_block の右）。矩形の左の桁の直前に続く空白（端に掛かった Tab も）から
// 後ろの空白までをまとめ、shiftwidth × 回数を足した幅で作り直す。全角が端に掛かればその前に、桁 0
// から数えた shiftwidth × 回数の空白を入れる（固定 Vim は多バイト文字を割らずに ws_vcol を 0 に
// する・#1042 で実測）。
// 矩形の `>` の幅（shiftwidth × 回数）と、空白を作り直す字下げの値（#2088・#2463）。
using BlockShift = std::pair<std::size_t, VimIndent>;

[[nodiscard]] VimBlockEdit right_shifted(std::string_view line, Offset start, std::size_t left,
                                         const BlockShift &shift)
{
    const auto &[width, indent] = shift;
    const auto [at, run] = before_block(line, left, indent.tab_stop);
    if (at.first < line.size() && at.second < left &&
        !is_blank(code_point_at(line, Offset{at.first})))
    {
        const Offset before{start.value + at.first};
        return VimBlockEdit{OffsetRange{before, before}, blank_between(0, width, indent)};
    }
    const BlockWalk text = past_blanks(line, at, indent.tab_stop);
    const std::size_t total = width + text.second - run.second;
    return VimBlockEdit{
        OffsetRange{Offset{start.value + run.first}, Offset{start.value + text.first}},
        blank_between(run.second, run.second + total, indent)};
}

// 矩形の `>` の置き換えが文書を増やす量（作った空白 − 置き換えた範囲）。
[[nodiscard]] std::size_t block_growth(const VimBlockEdit &edit) noexcept
{
    const std::size_t removed = edit.range.end.value - edit.range.begin.value;
    return edit.utf8.size() > removed ? edit.utf8.size() - removed : 0;
}

// `<` の 1 行（Vim の shift_block の左）。矩形の左の桁から続く空白の幅だけ（多くても shiftwidth ×
// 回数）左へ寄せる。端に掛かった文字（Tab も全角も）は空白に割れ、手前の空白は Tab のまま残る
// （実測）。動かなければ空。
[[nodiscard]] std::optional<VimBlockEdit> left_shifted(std::string_view line, Offset start,
                                                       std::size_t left, const BlockShift &shift)
{
    const auto &[width, indent] = shift;
    const TabStop stop = indent.tab_stop;
    const BlockWalk at = before_block(line, left, stop).first;
    const bool straddles = at.first < line.size() && at.second < left;
    const BlockWalk text = past_blanks(line, straddles ? walked(line, at, stop) : at, stop);
    const std::size_t space = text.second > left ? text.second - left : 0;
    if (space == 0)
    {
        return std::nullopt;
    }
    const std::size_t destination = text.second - std::min(space, width);
    BlockWalk kept = straddles ? at : BlockWalk{at.first, left};
    while (kept.first < text.first && walked(line, kept, stop).second <= destination)
    {
        kept = walked(line, kept, stop);
    }
    return VimBlockEdit{
        OffsetRange{Offset{start.value + kept.first}, Offset{start.value + text.first}},
        std::string(destination - kept.second, ' ')};
}
// 矩形の `>` `<` の行ごとの置き換え。空行と左の桁に届かない行は飛ばす（Vim の op_shift は空行を
// 飛ばす・実測）。`>` が増やした分が文書の上限の残りを超えたら値なし（#1341・#2088）。
[[nodiscard]] std::optional<std::vector<VimBlockEdit>>
block_shift_edits(const VimEditorView &view, const VimBlockRange &block, ShiftBy shift)
{
    const bool right = shift.first == VimOperator::shift_right;
    const std::size_t left = block.left.value - single_step;
    const BlockShift moved{vim_shift_columns(view.indent) * shift.second, view.indent};
    const std::size_t room = count_room(view.text, view.document_limit);
    std::size_t grown = 0;
    std::vector<VimBlockEdit> edits;
    for (std::size_t index = 0; index < block.lines.size(); ++index)
    {
        const LineNumber number{block.first.value + index};
        const std::string line = view.text.line_text(number);
        if (line.empty() || left > virtual_width(line, view.text.tab_stop()))
        {
            continue;
        }
        const Offset start = view.text.line_start(number);
        auto edit = right ? std::optional{right_shifted(line, start, left, moved)}
                          : left_shifted(line, start, left, moved);
        if (edit.has_value())
        {
            grown += block_growth(edit.value());
            edits.push_back(std::move(edit).value());
        }
        if (grown > room)
        {
            return std::nullopt;
        }
    }
    return edits;
}
} // namespace

namespace detail
{
// 矩形の `>` `<`（ADR 0035 の追補 #1042・ADR 0015 の決定 11）。行の頭ではなく矩形の左の桁から
// 字下げを動かし、左の桁に届かない行は飛ばす。キャレットも u の戻り先も矩形の左上（実測）。
// 'shiftround' は効かない（Vim の shift_block は丸めない・#2088 の実測）。expandtab は作り直す
// 空白を全部空白にし、増えた分を文書の上限の残りまでにする。
[[nodiscard]] VimStep shifted_block(const VimState &state, const VimEditorView &view, ShiftBy shift)
{
    const std::size_t step = vim_shift_columns(view.indent);
    if (shift.second >
        std::numeric_limits<std::size_t>::max() / step / view.indent.tab_stop.columns())
    {
        return failed(cancelled(state), VimRepeatFailure::too_large);
    }
    const VimBlockRange block = block_of(state, view);
    auto edits = shift_fits(view, block.lines.size(), shift) ? block_shift_edits(view, block, shift)
                                                             : std::nullopt;
    if (!edits.has_value())
    {
        return failed(cancelled(state), VimRepeatFailure::too_large);
    }
    const Offset caret = block.lines.front().range.begin;
    // 動いた行が無くても Vim の op_shift は changed_lines を呼ぶ（ADR 0181）。
    return change_noted(restored_at(VimStep{vim_resting_from(state, state.unnamed_register),
                                            VimReplaceBlock{std::move(edits).value(), caret}},
                                    caret),
                        VimChange::changed);
}
} // namespace detail

namespace
{
// 行の最後から数えたバイト（無ければ 0）。J の空白の規則が見るのは ASCII の空白・Tab・`.` `?` `!`
// だけで、多バイト文字のバイトは 0x80 以上なのでどれにも当たらない（Vim の endcurr1 / endcurr2）。
[[nodiscard]] char byte_from_end(std::string_view part, std::size_t back) noexcept
{
    return part.size() > back ? part.at(part.size() - back - single_step) : '\0';
}

// J がつなぐ所に入れる空白の数（決定 9・Vim の do_join）。次の行の内容（先頭の空白を落とした後）が
// 空か `)` で始まるか、ここまでの本文が空か、前の行が Tab で終わるときは入れない。前の行が空白で
// 終わるときは足さない。sentence（'joinspaces'・Vim 9.1 の既定はオン・D178）で前の行が `.` `?`
// `!` で終わる（空白の手前を見る）なら 1 つ足す。文の終わりの空白を決めるのはこの 1 本（#2367）。
[[nodiscard]] std::size_t join_spaces(std::string_view body, std::string_view previous,
                                      std::string_view next, VimJoinSpacing spacing) noexcept
{
    char last = byte_from_end(previous, 0);
    if (next.empty() || next.front() == ')' || body.empty() || last == '\t')
    {
        return 0;
    }
    std::size_t spaces = 0;
    if (last == ' ')
    {
        last = byte_from_end(previous, single_step);
    }
    else
    {
        ++spaces;
    }
    const bool sentence_end = last == '.' || last == '?' || last == '!';
    return spacing == VimJoinSpacing::sentence && sentence_end ? spaces + single_step : spaces;
}
} // namespace

namespace detail
{
VimJoinSpacing join_spacing(const VimState &state, bool inserts_space) noexcept
{
    if (!inserts_space)
    {
        return VimJoinSpacing::none;
    }
    return state.joinspaces ? VimJoinSpacing::sentence : VimJoinSpacing::word;
}

// J と gJ（決定 9）。キャレットの行から回数の行（最小 2）をつなぐ。回数が本文の末尾を越えるとき、
// 2 行なら失敗し、3 行以上なら最後の行まで（Vim の nv_join）。J は次の行の先頭の空白を落として
// join_spaces の空白を入れ、gJ は何も落とさず入れない。キャレットは最後につないだ所（入れた空白の
// 始まり・行の外なら最後の文字・Vim の do_join）。レジスタは書かない。u の戻り先は押したときの
// キャレット（controller の既定）。
[[nodiscard]] VimStep joined(const VimState &state, const VimEditorView &view, bool inserts_space)
{
    const TextBuffer &text = view.text;
    const LineNumber first = line_of(text, view.selection.caret);
    std::size_t count = std::max<std::size_t>(count_of(state.count), 2);
    const std::size_t remaining = text.line_count() - first.value + single_step;
    if (count > remaining)
    {
        if (count <= 2)
        {
            return failed(cancelled(state), VimRepeatFailure::not_moved);
        }
        count = remaining;
    }
    return lines_joined(state, text, JoinedLines{first, LineNumber{first.value + count - 1}},
                        inserts_space);
}

// first から last までの行（2 行以上・どちらも本文の中）をつないだ 1 行と、最後につないだ所（入れた
// 空白の始まり・行の外なら最後の文字）。つなぐ規則の 1 本で、NORMAL と VISUAL の `J` `gJ` と Ex の
// `:j`（`:g` の中も・#2193）が共用する。
[[nodiscard]] JoinedText joined_text(const TextBuffer &text, JoinedLines lines,
                                     VimJoinSpacing spacing)
{
    const auto [first, last] = lines;
    std::string previous = text.line_text(first);
    std::string body = previous;
    std::size_t joint = 0;
    for (std::size_t line = first.value + single_step; line <= last.value; ++line)
    {
        std::string part = text.line_text(LineNumber{line});
        std::size_t spaces = 0;
        if (spacing != VimJoinSpacing::none)
        {
            part.erase(0, indent_of(part, text.tab_stop()).second);
            spaces = join_spaces(body, previous, part, spacing);
        }
        joint = body.size();
        body.append(spaces, ' ');
        body += part;
        previous = std::move(part);
    }
    if (joint == body.size() && joint > 0)
    {
        joint = previous_code_point(body, Offset{joint}).value;
    }
    return JoinedText{std::move(body), joint};
}

// first から last までの行をつなぐ 1 歩。NORMAL の `J` `gJ` と VISUAL の `J` `gJ`（#1417）と Ex の
// `:j`（#2193）が共用する。
[[nodiscard]] VimStep lines_joined(const VimState &state, const TextBuffer &text, JoinedLines lines,
                                   bool inserts_space)
{
    auto [body, joint] = joined_text(text, lines, join_spacing(state, inserts_space));
    const OffsetRange span{text.line_start(lines.first), text.line_end(lines.second)};
    return VimStep{vim_resting_from(state, state.unnamed_register),
                   VimReplaceRange{span, std::move(body), Offset{span.begin.value + joint},
                                   EditBoundary::separate, VimLineMarks::shifted}};
}
} // namespace detail

namespace
{
// 'whichwrap' に `~` があるときの `~` の終わり（#2213・Vim の n_swapchar）。1 回ごとに文字を
// 1 つ進み（空行の上なら次の行の頭へ・Vim の inc_cursor）、行の内容の終わりに着いたら次の行の頭へ
// 移る。最終行の内容の終わりに着いたらそこで止まる。
[[nodiscard]] Offset wrapped_swap_end(const TextBuffer &text, Offset caret, std::size_t count)
{
    const std::size_t last = text.line_count();
    Offset at = caret;
    for (std::size_t step = 0; step < count; ++step)
    {
        const LineNumber from = line_of(text, at);
        if (at != text.line_end(from))
        {
            at = forward_characters(text, at, single_step);
        }
        else if (from.value < last)
        {
            at = text.line_start(LineNumber{from.value + 1});
        }
        const LineNumber line = line_of(text, at);
        if (at != text.line_end(line))
        {
            continue;
        }
        if (line.value >= last)
        {
            break;
        }
        at = text.line_start(LineNumber{line.value + 1});
    }
    return at;
}
} // namespace

namespace detail
{
// `~`（決定 10・tildeop off）。キャレットから回数の文字（結合文字ごと）を反転し、行末で止まる。
// キャレットは反転した次の文字（行の外なら最後の文字・Vim の n_swapchar）。空行は失敗。
// 'whichwrap' に `~` があれば行末で次の行の頭へ移って続け、空行も失敗しない（#2213）。
// 着地は書き換えた後の本文の位置で数える（`İ` → `i` は 2 バイトが 1 バイトになる・#990）。
[[nodiscard]] VimStep swapped_characters(const VimState &state, const VimEditorView &view)
{
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const bool wraps = vim_wraps(view.whichwrap, VimWrapKey::tilde);
    const LineNumber line = line_of(text, caret);
    if (text.line_start(line) == text.line_end(line) && !wraps)
    {
        return failed(cancelled(state), VimRepeatFailure::not_moved);
    }
    const Offset end = wraps ? wrapped_swap_end(text, caret, count_of(state.count))
                             : forward_characters(text, caret, count_of(state.count));
    const std::string before = text.text_range(caret, end);
    std::string body = cased_text(before, VimOperator::toggle_case);
    // 行の内容の終わりに着いたら最後の文字へ戻す。INSERT の `Ctrl-o` の命令を待つ間は Vim の
    // check_cursor_col が行末（NUL）を許すので戻さない（ADR 0182 の決定 2・`$i<C-o>~`）。空行の
    // 頭（'whichwrap' の `~` で移った先）は戻さない。
    const LineNumber end_line = line_of(text, end);
    const bool past_content = end == text.line_end(end_line) && end != text.line_start(end_line) &&
                              !vim_insert_paused(state);
    const std::size_t landed =
        past_content ? vim_character_start(body, Offset{body.size()}).value : body.size();
    const Offset landing{caret.value + landed};
    // 大小の変わる文字が無ければ Vim の n_swapchar は u_save だけ（did_change が偽・ADR 0181）。
    if (body == before)
    {
        return change_noted(
            VimStep{vim_resting_from(state, state.unnamed_register),
                    VimReplaceRange{OffsetRange{landing, landing}, std::string{}, landing,
                                    EditBoundary::separate, VimLineMarks::kept}},
            VimChange::saved_only);
    }
    return VimStep{vim_resting_from(state, state.unnamed_register),
                   VimReplaceRange{OffsetRange{caret, end}, std::move(body), landing,
                                   EditBoundary::separate, VimLineMarks::kept}};
}

// いま効かせるオペレータ。保留が無ければ「消す」＝ x が通る道（x は保留を立てずにここへ来る）。
[[nodiscard]] VimOperator operation_of(const VimState &state) noexcept
{
    return state.pending.has_value() ? state.pending.value().operation : VimOperator::remove;
}

[[nodiscard]] VimStep performed(const VimState &state, const VimEditorView &view, Offset caret,
                                const VimMotionRange &range)
{
    const TextBuffer &text = view.text;
    switch (operation_of(state))
    {
    case VimOperator::remove:
        return removed(state, view, range);
    case VimOperator::change:
        return detail::empty_removal_noted(changed(state, view, range), text, range,
                                           VimOperator::change);
    case VimOperator::yank:
        return yanked(state, text, caret, range);
    case VimOperator::toggle_case:
    case VimOperator::lower_case:
    case VimOperator::upper_case:
        return case_changed(state, text, range, operation_of(state));
    case VimOperator::shift_right:
    case VimOperator::shift_left:
        return shifted(state, view, range, ShiftBy{operation_of(state), single_step});
    case VimOperator::comment:
        return commented(
            state, view,
            CommentedLines{line_of(text, range.range.begin), last_covered_line(text, range)},
            range.restore.value_or(range.range.begin));
    }
    std::unreachable();
}

[[nodiscard]] VimState finished_input_wait(const VimState &state)
{
    VimState next = state;
    next.count = std::nullopt;
    next.pending = std::nullopt;
    next.input_wait = std::nullopt;
    next.selected_register = std::nullopt;
    next.easy_motion = std::nullopt;
    return next;
}
} // namespace detail

namespace
{
[[nodiscard]] VimState recorded_character_search(const VimState &state, VimCharacterSearch search,
                                                 VimCharacterSearchInvocation invocation)
{
    VimState next = state;
    next.input_wait = std::nullopt;
    if (invocation == VimCharacterSearchInvocation::first)
    {
        next.last_character_search = search;
    }
    return next;
}

[[nodiscard]] VimMotionRange character_search_range(const TextBuffer &text, Offset caret,
                                                    Offset destination, VimCharacterSearchKind kind)
{
    if (searches_forward(kind))
    {
        return characters_between(caret, inclusive_end(text, destination));
    }
    return characters_between(destination, caret);
}

[[nodiscard]] VimStep moved_by_character_search(const VimState &state, const VimEditorView &view,
                                                Offset destination)
{
    VimState next = finished_input_wait(state);
    next.wanted_column = VimWantedColumn{
        VimColumnWish::at_column,
        detail::landed_column(view.text, state.mode, view.selection.anchor, destination)};
    switch (state.mode)
    {
    case VimMode::normal:
    case VimMode::insert:
        return VimStep{std::move(next), VimMoveTo{destination}};
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        return VimStep{std::move(next), VimSelect{Selection{view.selection.anchor, destination}}};
    }
    std::unreachable();
}
} // namespace

namespace detail
{
[[nodiscard]] VimStep completed_character_search(const VimState &state, const VimEditorView &view,
                                                 VimCharacterSearch search,
                                                 VimCharacterSearchInvocation invocation)
{
    const VimState recorded = recorded_character_search(state, search, invocation);
    const auto destination = character_search_position(view, recorded, search, invocation);
    if (!destination.has_value())
    {
        return failed(VimStep{finished_input_wait(recorded), VimNoEffect{}},
                      VimRepeatFailure::not_found);
    }
    if (recorded.pending.has_value())
    {
        return performed(recorded, view, view.selection.caret,
                         character_search_range(view.text, view.selection.caret,
                                                destination.value(), search.kind));
    }
    return moved_by_character_search(recorded, view, destination.value());
}

[[nodiscard]] VimStep started_character_search(const VimState &state, VimCharacterSearchKind kind)
{
    VimState next = state;
    next.input_wait = VimInputWait{kind};
    return VimStep{std::move(next), VimNoEffect{}};
}

[[nodiscard]] VimStep started_prefix(const VimState &state, VimPrefix prefix)
{
    VimState next = state;
    next.input_wait = VimInputWait{prefix};
    return VimStep{std::move(next), VimNoEffect{}};
}
} // namespace detail

namespace
{
// オペレータ保留中と VISUAL の i / a（ADR 0031 の決定 1）。次の鍵まで待つだけで本文は動かない。
[[nodiscard]] VimStep started_text_object(const VimState &state, VimTextObjectScope scope)
{
    VimState next = state;
    next.input_wait = VimInputWait{scope};
    return VimStep{std::move(next), VimNoEffect{}};
}
} // namespace

namespace detail
{
[[nodiscard]] VimStep text_object_action(const VimState &state, VimAction action)
{
    return started_text_object(state, action == VimAction::insert_before
                                          ? VimTextObjectScope::inner
                                          : VimTextObjectScope::around);
}

[[nodiscard]] VimStep repeated_character_search(const VimState &state, const VimEditorView &view,
                                                VimAction action)
{
    if (!state.last_character_search.has_value())
    {
        return failed(VimStep{finished_input_wait(state), VimNoEffect{}},
                      VimRepeatFailure::refused);
    }
    VimCharacterSearch search = state.last_character_search.value();
    if (action == VimAction::repeat_character_search_opposite)
    {
        search.kind = opposite(search.kind);
    }
    return completed_character_search(state, view, search, VimCharacterSearchInvocation::repeat);
}
} // namespace detail

namespace
{
// cw cW の特例（Vim の nv_wordcmd）。語の上（非空白）では ce cE の範囲になり、空白の上は
// dw dW と同じ。
[[nodiscard]] VimMotion motion_for_change(const TextBuffer &text, Offset caret,
                                          VimOperator operation, VimMotion motion)
{
    const bool word_motion = motion == VimMotion::next_word || motion == VimMotion::next_big_word;
    if (operation != VimOperator::change || !word_motion || !word_under_caret(text, caret))
    {
        return motion;
    }
    return motion == VimMotion::next_word ? VimMotion::word_end_for_change
                                          : VimMotion::big_word_end_for_change;
}

// 行単位の移動の範囲の戻り先（ADR 0052 の決定 8）。先頭行にあるのはキャレットと着地の小さい方
// で、その位置で Vim は保存する（`dk` は着地の桁・`dj` はキャレットの桁）。
[[nodiscard]] VimMotionRange landed(const VimEditorView &view, const VimState &state,
                                    VimMotion motion, VimMotionRange range)
{
    if (range.kind == VimRegisterKind::lines)
    {
        const Offset destination = moved_by(view, state, motion);
        const Offset caret = view.selection.caret;
        range.restore = destination.value < caret.value ? destination : caret;
    }
    return range;
}

// 範囲にならなかったオペレータ。移動が失敗つきで動いていたら（回数の途中で本文の先頭に当たった
// b B ge gE）Vim と同じくキャレットだけ着地へ動かし、オペレータは打ち消す（Issue #224）。
[[nodiscard]] VimStep cancelled_at_landing(const VimState &state, const VimEditorView &view,
                                           VimMotion motion)
{
    const VimMotionLanding landing = landing_of(view, state, motion);
    if (landing.failure.has_value() && landing.offset != view.selection.caret)
    {
        return motion_step(state, view, motion);
    }
    return failed(cancelled(state), VimRepeatFailure::not_moved);
}
} // namespace

namespace
{
// yy Y y_ の y が置くキャレット（Vim の nv_lineop は cursor_down(count1 - 1) で最後の行の欲しい列へ
// 動き、do_pending_operator が動く前の位置と早い方へ置く・Issue #1294）。下へ動く回数つきの着地は
// 下の行なので必ず後ろで、動く前のキャレットが残る。1 行なら同じ行の欲しい列が着地。
[[nodiscard]] Offset line_yank_from(const TextBuffer &text, const VimState &state, Offset caret,
                                    std::size_t count)
{
    if (count != single_step)
    {
        return caret;
    }
    return operator_start(caret, caret_on_line(text, wanted_column_of(text, state, caret),
                                               line_of(text, caret), VimMode::normal));
}
} // namespace

namespace detail
{
[[nodiscard]] VimStep operated(const VimState &state, const VimEditorView &view, VimMotion motion)
{
    const VimOperator operation = operation_of(state);
    const VimMotion wanted = motion_for_change(view.text, view.selection.caret, operation, motion);
    const auto range =
        motion_range(view, wanted, resolved_motion_count(state, view.text, wanted), operation);
    if (!range.has_value())
    {
        return cancelled_at_landing(state, view, wanted);
    }
    // 行単位の y は移動の前の位置と着地の早い方へ着く（operator_start）。上へ動いた移動と、同じ行の
    // 手前に着く移動（`$ygg` `j$yG` `$y'a`）は着地の桁: `-` gg G H M L 'a は最初の非空白、`k` は
    // 欲しい列を保つ（Issue #411 / #965 / #1065・ADR 0015 の追補）。下へ動いた y と同じ行の後ろに
    // 着く y は動く前のキャレットのまま（バイトの桁・#1294）。
    // `_` は y の下ではカーソルを動かさない（Vim の nv_lineop は OP_YANK で beginline を呼ばない・
    // `j$y_` は `$` のまま）ので、同じ行の最初の非空白を着地として比べない（決定 13）。着地は yy と
    // 同じ欲しい列（line_yank_from）。exclusive が行単位に変わった `jyb` も同じ（範囲は変えた後で
    // 見る）。y 以外のオペレータは caret を読まない。
    const VimMotionRange operated_range =
        keeps_the_line_break(view.text, range.value(), wanted, operation)
            ? column_one_yank(view.text, range.value())
            : adjusted_for_exclusive(view.text, landed(view, state, wanted, range.value()), wanted);
    Offset yanked_from = view.selection.caret;
    if (operation == VimOperator::yank && operated_range.kind == VimRegisterKind::lines)
    {
        yanked_from = wanted == VimMotion::first_non_blank_below
                          ? line_yank_from(view.text, state, view.selection.caret,
                                           resolved_motion_count(state, view.text, wanted))
                          : operator_start(view.selection.caret, moved_by(view, state, wanted));
    }
    // 飛ぶ移動はオペレータの後ろでも前の位置を置く（Vim の setpcmark・ADR 0152 の決定 4）。
    return jumped_by(performed(state, view, yanked_from, operated_range), view, wanted);
}

// オペレータを自分の回数といっしょに保留する（決定 1）。積んだ回数はここで移る。
[[nodiscard]] VimStep pending_operator(const VimState &state, VimOperator operation)
{
    VimState next = state;
    next.count = std::nullopt;
    next.pending = VimPendingOperator{operation, state.count};
    next.input_wait = std::nullopt;
    return VimStep{std::move(next), VimNoEffect{}};
}

// dd cc yy と Y。自分の行から count-1 行下まで。保留を立ててから 1 本の performed に流す。
[[nodiscard]] VimStep operated_on_lines(const VimState &state, const VimEditorView &view,
                                        VimOperator operation)
{
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    auto range = lines_below(text, line_of(text, caret), resolved_count(state) - single_step);
    if (!range.has_value())
    {
        return failed(cancelled(state), VimRepeatFailure::not_moved);
    }
    // 着地は範囲の最後の行の最初の非空白。1 行ならキャレットと着地の小さい方（ADR 0052 の決定 8）。
    const Offset landing = vim_first_non_blank(text, range.value().range.end);
    range.value().restore = landing.value < caret.value ? landing : caret;
    VimState with = state;
    with.pending = VimPendingOperator{operation, std::nullopt};
    return performed(with, view, line_yank_from(text, state, caret, resolved_count(state)),
                     range.value());
}

// D と C。d$ / c$ と同じ経路（決定 6）。回数は $ が受け取る（2D が 2 行ぶんになる）。
[[nodiscard]] VimStep operated_to_line_end(const VimState &state, const VimEditorView &view,
                                           VimOperator operation)
{
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    VimState with = state;
    with.pending = VimPendingOperator{operation, std::nullopt};
    const auto range = to_line_end(text, caret, resolved_count(with), VimMotion::line_end);
    if (!range.has_value())
    {
        return failed(cancelled(state), VimRepeatFailure::not_moved);
    }
    return performed(with, view, caret, range.value());
}

// `ga` と `Ctrl-G` の歩に 1 行の知らせを頼む効果を添える（#2193 の段 2）。ほかの表示だけの鍵は
// 歩のまま。回数は読まない（Vim の `{count}Ctrl-G` のフルパスの形は持たない）。
[[nodiscard]] VimStep viewed(VimStep step, VimAction action)
{
    if (action == VimAction::show_character)
    {
        step.effect = VimViewCommand{ExViewVerb::ascii};
    }
    else if (action == VimAction::show_file)
    {
        step.effect = VimViewCommand{ExViewVerb::file};
    }
    return step;
}

// `8g8`（#1617 のレビュー M1・Vim の nv_g_cmd の '8'）。回数がちょうど 8 なら Vim
// は不正なバイト列を 探し、見つからなければ鳴る。Nib の本文はいつも正しい UTF-8 なので必ず鳴る。
[[nodiscard]] bool finds_illegal_byte(const VimState &state, VimAction action) noexcept
{
    constexpr std::size_t illegal_search_count = 8;
    const auto count = combined_count(state);
    return action == VimAction::show_character_bytes && count.has_value() &&
           count.value().value == illegal_search_count;
}

// 表示だけの `g` の鍵の NORMAL とオペレータ待ち（VimActionGroup::display）。NORMAL
// は回数とレジスタの 指定を消すだけで失敗にしない（`gax` の `x` が効く）。オペレータ待ちは、Vim の
// nv_g_cmd が動かずに 返った後の do_pending_operator
// と同じく、キャレットの上の空の範囲にオペレータを効かせる（`dga` は 何も消さず、`cga` は INSERT
// へ、`yga` は空を yank し、`>ga` は行を字下げする・`0` を 0 桁目で 打ったのと同じ道・実測）。
[[nodiscard]] VimStep displayed(const VimState &state, const VimEditorView &view, VimAction action)
{
    if (finds_illegal_byte(state, action))
    {
        return failed(cancelled(state), VimRepeatFailure::refused);
    }
    if (!state.pending.has_value())
    {
        return viewed(cancelled(state), action);
    }
    // オペレータの後ろの `Ctrl-G` は Vim の checkclearop（打ち消して鳴る・#2193 の段 2）。
    if (action == VimAction::show_file)
    {
        return failed(cancelled(state), VimRepeatFailure::refused);
    }
    const Offset caret = view.selection.caret;
    return performed(state, view, caret, characters_between(caret, caret));
}
} // namespace detail
} // namespace nenenib::core
