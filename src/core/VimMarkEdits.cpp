#include "VimMarkEdits.hpp"

#include "LineNumber.hpp"
#include "VimCaret.hpp"
#include "VimJumpList.hpp"
#include "VimJumpLists.hpp"
#include "VimLastVisual.hpp"
#include "VimMarkShift.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::core
{
namespace
{
constexpr std::size_t one_line = 1;

[[nodiscard]] std::optional<std::size_t> named_index(char32_t name) noexcept
{
    if (name < U'a' || name > U'z')
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(name - U'a');
}

// Vim の setmark_pos が受けるが、この版が持たない名前（ADR 0152 の限界）。
[[nodiscard]] bool kept_unset(char32_t name) noexcept
{
    const bool upper = name >= U'A' && name <= U'Z';
    const bool digit = name >= U'0' && name <= U'9';
    return upper || digit || name == U'"' || name == U'[' || name == U']' || name == U'<' ||
           name == U'>';
}

[[nodiscard]] bool is_context(char32_t name) noexcept
{
    return name == U'\'' || name == U'`';
}

// 走査は自前で書く（STL の検索は core の外へ memchr を出す・ARC-003）。
[[nodiscard]] std::size_t newlines_in(std::string_view text) noexcept
{
    std::size_t count = 0;
    for (const char byte : text)
    {
        count += static_cast<std::size_t>(byte == '\n');
    }
    return count;
}

[[nodiscard]] bool blank_only(std::string_view text) noexcept
{
    for (const char byte : text)
    {
        if (byte != ' ' && byte != '\t')
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool ends_with_newline(std::string_view text) noexcept
{
    return !text.empty() && text.back() == '\n';
}

// 改行で始まるか（LF と CRLF）。
[[nodiscard]] bool starts_with_newline(std::string_view text) noexcept
{
    return text.starts_with('\n') || text.starts_with("\r\n");
}

[[nodiscard]] LineNumber line_after(LineNumber line, std::size_t amount) noexcept
{
    return LineNumber{line.value + amount};
}

[[nodiscard]] LineNumber line_before(LineNumber line, std::size_t amount) noexcept
{
    return LineNumber{line.value - amount};
}

// 消した本文と入れた本文の共通の頭と尾を除いた編集（行を丸ごと書き直す J gJ の置換を、改行と
// 字下げだけの削除として読むため）。キャレットの戻り先は使わない。
[[nodiscard]] Edit narrowed(const Edit &edit)
{
    const std::string_view removed = edit.removed;
    const std::string_view inserted = edit.inserted;
    std::size_t head = 0;
    while (head < removed.size() && head < inserted.size() && removed[head] == inserted[head])
    {
        ++head;
    }
    std::size_t tail = 0;
    while (tail < removed.size() - head && tail < inserted.size() - head &&
           removed[removed.size() - tail - 1] == inserted[inserted.size() - tail - 1])
    {
        ++tail;
    }
    return Edit{Offset{edit.at.value + head},
                std::string{removed.substr(head, removed.size() - head - tail)},
                std::string{inserted.substr(head, inserted.size() - head - tail)}, edit.restore};
}

// J gJ（1 つの改行と次の行の字下げだけを消した）か。edit は narrowed の後。
[[nodiscard]] bool joins(const TextBuffer &before, const Edit &edit)
{
    const LineNumber first = before.position_of(edit.at).line;
    const Offset end{edit.at.value + edit.removed.size()};
    return newlines_in(edit.removed) == one_line && first.value < before.line_count() &&
           edit.at == before.line_end(first) &&
           blank_only(before.text_range(before.line_start(LineNumber{first.value + 1}), end));
}

[[nodiscard]] bool within(LineNumber line, LineNumber first, LineNumber last) noexcept
{
    return line.value >= first.value && line.value <= last.value;
}
} // namespace

VimMarkPosition vim_mark_position_of(const TextBuffer &text, Offset at)
{
    const LineNumber line = text.position_of(at).line;
    return VimMarkPosition{line, at.value - text.line_start(line).value};
}

std::optional<Offset> vim_mark_offset(const TextBuffer &text, const VimMarkPosition &position)
{
    if (position.line.value < one_line || position.line.value > text.line_count())
    {
        return std::nullopt;
    }
    return vim_line_and_column(text, position.line, position.byte);
}

std::optional<Selection> vim_last_visual_selection(const TextBuffer &text,
                                                   const VimLastVisual &visual)
{
    const auto anchor = vim_mark_offset(text, visual.anchor);
    if (!anchor.has_value())
    {
        return std::nullopt;
    }
    const LineNumber line{std::min(visual.caret.line.value, text.line_count())};
    return Selection{anchor.value(), vim_line_and_column(text, line, visual.caret.byte)};
}

std::expected<VimMarkPosition, VimRepeatFailure> vim_mark_named(const VimMarks &marks,
                                                                char32_t name)
{
    std::optional<VimMarkPosition> mark;
    if (const auto index = named_index(name))
    {
        mark = marks.named.at(index.value());
    }
    else if (is_context(name))
    {
        mark = marks.previous_context;
    }
    else if (name == U'.')
    {
        mark = marks.last_change;
    }
    else if (name == U'^')
    {
        // INSERT を最後に抜けた位置（Vim の getmark_buf_fnum の '^' は b_last_insert・#1448）。
        // 書くのは Esc の insert_left の 1 本で、`gi` と同じ値を読む。`m^` は Vim の setmark_pos
        // が受けないので vim_mark_set は断ったまま。
        mark = marks.last_insert;
    }
    else
    {
        return std::unexpected(VimRepeatFailure::refused);
    }
    if (!mark.has_value())
    {
        return std::unexpected(VimRepeatFailure::not_found);
    }
    return mark.value();
}

std::expected<VimMarks, VimRepeatFailure> vim_mark_set(const VimMarks &marks, char32_t name,
                                                       const VimMarkPosition &at)
{
    VimMarks next = marks;
    if (const auto index = named_index(name))
    {
        next.named.at(index.value()) = at;
        return next;
    }
    if (is_context(name))
    {
        // `m'` は動かなくても残す（Vim の setmark_pos が w_prev_pcmark も同じ値にする）。ジャンプの
        // 列にも積む（setmark_pos は setpcmark を呼ぶ・#1037）。
        next.previous_context = at;
        next.prior_context = std::nullopt;
        next.jumps = vim_jump_appended(marks.jumps, at);
        return next;
    }
    if (kept_unset(name))
    {
        return next;
    }
    return std::unexpected(VimRepeatFailure::refused);
}

VimMarks vim_marks_opened(const VimMarkPosition &at)
{
    // `'` は必ず置けるので、失敗の枝は来ない（来ても空のマークで始める）。
    return vim_mark_set(VimMarks{}, U'\'', at).value_or(VimMarks{});
}

VimMarks vim_marks_jumped(const VimMarks &marks, const VimMarkPosition &from)
{
    VimMarks next = marks;
    next.prior_context = marks.previous_context;
    next.previous_context = from;
    next.jumps = vim_jump_appended(marks.jumps, from);
    return next;
}

VimMarks vim_marks_checked(const VimMarks &marks, const VimMarkPosition &caret)
{
    VimMarks next = marks;
    if (marks.prior_context.has_value() &&
        (!marks.previous_context.has_value() || marks.previous_context.value() == caret))
    {
        next.previous_context = marks.prior_context;
    }
    next.prior_context = std::nullopt;
    return next;
}

namespace
{
// 行を消す削除の形（決定 6）。行単位の削除（dd・行の先頭から改行まで）、本文の全体、最後の行までの
// 削除（最終行の dd・行の内容の終わりから本文の末尾まで）、行単位の変更（cj・最後の行の内容の
// 終わりまで）。どれでもなければ文字単位の削除で、最後の行の残りが最初の行へつながる。
[[nodiscard]] VimMarkShift removed_shape(const TextBuffer &before, const Edit &edit,
                                         VimMarkShift shift)
{
    const Offset end{edit.at.value + edit.removed.size()};
    const bool from_start = edit.at == before.line_start(shift.first);
    const bool to_size = end.value == before.size_bytes();
    if (from_start && end == before.line_start(shift.last))
    {
        shift.gone_first = shift.first;
        shift.merges = false;
        return shift;
    }
    if (from_start && shift.first.value == one_line && to_size)
    {
        shift.gone_first = shift.first;
        shift.gone_last = shift.last;
        shift.merges = false;
        return shift;
    }
    if ((edit.at == before.line_end(shift.first) && to_size) ||
        (from_start && end == before.line_end(shift.last)))
    {
        shift.gone_last = shift.last;
        shift.merges = false;
        return shift;
    }
    // J gJ（改行と字下げだけの削除）はつないだ位置へ自然に写す。
    shift.joined = joins(before, edit);
    return shift;
}

[[nodiscard]] VimMarkShift shift_of(const TextBuffer &before, const Edit &edit)
{
    const std::size_t removed_lines = newlines_in(edit.removed);
    const LineNumber first = before.position_of(edit.at).line;
    const LineNumber last = line_after(first, removed_lines);
    const Offset end{edit.at.value + edit.removed.size()};
    VimMarkShift shift{first,
                       last,
                       line_after(first, one_line),
                       line_before(last, one_line),
                       removed_lines > 0,
                       false,
                       edit.at.value - before.line_start(first).value,
                       end.value - before.line_start(last).value,
                       edit.inserted.size(),
                       removed_lines,
                       newlines_in(edit.inserted),
                       false};
    if (removed_lines > 0)
    {
        shift = removed_shape(before, edit, shift);
    }
    // 行の先頭へ改行で終わる本文を入れたら（P O・行の置き換え）その行のマークも押し下げる。
    const bool whole_lines = shift.gone_first == first && !shift.merges;
    shift.pushes_first = edit.at == before.line_start(first) && ends_with_newline(edit.inserted) &&
                         (removed_lines == 0 || whole_lines);
    return shift;
}

// 消した行の後ろのマーク。last の残りは first へつなぎ、下の行は消した行数ぶん上げる。
[[nodiscard]] VimMarkPosition lifted(VimMarkPosition at, const VimMarkShift &shift)
{
    if (shift.removed_lines == 0)
    {
        return at;
    }
    if (shift.merges && at.line == shift.last)
    {
        // J gJ は自然な位置、文字単位の削除は Vim の op_delete と同じに桁へ残りの長さを足す。
        const std::size_t kept = at.byte > shift.end_byte ? at.byte - shift.end_byte : 0;
        return VimMarkPosition{shift.first, shift.joined
                                                ? shift.at_byte + shift.inserted_bytes + kept
                                                : shift.at_byte + at.byte};
    }
    if (at.line.value > shift.first.value)
    {
        at.line = line_before(at.line, shift.removed_lines);
    }
    return at;
}

// 挿入した行の下になるマークを押し下げる。
[[nodiscard]] VimMarkPosition pushed_down(VimMarkPosition at, const VimMarkShift &shift)
{
    const bool pushed =
        at.line.value > shift.first.value || (shift.pushes_first && at.line == shift.first);
    if (shift.inserted_lines > 0 && pushed)
    {
        at.line = line_after(at.line, shift.inserted_lines);
    }
    return at;
}

[[nodiscard]] bool gone(const VimMarkPosition &mark, const VimMarkShift &shift) noexcept
{
    return shift.removed_lines > 0 && within(mark.line, shift.gone_first, shift.gone_last);
}

[[nodiscard]] std::optional<VimMarkPosition> shifted(const std::optional<VimMarkPosition> &mark,
                                                     const VimMarkShift &shift)
{
    if (!mark.has_value() || gone(mark.value(), shift))
    {
        return std::nullopt;
    }
    return pushed_down(lifted(mark.value(), shift), shift);
}

// 前の選択の端（ADR 0018 の追補・#1039・Vim の one_adjust_nodel）。消えた行の端は消さずに消えた
// 範囲の最初の行へ寄せ、桁はそのまま。文字単位の削除の中の行は、Vim が残りの行とつなぐのと同じに
// 最後の行の端として最初の行へつなぐ。最終行を消すと端が本文の外に残り、`gv` が失敗する（実測）。
[[nodiscard]] VimMarkPosition kept_end(VimMarkPosition mark, const VimMarkShift &shift)
{
    if (!gone(mark, shift))
    {
        return pushed_down(lifted(mark, shift), shift);
    }
    if (shift.merges)
    {
        mark.line = shift.last;
        return pushed_down(lifted(mark, shift), shift);
    }
    mark.line = shift.gone_first;
    return pushed_down(mark, shift);
}

[[nodiscard]] std::optional<VimLastVisual> kept_visual(const std::optional<VimLastVisual> &visual,
                                                       const VimMarkShift &shift)
{
    if (!visual.has_value())
    {
        return std::nullopt;
    }
    VimLastVisual next = visual.value();
    next.anchor = kept_end(next.anchor, shift);
    next.caret = kept_end(next.caret, shift);
    return next;
}

// ジャンプの列と変更の列の位置（#1037）。前の選択の端と同じ kept_end で直す（Vim の
// one_adjust_nodel）。
void keep_list(VimJumpList &list, const VimMarkShift &shift)
{
    for (std::size_t at = 0; at < list.count; ++at)
    {
        list.entries.at(at) = kept_end(list.entries.at(at), shift);
    }
}

// 行の形 shift をマークの全部に当てる（Vim の mark_adjust の 1 回）。
void shift_marks(VimMarks &marks, const VimMarkShift &shift)
{
    for (auto &mark : marks.named)
    {
        mark = shifted(mark, shift);
    }
    marks.previous_context = shifted(marks.previous_context, shift);
    marks.prior_context = shifted(marks.prior_context, shift);
    marks.last_change = shifted(marks.last_change, shift);
    marks.last_insert = shifted(marks.last_insert, shift);
    marks.last_visual = kept_visual(marks.last_visual, shift);
    keep_list(marks.jumps, shift);
    keep_list(marks.changes, shift);
}

// marks_adjusted の中身をその場で当てる（marks_block_adjusted が編集ごとにマークの全部を写さない
// ため・#2243）。
void adjust_marks(VimMarks &marks, const TextBuffer &before, const Edit &given)
{
    // 改行の無い編集（打鍵の大半）は行をずらさない。
    if (newlines_in(given.removed) == 0 && newlines_in(given.inserted) == 0)
    {
        return;
    }
    // 頭と尾を除くのは消した本文と入れた本文の両方があるとき（J gJ の置換）だけで、貼り付けと
    // 削除は写さずにそのまま読む。
    std::optional<Edit> store;
    const Edit &edit =
        given.removed.empty() || given.inserted.empty() ? given : store.emplace(narrowed(given));
    if (newlines_in(edit.removed) == 0 && newlines_in(edit.inserted) == 0)
    {
        return;
    }
    shift_marks(marks, shift_of(before, edit));
}
} // namespace

// 挿入した行は、行の先頭へ改行で終わる本文を入れたら（P O）その行から下、ほかは下の行だけを
// 動かす（i<CR> は分けた行のマークを動かさない）。
VimMarks marks_adjusted(const VimMarks &marks, const TextBuffer &before, const Edit &given)
{
    VimMarks next = marks;
    adjust_marks(next, before, given);
    return next;
}

VimMarks marks_lines_dropped(const VimMarks &marks, LineNumber first, LineNumber last,
                             std::size_t lifted)
{
    VimMarks next = marks;
    if (lifted == 0)
    {
        return next;
    }
    shift_marks(next,
                VimMarkShift{first, last, first, last, false, false, 0, 0, 0, lifted, 0, false});
    return next;
}

VimMarks marks_block_adjusted(const VimMarks &marks, const TextBuffer &before,
                              std::span<const VimBlockEdit> edits)
{
    // 下の行から通すと、まだ通していない上の行の位置は編集の前の本文のまま読める。改行の無い編集は
    // マークを動かさないので、編集を組まずに飛ばす。
    VimMarks next = marks;
    for (auto edit = edits.rbegin(); edit != edits.rend(); ++edit)
    {
        const OffsetRange &range = edit->range;
        std::string removed = before.text_range(range.begin, range.end);
        if (newlines_in(removed) == 0 && newlines_in(edit->utf8) == 0)
        {
            continue;
        }
        adjust_marks(next, before, Edit{range.begin, std::move(removed), edit->utf8, range.begin});
    }
    return next;
}

namespace
{
// One position moved with its line (marks_relined).
[[nodiscard]] VimMarkPosition relined_position(VimMarkPosition at, LineNumber first,
                                               std::span<const std::size_t> relined) noexcept
{
    if (at.line.value >= first.value && at.line.value - first.value < relined.size())
    {
        at.line = LineNumber{relined[at.line.value - first.value]};
    }
    return at;
}

[[nodiscard]] std::optional<VimMarkPosition>
relined_mark(const std::optional<VimMarkPosition> &mark, LineNumber first,
             std::span<const std::size_t> relined) noexcept
{
    return mark.has_value() ? std::optional{relined_position(mark.value(), first, relined)}
                            : std::nullopt;
}

[[nodiscard]] VimJumpList relined_list(VimJumpList list, LineNumber first,
                                       std::span<const std::size_t> relined) noexcept
{
    for (std::size_t at = 0; at < list.count; ++at)
    {
        list.entries.at(at) = relined_position(list.entries.at(at), first, relined);
    }
    return list;
}
} // namespace

VimMarks marks_relined(const VimMarks &marks, LineNumber first,
                       std::span<const std::size_t> relined)
{
    VimMarks next = marks;
    for (auto &mark : next.named)
    {
        mark = relined_mark(mark, first, relined);
    }
    next.previous_context = relined_mark(marks.previous_context, first, relined);
    next.prior_context = relined_mark(marks.prior_context, first, relined);
    next.last_change = relined_mark(marks.last_change, first, relined);
    next.last_insert = relined_mark(marks.last_insert, first, relined);
    if (next.last_visual.has_value())
    {
        VimLastVisual &visual = next.last_visual.value();
        visual.anchor = relined_position(visual.anchor, first, relined);
        visual.caret = relined_position(visual.caret, first, relined);
    }
    next.jumps = relined_list(marks.jumps, first, relined);
    next.changes = relined_list(marks.changes, first, relined);
    return next;
}

VimMarkPosition vim_last_change_of(const TextBuffer &before, const Edit &edit)
{
    const LineNumber first = before.position_of(edit.at).line;
    const bool at_line_end = edit.at == before.line_end(first);
    // 最後の行までを消した（最終行の dd）・行の下へ行を足した（o・最終行の下の p）は、Vim の
    // changed_lines と同じに次の行の行頭（消したなら本文の外で、`'.` は E19 になる）。
    const bool removed_below = at_line_end && starts_with_newline(edit.removed) &&
                               edit.inserted.empty() &&
                               edit.at.value + edit.removed.size() == before.size_bytes();
    const bool appended_below =
        at_line_end && edit.removed.empty() && starts_with_newline(edit.inserted);
    // J gJ は Vim の do_join が消した次の行の行頭（del_lines の changed_lines）。
    const bool joined =
        newlines_in(edit.removed) > 0 &&
        (edit.removed.empty() || edit.inserted.empty() ? joins(before, edit)
                                                       : joins(before, narrowed(edit)));
    if (removed_below || appended_below || joined)
    {
        return VimMarkPosition{line_after(first, one_line), 0};
    }
    return VimMarkPosition{first, edit.at.value - before.line_start(first).value};
}
} // namespace nenenib::core
