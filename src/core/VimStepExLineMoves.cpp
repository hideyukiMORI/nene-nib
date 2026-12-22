// 行を動かす・写す・つなぐ・ずらす・貼る Ex（`:m` `:t` `:co` `:j` `:>` `:<` `:pu`）と、`:g` の中の
// `:m` `:t` `:j` `:>` `:<`（#2193 の段 1）。範囲の解き方・報せ・状態の止まり方は `:d` `:y`
// （VimStepExLines.cpp）と同じ道を使い、本文は 1 回の効果（undo 1 単位）で変える。
#include "VimStepDetail.hpp"

#include "ExAddress.hpp"
#include "ExAddressBase.hpp"
#include "ExLineVerb.hpp"
#include "ExLinesRequest.hpp"
#include "ExReadRequest.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimMarkEdits.hpp"
#include "VimMarkPosition.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
using detail::context_marked;
using detail::count_room;
using detail::ex_landing_column;
using detail::ex_lines_resolved;
using detail::ex_lines_resolved_from_zero;
using detail::ex_noticed;
using detail::ex_rested;
using detail::ExLineSpan;
using detail::ShiftBy;
using detail::written_bytes;

// 'report' の既定（Vim の p_report）。これを超える行数のときだけ報せる。
constexpr std::size_t report_lines = 2;

[[nodiscard]] VimSearchNotice notice_of(VimSearchNoticeKind kind, std::string pattern = {})
{
    return VimSearchNotice{kind, std::move(pattern), std::nullopt};
}

[[nodiscard]] VimSearchNotice counted_notice(VimSearchNoticeKind kind, std::size_t count,
                                             std::string pattern = {})
{
    VimSearchNotice notice = notice_of(kind, std::move(pattern));
    notice.count = count;
    return notice;
}

[[nodiscard]] VimStep refused(const VimState &state, VimSearchNoticeKind kind,
                              std::string pattern = {})
{
    return ex_noticed(state, notice_of(kind, std::move(pattern)), VimRepeatFailure::refused);
}

// 文書の上限を超える編集（`:t` `:pu` `:>`・#1341 と同じ断り方）。
[[nodiscard]] VimStep too_large(const VimState &state)
{
    return detail::failed(VimStep{ex_rested(state), VimNoEffect{}}, VimRepeatFailure::too_large);
}

// 行の最初の非空白（Vim の beginline(BL_WHITE | BL_FIX)）の文書の位置。
[[nodiscard]] Offset landing_of(const TextBuffer &text, std::size_t line)
{
    const LineNumber number{line};
    return Offset{text.line_start(number).value + ex_landing_column(text.line_text(number))};
}

// 範囲と回数（`:> 3` `:j 3`）の行（`:d` と同じ・最後の行から回数の行・本文の終わりまで）。
[[nodiscard]] ExLineSpan counted_span(ExLineSpan span, std::size_t count,
                                      std::size_t total) noexcept
{
    return ExLineSpan{span.second, span.second + std::min(count - 1, total - span.second)};
}

// 行の頭の文書の位置。
[[nodiscard]] Offset head_of(const TextBuffer &text, std::size_t line)
{
    return text.line_start(LineNumber{line});
}

// キャレットのバイトの桁を別の行に置いた位置（Vim は桁を保ち check_cursor_col が行の最後の文字と
// 文字の頭へ寄せる）。
[[nodiscard]] Offset kept_column(const TextBuffer &text, std::size_t line, Offset caret)
{
    const std::size_t wanted = caret.value - text.line_start(text.line_containing(caret)).value;
    const std::string body = text.line_text(LineNumber{line});
    std::size_t at = 0;
    while (at < body.size())
    {
        const std::size_t next = vim_character_end(body, Offset{at}).value;
        if (next > wanted || next >= body.size())
        {
            break;
        }
        at = next;
    }
    return Offset{text.line_start(LineNumber{line}).value + at};
}

// 行の列を LF でつないだ本文と、index 番目の行の本文の中の頭。
[[nodiscard]] std::pair<std::string, std::size_t>
lines_body(const TextBuffer &text, std::span<const std::size_t> order, std::size_t index)
{
    std::string body;
    std::size_t start = 0;
    for (std::size_t at = 0; at < order.size(); ++at)
    {
        if (at > 0)
        {
            body.push_back('\n');
        }
        if (at == index)
        {
            start = body.size();
        }
        body += text.line_text(LineNumber{order[at]});
    }
    return {std::move(body), start};
}

// 続いた行（order の最小から order の数だけ）を order の順に並べ直す 1 歩（`:m` と `:g` の `:m0`
// `:m$`・Vim の do_move）。view
// のマークは行に付いて動く（mark_adjust・marks_relined）。キャレットは landed
// 行目（並べた後）の最初の非空白。
[[nodiscard]] VimStep rearranged(const VimState &state, const VimEditorView &view,
                                 std::span<const std::size_t> order, std::size_t landed)
{
    const TextBuffer &text = view.text;
    const std::size_t top = std::ranges::min(order);
    const std::size_t bottom = top + order.size() - 1;
    auto [body, start] = lines_body(text, order, landed - top);
    std::vector<std::size_t> relined(order.size());
    for (std::size_t at = 0; at < order.size(); ++at)
    {
        relined[order[at] - top] = top + at;
    }
    const OffsetRange range{text.line_start(LineNumber{top}), text.line_end(LineNumber{bottom})};
    const Offset caret{range.begin.value + start +
                       ex_landing_column(text.line_text(LineNumber{order[landed - top]}))};
    VimStep step{ex_rested(state), VimReplaceRange{range, std::move(body), caret,
                                                   EditBoundary::separate, VimLineMarks::kept}};
    step.marks = marks_relined(*view.marks, LineNumber{top}, relined);
    return step;
}

// 動かす範囲の上と下から行き先までの並び（下へなら first..last の下の行が先・上へなら後）。
[[nodiscard]] std::vector<std::size_t> moved_order(ExLineSpan span, std::size_t dest)
{
    const auto [first, last] = span;
    std::vector<std::size_t> order;
    const auto push = [&order](std::size_t from, std::size_t to)
    {
        for (std::size_t line = from; line <= to; ++line)
        {
            order.push_back(line);
        }
    };
    if (dest > last)
    {
        push(last + 1, dest);
        push(first, last);
        return order;
    }
    push(first, last);
    push(dest + 1, first - 1);
    return order;
}

// u_save が覚えた塊（上の行の番号と、u が戻す行の数）。新しい順に並べる。
using UndoBlock = std::pair<std::size_t, std::size_t>;

// u が塊を戻した後のキャレット（Vim の u_undoredo・#2193 のレビュー m2 m3）。塊を新しい順に、まだ
// 決めた行より上の塊だけを見て、命令の前のキャレットの行（uh_cursor）が塊の頭から「戻す行の数 + 1」
// までにあればそこ、無ければ戻す行のある塊の頭の次の行（戻す行の無い塊は、最後の塊でほかに決めて
// いないときだけ）。行は本文の終わりで止め、命令の前の行のすぐ下なら 1 つ上げる。命令の前の行なら
// 桁を保ち、ほかは最初の非空白。戻す行と消す行の両方を持つ塊（行を照らす形）は `:m` `:t` に無い。
[[nodiscard]] bool keeps_caret(UndoBlock block, std::size_t caret) noexcept
{
    return caret >= block.first && caret - block.first <= block.second + 1;
}

// 塊が行を決め直すか（まだ決めた行より上で、キャレットを残すか、戻す行があるか、最後の塊で
// ほかに決めていないか）。
[[nodiscard]] bool block_decides(UndoBlock block, std::optional<std::size_t> chosen,
                                 std::size_t caret, bool last) noexcept
{
    if (chosen.has_value() && block.first >= chosen.value())
    {
        return false;
    }
    return keeps_caret(block, caret) || block.second > 0 || (last && !chosen.has_value());
}

[[nodiscard]] std::size_t undone_line(std::span<const UndoBlock> newest_first, std::size_t caret)
{
    std::optional<std::size_t> chosen;
    std::size_t line = 1;
    for (std::size_t at = 0; at < newest_first.size(); ++at)
    {
        const UndoBlock block = newest_first[at];
        if (block_decides(block, chosen, caret, at + 1 == newest_first.size()))
        {
            line = keeps_caret(block, caret) ? caret : block.first + 1;
            chosen = line - 1;
        }
    }
    return line;
}

[[nodiscard]] Offset undo_caret(const VimEditorView &view, std::span<const UndoBlock> newest_first)
{
    const std::size_t caret = view.text.line_containing(view.selection.caret).value;
    std::size_t line = std::min(undone_line(newest_first, caret), view.text.line_count());
    if (line > 1 && caret + 1 == line)
    {
        line = caret;
    }
    return line == caret ? view.selection.caret : landing_of(view.text, line);
}

// `:[range]m {address}`（Vim の do_move）。行き先が範囲の中は E134、動かない行き先（範囲のすぐ
// 上と最後の行）は本文を変えずにキャレットだけを最後の行へ置く。
[[nodiscard]] VimStep moved_lines(const VimState &state, const VimEditorView &view, ExLineSpan span,
                                  std::size_t dest)
{
    const auto [first, last] = span;
    if (dest >= first && dest < last)
    {
        return refused(state, VimSearchNoticeKind::move_into_itself);
    }
    if (dest + 1 == first || dest == last)
    {
        return VimStep{ex_rested(state), VimMoveTo{landing_of(view.text, last)}};
    }
    const std::size_t lines = last - first + 1;
    const std::size_t landed = dest > last ? dest : dest + lines;
    const std::vector<std::size_t> order = moved_order(span, dest);
    VimStep step = rearranged(state, view, order, landed);
    // Vim の do_move の 2 つの u_save: 行き先の下へ写す (dest, dest + 1) と、元の行を消す
    // (first + extra - 1, ...)（上へ動かしたなら写した行の分だけ下がる）。
    const std::size_t extra = dest < first ? lines : 0;
    const std::array<UndoBlock, 2> blocks{UndoBlock{first + extra - 1, lines}, UndoBlock{dest, 0}};
    step.restore = undo_caret(view, blocks);
    if (lines > report_lines)
    {
        step.notice = counted_notice(VimSearchNoticeKind::lines_moved, lines);
    }
    return step;
}

// `:[range]t {address}`（Vim の ex_copy）。行き先の行の下へ写し、キャレットは写した最後の行の最初の
// 非空白。
[[nodiscard]] VimStep copied_lines(const VimState &state, const VimEditorView &view,
                                   ExLineSpan span, std::size_t dest)
{
    const TextBuffer &text = view.text;
    const auto [first, last] = span;
    const std::size_t lines = last - first + 1;
    std::vector<std::size_t> order(lines);
    for (std::size_t at = 0; at < lines; ++at)
    {
        order[at] = first + at;
    }
    auto [body, start] = lines_body(text, order, lines - 1);
    const Offset at = dest == 0 ? Offset{0} : text.line_end(LineNumber{dest});
    std::string utf8 = dest == 0 ? body + '\n' : '\n' + body;
    start += dest == 0 ? 0 : 1;
    if (written_bytes(utf8, text) > count_room(text, view.document_limit))
    {
        return too_large(state);
    }
    const Offset caret{at.value + start + ex_landing_column(text.line_text(LineNumber{last}))};
    VimStep step{ex_rested(state), VimInsertAt{at, std::move(utf8), caret, EditBoundary::separate}};
    // Vim の ex_copy の u_save(n, n + 1) の 1 つの塊。
    const std::array<UndoBlock, 1> blocks{UndoBlock{dest, 0}};
    step.restore = undo_caret(view, blocks);
    if (lines > report_lines)
    {
        step.notice = counted_notice(VimSearchNoticeKind::more_lines, lines);
    }
    return step;
}

// `:[line]r {file}`（Vim の ex_read の readfile・#2320）。読んだ行を行き先の行の下（0 は 1 行目の
// 上）へ入れ、キャレットは入れた最初の行の最初の非空白（Vim の readfile は Ex モードの外では
// from + 1 の行へ beginline・-es の oracle は最後の行へ置くので fixture にしない）。u の戻り先は
// `:t` と同じ 1 つの塊 (dest, dest + 1)（実測・窓の Vim）。body は LF でつないだ行（最後の改行は
// 落とした・空の 1 行もある）。
[[nodiscard]] VimStep read_lines(const VimState &state, const VimEditorView &view, std::size_t dest,
                                 std::string_view body)
{
    const TextBuffer &text = view.text;
    const Offset at = dest == 0 ? Offset{0} : text.line_end(LineNumber{dest});
    std::string utf8 = dest == 0 ? std::string{body} + '\n' : '\n' + std::string{body};
    if (written_bytes(utf8, text) > count_room(text, view.document_limit))
    {
        return too_large(state);
    }
    const std::size_t first_end = std::min(body.find('\n'), body.size());
    const Offset caret{at.value + (dest == 0 ? 0 : 1) +
                       ex_landing_column(body.substr(0, first_end))};
    VimStep step{ex_rested(state), VimInsertAt{at, std::move(utf8), caret, EditBoundary::separate}};
    const std::array<UndoBlock, 1> blocks{UndoBlock{dest, 0}};
    // `:r` は u_save の前にキャレットを動かさない（`:t` は行き先へ動かす）ので、塊 (dest, dest + 1)
    // にキャレットの行が入るときだけキャレットを残し、それ以外は塊の下の行（本文の外なら最後の
    // 行）の最初の非空白へ戻る（`:$r` の後の u を窓の Vim で実測）。
    const std::size_t caret_line = text.line_containing(view.selection.caret).value;
    const std::size_t below = std::min(undone_line(blocks, caret_line), text.line_count());
    step.restore = below == caret_line ? view.selection.caret : landing_of(text, below);
    return step;
}

// `:j` のつなぐ範囲（Vim の ex_join）。同じ行の 1 つだけなら、番地が 2 つ（回数も 1 つに数える）は
// 何もせず、最後の行は鳴らして止め、ほかは次の行までをつなぐ。値なしはつながない。
[[nodiscard]] std::optional<ExLineSpan> join_span(ExLineSpan span, std::size_t addresses,
                                                  std::size_t total) noexcept
{
    if (span.first != span.second)
    {
        return span;
    }
    if (addresses >= 2 || span.second == total)
    {
        return std::nullopt;
    }
    return ExLineSpan{span.first, span.first + 1};
}

// 行をつないだ 1 行の置き換え（`J`
// と同じ規則・joined_text）。キャレットはつないだ行の最初の非空白。
[[nodiscard]] VimStep join_effect(const VimState &state, const TextBuffer &text, ExLineSpan span,
                                  bool inserts_space)
{
    auto [body, joint] =
        detail::joined_text(text, {LineNumber{span.first}, LineNumber{span.second}},
                            detail::join_spacing(state, inserts_space));
    const OffsetRange range{text.line_start(LineNumber{span.first}),
                            text.line_end(LineNumber{span.second})};
    const Offset caret{range.begin.value + ex_landing_column(body)};
    return VimStep{ex_rested(state),
                   VimReplaceRange{range, std::move(body), caret, EditBoundary::separate,
                                   VimLineMarks::shifted}};
}

// `:[range]j[!] [count]`。u の戻り先はつなぐ最初の行の、キャレットの桁（Vim は u_save
// の前に行だけを 動かす・実測）。
[[nodiscard]] VimStep joined_lines(const VimState &state, const VimEditorView &view,
                                   const ExLinesRequest &request, ExLineSpan span)
{
    const TextBuffer &text = view.text;
    std::size_t addresses = request.range.has_value() ? request.range.value().addresses.size() : 0;
    if (request.count.has_value())
    {
        if (request.count.value() == 0)
        {
            return refused(state, VimSearchNoticeKind::positive_count);
        }
        span = counted_span(span, request.count.value(), text.line_count());
        ++addresses;
    }
    const Offset kept = kept_column(text, span.first, view.selection.caret);
    const auto joined = join_span(span, addresses, text.line_count());
    if (!joined.has_value())
    {
        VimStep step{ex_rested(state), VimMoveTo{kept}};
        return addresses >= 2 ? step : detail::failed(std::move(step), VimRepeatFailure::refused);
    }
    VimStep step = join_effect(state, text, joined.value(), !request.bang);
    step.restore = kept;
    return step;
}

// 1 行を amount 段ずらした本文（Vim の shift_line）。上限を超えるなら値なし。
[[nodiscard]] std::optional<std::string> line_shifted(const VimEditorView &view, std::size_t line,
                                                      ShiftBy shift, std::size_t &room)
{
    const std::string before = view.text.line_text(LineNumber{line});
    auto moved = detail::shifted_line(before, shift, view.indent, before.size() + room);
    if (moved.has_value() && moved.value().size() > before.size())
    {
        room -= moved.value().size() - before.size();
    }
    return moved;
}

[[nodiscard]] ShiftBy shift_of(const ExLinesRequest &request, std::size_t times) noexcept
{
    return ShiftBy{request.verb == ExLineVerb::shift_right ? VimOperator::shift_right
                                                           : VimOperator::shift_left,
                   request.amount * times};
}

[[nodiscard]] VimSearchNotice shift_notice(const ExLinesRequest &request, std::size_t lines)
{
    VimSearchNotice notice = counted_notice(VimSearchNoticeKind::lines_shifted, lines,
                                            request.verb == ExLineVerb::shift_right ? ">" : "<");
    notice.lines = request.amount;
    return notice;
}

// `:[range]> [count]`（Vim の ex_operators の op_shift）。キャレットは最後の行の最初の非空白、u の
// 戻り先は最初の行の最初の非空白、`''` を置く（Vim は setpcmark の後に beginline）。
[[nodiscard]] VimStep shifted_lines(const VimState &state, const VimEditorView &view,
                                    const ExLinesRequest &request, ExLineSpan chunk)
{
    const TextBuffer &text = view.text;
    const auto [first, last] = chunk;
    const ShiftBy shift = shift_of(request, 1);
    if (!detail::shift_fits(view, last - first + 1, shift))
    {
        return too_large(state);
    }
    std::size_t room = count_room(text, view.document_limit);
    std::string body;
    std::size_t start = 0;
    for (std::size_t line = first; line <= last; ++line)
    {
        const auto moved = line_shifted(view, line, shift, room);
        if (!moved.has_value())
        {
            return too_large(state);
        }
        body += line == first ? "" : "\n";
        start = body.size();
        body += moved.value();
    }
    const OffsetRange range{text.line_start(LineNumber{first}), text.line_end(LineNumber{last})};
    const Offset caret{range.begin.value + start +
                       ex_landing_column(std::string_view{body}.substr(start))};
    VimStep step{ex_rested(state), VimReplaceRange{range, std::move(body), caret,
                                                   EditBoundary::separate, VimLineMarks::kept}};
    step.restore = landing_of(text, first);
    step.change = VimChangeMark{VimChange::changed, std::nullopt};
    if (last - first + 1 > report_lines)
    {
        step.notice = shift_notice(request, last - first + 1);
    }
    return context_marked(std::move(step), view);
}
} // namespace

// ------------------------------------------------ `:g` の中（Vim の global_exe
// は当たった行ごとに命令を 流す）。Nib は選んだ行から答えを閉じた形で作り、本文を 1
// 回の効果で変える。`''` は `:g` が 1 回 置き（setpcmark）、u
// の戻り先は最初に本文を変えた命令の戻り先（キャレットはその行の頭）。
namespace
{
// edits（上から・重ならない）を写した後の本文で、original（どの編集の中でもない）が来る位置。
[[nodiscard]] Offset after_edits(const TextBuffer &text, std::span<const VimBlockEdit> edits,
                                 Offset original)
{
    std::size_t at = original.value;
    for (const VimBlockEdit &edit : edits)
    {
        if (edit.range.end.value > original.value)
        {
            break;
        }
        at = at + written_bytes(edit.utf8, text) - (edit.range.end.value - edit.range.begin.value);
    }
    return Offset{at};
}

// 最後の編集の本文の prefix バイト（LF）の後の位置（文書の改行で数える）。edits
// は空でない（呼ぶ側が 空の列を先に返す）。
[[nodiscard]] Offset inside_last_edit(const TextBuffer &text, std::span<const VimBlockEdit> edits,
                                      std::size_t prefix)
{
    const VimBlockEdit &last = edits.back();
    const Offset begin = after_edits(text, edits.first(edits.size() - 1), last.range.begin);
    return Offset{begin.value + written_bytes(std::string_view{last.utf8}.substr(0, prefix), text)};
}

[[nodiscard]] VimStep block_step(const VimState &state, std::vector<VimBlockEdit> edits,
                                 Offset caret, VimMarkPosition last_change)
{
    return VimStep{ex_rested(state), VimReplaceBlock{std::move(edits), caret, last_change}};
}

// `:g/{pat}/t` が足した行の報せ（Vim の global_exe の最後の msgmore・'report' を超えるときだけ・
// #2193 のレビュー m6）。
[[nodiscard]] VimStep copied_noticed(VimStep step, std::size_t lines)
{
    if (lines > report_lines)
    {
        step.notice = counted_notice(VimSearchNoticeKind::more_lines, lines);
    }
    return step;
}

// 選んだ行と、範囲 [first, last] の残りの行（上から）。
void unmarked_appended(std::vector<std::size_t> &order, std::span<const std::size_t> marked,
                       ExLineSpan span)
{
    std::size_t next = 0;
    for (std::size_t line = span.first; line <= span.second; ++line)
    {
        while (next < marked.size() && marked[next] < line)
        {
            ++next;
        }
        if (next == marked.size() || marked[next] != line)
        {
            order.push_back(line);
        }
    }
}

// 選んだ行を先頭へ逆順に（to_top）、または終わりへ順に並べた、動く行の並び。
[[nodiscard]] std::vector<std::size_t> edge_order(std::span<const std::size_t> marked, bool to_top,
                                                  std::size_t total)
{
    std::vector<std::size_t> order;
    if (to_top)
    {
        order.assign(marked.rbegin(), marked.rend());
        unmarked_appended(order, marked, ExLineSpan{1, marked.back()});
        return order;
    }
    unmarked_appended(order, marked, ExLineSpan{marked.front(), total});
    order.insert(order.end(), marked.begin(), marked.end());
    return order;
}

// `:g/{pat}/m0` と `:g/{pat}/m$`（行き先が先頭なら選んだ行が逆順に上へ、終わりなら順に下へ並ぶ）と
// `:g/{pat}/m.`（動かない・キャレットは最後の行）。
[[nodiscard]] VimStep global_moved(const VimState &state, const VimEditorView &view,
                                   std::span<const std::size_t> marked, ExAddressBase base)
{
    const TextBuffer &text = view.text;
    const std::size_t total = text.line_count();
    const bool to_top = base == ExAddressBase::number;
    const std::size_t still = to_top ? 1 : total;
    if (base == ExAddressBase::current || (marked.size() == 1 && marked.front() == still))
    {
        return context_marked(
            VimStep{ex_rested(state), VimMoveTo{landing_of(text, to_top ? 1 : marked.back())}},
            view);
    }
    const VimMarks jumped =
        vim_marks_jumped(*view.marks, vim_mark_position_of(text, view.selection.caret));
    VimEditorView placed = view;
    placed.marks = &jumped;
    VimStep step = rearranged(state, placed, edge_order(marked, to_top, total), to_top ? 1 : total);
    const std::size_t first = to_top && marked.front() == 1 ? marked[1] : marked.front();
    step.restore = head_of(text, first);
    return step;
}

// `:g/{pat}/t.`（選んだ行の下にその行を写す）。
[[nodiscard]] VimStep global_copied_below(const VimState &state, const VimEditorView &view,
                                          std::span<const std::size_t> marked)
{
    const TextBuffer &text = view.text;
    std::vector<VimBlockEdit> edits;
    edits.reserve(marked.size());
    std::size_t grown = 0;
    for (const std::size_t line : marked)
    {
        const Offset end = text.line_end(LineNumber{line});
        edits.push_back(
            VimBlockEdit{OffsetRange{end, end}, '\n' + text.line_text(LineNumber{line})});
        grown += written_bytes(edits.back().utf8, text);
        if (grown > count_room(text, view.document_limit))
        {
            return too_large(state);
        }
    }
    const std::size_t last = marked.back();
    const Offset caret = inside_last_edit(
        text, edits, 1 + ex_landing_column(std::string_view{edits.back().utf8}.substr(1)));
    VimStep step = block_step(state, std::move(edits), caret,
                              VimMarkPosition{LineNumber{last + marked.size()}, 0});
    step.restore = head_of(text, marked.front());
    return copied_noticed(std::move(step), marked.size());
}

// `:g/{pat}/t0` と `:g/{pat}/t$`（先頭へは逆順に、終わりへは順に写す）。
[[nodiscard]] VimStep global_copied_to_edge(const VimState &state, const VimEditorView &view,
                                            std::span<const std::size_t> marked, bool to_top)
{
    const TextBuffer &text = view.text;
    const std::size_t total = text.line_count();
    // 逆順は逆の反復子で写す（std::ranges::reverse は core の外へ __std_reverse_*
    // を出す・ARC-003）。
    const std::vector<std::size_t> order =
        to_top ? std::vector<std::size_t>(marked.rbegin(), marked.rend())
               : std::vector<std::size_t>(marked.begin(), marked.end());
    auto [body, start] = lines_body(text, order, to_top ? 0 : order.size() - 1);
    std::string utf8 = to_top ? body + '\n' : '\n' + body;
    if (written_bytes(utf8, text) > count_room(text, view.document_limit))
    {
        return too_large(state);
    }
    const std::size_t landing = ex_landing_column(text.line_text(LineNumber{marked.back()}));
    if (to_top)
    {
        VimStep step{ex_rested(state), VimInsertAt{Offset{0}, std::move(utf8), Offset{landing},
                                                   EditBoundary::separate}};
        step.restore = marked.front() == 1 ? head_of(text, 1) : landing_of(text, 1);
        return copied_noticed(std::move(step), marked.size());
    }
    const Offset end = text.line_end(LineNumber{total});
    std::vector<VimBlockEdit> edits{VimBlockEdit{OffsetRange{end, end}, std::move(utf8)}};
    const Offset caret = inside_last_edit(text, edits, start + 1 + landing);
    VimStep step = block_step(state, std::move(edits), caret,
                              VimMarkPosition{LineNumber{total + marked.size()}, 0});
    step.restore = head_of(text, total);
    return copied_noticed(std::move(step), marked.size());
}

// `:g` の中の `:j [count]` がつなぐ最後の行（Vim の ex_join・番地は無いので回数があっても 1 つと
// 数え、同じ行なら次の行まで）。最後の行の 1 つだけは値なし（鳴らす）。
[[nodiscard]] std::optional<std::size_t>
joined_group(std::size_t line, std::optional<std::size_t> count, std::size_t total) noexcept
{
    const std::size_t end =
        count.has_value() ? line + std::min(count.value() - 1, total - line) : line;
    if (end != line)
    {
        return end;
    }
    return line == total ? std::nullopt : std::optional{line + 1};
}

// `:g/{pat}/j[!] [count]`。選んだ行から上へ順につなぎ、前の命令がつないで消した行は飛ばす（Vim は
// 消した行の印も消す）。最後の行は鳴らすだけで何もしない（キャレットはその行の頭）。
[[nodiscard]] VimStep global_joined(const VimState &state, const VimEditorView &view,
                                    const ExLinesRequest &request,
                                    std::span<const std::size_t> marked)
{
    const TextBuffer &text = view.text;
    const std::size_t total = text.line_count();
    std::vector<VimBlockEdit> edits;
    std::size_t consumed = 0;
    std::size_t removed = 0;
    std::size_t first = 0;
    VimMarkPosition last_change{LineNumber{1}, 0};
    for (const std::size_t line : marked)
    {
        const auto group = joined_group(line, request.count, total);
        if (line <= consumed || !group.has_value())
        {
            continue;
        }
        const std::size_t end = group.value();
        auto [body, joint] = detail::joined_text(text, {LineNumber{line}, LineNumber{end}},
                                                 detail::join_spacing(state, !request.bang));
        static_cast<void>(joint);
        edits.push_back(VimBlockEdit{
            OffsetRange{text.line_start(LineNumber{line}), text.line_end(LineNumber{end})},
            std::move(body)});
        first = first == 0 ? line : first;
        last_change = VimMarkPosition{LineNumber{line - removed + 1}, 0};
        removed += end - line;
        consumed = end;
    }
    const bool rests_on_last = marked.back() == total && consumed < total;
    if (edits.empty())
    {
        return VimStep{ex_rested(state), VimMoveTo{head_of(text, total)}};
    }
    const Offset caret = rests_on_last
                             ? after_edits(text, edits, head_of(text, total))
                             : inside_last_edit(text, edits, ex_landing_column(edits.back().utf8));
    VimStep step = block_step(state, std::move(edits), caret, last_change);
    step.restore = head_of(text, first);
    if (removed > report_lines)
    {
        step.notice = counted_notice(VimSearchNoticeKind::fewer_lines, removed);
    }
    return step;
}

// `:g/{pat}/> [count]` が覆う行と、その行を覆う命令の数（選んだ行から回数の行・bottom まで）。
[[nodiscard]] std::vector<std::pair<std::size_t, std::size_t>>
covered_lines(std::span<const std::size_t> marked, std::size_t count, std::size_t bottom)
{
    std::vector<std::pair<std::size_t, std::size_t>> covered;
    std::size_t entered = 0;
    std::size_t expired = 0;
    for (std::size_t line = marked.front(); line <= bottom; ++line)
    {
        while (entered < marked.size() && marked[entered] <= line)
        {
            ++entered;
        }
        // 引き算で比べる（回数は桁あふれで size_t の最大に飽和するので、足すと回り込む・#2193 の
        // レビュー M1）。marked[expired] <= line は entered の数え方で保たれている。
        while (expired < entered && line - marked[expired] >= count)
        {
            ++expired;
        }
        if (entered != expired)
        {
            covered.emplace_back(line, entered - expired);
        }
    }
    return covered;
}

// `:g/{pat}/> [count]`。行ごとに、その行を覆う命令の数だけ段を重ねる。
[[nodiscard]] VimStep global_shifted(const VimState &state, const VimEditorView &view,
                                     const ExLinesRequest &request,
                                     std::span<const std::size_t> marked)
{
    const TextBuffer &text = view.text;
    const std::size_t count = request.count.value_or(1);
    const std::size_t reach = std::min(count - 1, text.line_count() - marked.back());
    const std::size_t bottom = marked.back() + reach;
    // 1 行を覆う命令は多くて選んだ行の数なので、前の断りの段はそこで止める（回数を掛けると桁あふれ
    // して、Vim が動かす巨大な回数を断る・#2193 のレビュー M1）。
    if (!detail::shift_fits(view, bottom - marked.front() + 1,
                            shift_of(request, std::min(count, marked.size()))))
    {
        return too_large(state);
    }
    std::size_t room = count_room(text, view.document_limit);
    std::vector<VimBlockEdit> edits;
    for (const auto &[line, times] : covered_lines(marked, count, bottom))
    {
        auto moved = line_shifted(view, line, shift_of(request, times), room);
        if (!moved.has_value())
        {
            return too_large(state);
        }
        edits.push_back(VimBlockEdit{
            OffsetRange{text.line_start(LineNumber{line}), text.line_end(LineNumber{line})},
            std::move(moved).value()});
    }
    if (edits.empty())
    {
        return VimStep{ex_rested(state), VimMoveTo{landing_of(text, marked.back())}};
    }
    const Offset caret = inside_last_edit(text, edits, ex_landing_column(edits.back().utf8));
    VimStep step =
        block_step(state, std::move(edits), caret, VimMarkPosition{LineNumber{marked.back()}, 0});
    step.restore = landing_of(text, marked.front());
    step.change = VimChangeMark{VimChange::changed, std::nullopt};
    if (reach + 1 > report_lines)
    {
        step.notice = shift_notice(request, reach + 1);
    }
    return step;
}

// `:g` の中の `:m` `:t` の行き先の基（構文が `0` `$` `.` だけを通す・global_destination）。
[[nodiscard]] ExAddressBase destination_base(const ExLinesRequest &request)
{
    if (!request.destination.has_value() || request.destination.value().addresses.empty())
    {
        return ExAddressBase::current;
    }
    return request.destination.value().addresses.front().base;
}
} // namespace

namespace
{
// `:pu` が貼る行（Vim の ex_put は常に行単位で貼る）。文字の本文は改行で行に分け、行単位は末尾の
// 改行を落とす。矩形の本文は行を LF でつないだ形（block_register_lines の逆）なのでそのまま。
[[nodiscard]] std::string put_body(const VimRegister &source)
{
    switch (source.kind)
    {
    case VimRegisterKind::lines:
        return source.text.ends_with('\n') ? source.text.substr(0, source.text.size() - 1)
                                           : source.text;
    case VimRegisterKind::uninitialized:
    case VimRegisterKind::characters:
    case VimRegisterKind::block:
        return source.text;
    }
    std::unreachable();
}

// 本文の最後の行の頭（LF で数える）。
[[nodiscard]] std::size_t last_line_start(std::string_view body) noexcept
{
    const std::size_t found = body.rfind('\n');
    return found == std::string_view::npos ? 0 : found + 1;
}

[[nodiscard]] std::size_t lines_of(std::string_view body) noexcept
{
    return static_cast<std::size_t>(std::ranges::count(body, '\n')) + 1;
}

// `:[line]pu[!] [x]`（Vim の ex_put）。`!` と 0 行目は行の上、ほかは行の下へ貼る。空のレジスタは
// E353（単位だけを作る）、`"_` は空の 1 行。キャレットは貼った最後の行の最初の非空白、u
// の戻り先は貼る行の キャレットの桁。
[[nodiscard]] VimStep put_lines_step(const VimState &state, const VimEditorView &view,
                                     const ExLinesRequest &request, std::size_t line)
{
    const TextBuffer &text = view.text;
    const std::optional<char> name = request.register_name;
    const auto selection = name.has_value()
                               ? detail::register_selection_of(static_cast<char32_t>(name.value()))
                               : std::nullopt;
    const VimRegister source = detail::register_read(state, view.file_name, selection);
    const bool black_hole = name == std::optional<char>{'_'};
    VimState reading = state;
    reading.selected_register = selection;
    if (!black_hole && detail::refuses_put(reading, source))
    {
        // Vim の do_put は E353 の前に u_save を呼ぶので、本文を変えない単位だけを作る（&modified
        // は 0 のまま・`p` と同じ saved_only・ADR 0181 の決定 7・#2193 のレビュー m4）。
        return detail::change_noted(refused(state, VimSearchNoticeKind::nothing_in_register,
                                            std::string(1, name.value_or('"'))),
                                    VimChange::saved_only);
    }
    const std::string body = black_hole ? std::string{} : put_body(source);
    const bool above = request.bang || line == 0;
    const std::size_t target = std::max<std::size_t>(line, 1);
    const Offset at =
        above ? text.line_start(LineNumber{target}) : text.line_end(LineNumber{target});
    std::string utf8 = above ? body + '\n' : '\n' + body;
    if (written_bytes(utf8, text) > count_room(text, view.document_limit))
    {
        return too_large(state);
    }
    const std::size_t start = last_line_start(body) + (above ? 0 : 1);
    const std::string_view last_line = std::string_view{body}.substr(last_line_start(body));
    const Offset caret{at.value + start + ex_landing_column(last_line)};
    VimStep step{ex_rested(state), VimInsertAt{at, std::move(utf8), caret, EditBoundary::separate}};
    step.restore = kept_column(text, target, view.selection.caret);
    if (lines_of(body) > report_lines)
    {
        step.notice = counted_notice(VimSearchNoticeKind::more_lines, lines_of(body));
    }
    return step;
}

// `:m` `:t` の行き先の行（0 は 1 行目の上）。行き先の無い命令は E16。
[[nodiscard]] std::expected<std::size_t, VimSearchNoticeKind>
destination_line(const VimEditorView &view, const ExLinesRequest &request)
{
    if (!request.destination.has_value())
    {
        return std::unexpected(VimSearchNoticeKind::invalid_range);
    }
    const auto span = ex_lines_resolved_from_zero(view, request.destination);
    if (!span)
    {
        return std::unexpected(span.error());
    }
    return span.value().second;
}

// `:m` `:t`（範囲と行き先を解いてから）。
[[nodiscard]] VimStep addressed_move(const VimState &state, const VimEditorView &view,
                                     const ExLinesRequest &request, ExLineSpan span)
{
    const auto dest = destination_line(view, request);
    if (!dest)
    {
        return refused(state, dest.error());
    }
    return request.verb == ExLineVerb::move_lines ? moved_lines(state, view, span, dest.value())
                                                  : copied_lines(state, view, span, dest.value());
}
} // namespace

namespace detail
{
VimStep ex_lines_read(const VimState &state, const VimEditorView &view,
                      const ExReadRequest &request, std::string_view body)
{
    const auto line = ex_lines_resolved_from_zero(view, request.range);
    if (!line)
    {
        return refused(state, line.error());
    }
    // 空のファイルは入れる行が無い（Vim の readfile は 0 行を読んで本文を変えない）。キャレットは
    // 次の行（最後の行なら最後の行）の最初の非空白へ動く（窓の Vim 9.1 で測った）。最後の行の
    // 改行は行の終わりで、行を足さない。
    if (body.empty())
    {
        const std::size_t next = std::min(line.value().second + 1, view.text.line_count());
        return VimStep{ex_rested(state),
                       VimMoveTo{Offset{view.text.line_start(LineNumber{next}).value +
                                        ex_landing_column(view.text.line_text(LineNumber{next}))}}};
    }
    return read_lines(state, view, line.value().second,
                      body.ends_with('\n') ? body.substr(0, body.size() - 1) : body);
}
} // namespace detail

namespace
{
// 範囲を行の組に解く前に流す命令（`:pu` の 0 行目・`:retab` と `:sort` の全体・`:go`
// の数）。ほかは値なし。
[[nodiscard]] std::optional<VimStep>
unspanned_step(const VimState &state, const VimEditorView &view, const ExLinesRequest &request)
{
    if (request.verb == ExLineVerb::put_lines)
    {
        const auto line = detail::ex_lines_resolved_from_zero(view, request.range);
        return line ? put_lines_step(state, view, request, line.value().second)
                    : refused(state, line.error());
    }
    // 範囲が無ければ本文の全体（Vim の EX_DFLALL）なので、範囲は自分で解く。
    if (request.verb == ExLineVerb::retab_lines)
    {
        return detail::ex_retabbed(state, view, request);
    }
    if (request.verb == ExLineVerb::sort_lines)
    {
        return detail::ex_sorted(state, view, request);
    }
    // 番地は行でない数（Vim の ADDR_OTHER）なので、本文の行数で止めない。
    if (request.verb == ExLineVerb::goto_byte)
    {
        return detail::ex_byte_reached(state, view, request);
    }
    return std::nullopt;
}
} // namespace

namespace detail
{
VimStep ex_lines_rearranged(const VimState &state, const VimEditorView &view,
                            const ExLinesRequest &request)
{
    if (auto early = unspanned_step(state, view, request))
    {
        return std::move(early).value();
    }
    const auto span = ex_lines_resolved(view, request.range);
    if (!span)
    {
        return refused(state, span.error());
    }
    switch (request.verb)
    {
    case ExLineVerb::move_lines:
    case ExLineVerb::copy_lines:
        return addressed_move(state, view, request, span.value());
    case ExLineVerb::join_lines:
        return joined_lines(state, view, request, span.value());
    case ExLineVerb::shift_right:
    case ExLineVerb::shift_left:
        if (request.count == std::optional<std::size_t>{0})
        {
            return refused(state, VimSearchNoticeKind::positive_count);
        }
        return shifted_lines(
            state, view, request,
            request.count.has_value()
                ? counted_span(span.value(), request.count.value(), view.text.line_count())
                : span.value());
    case ExLineVerb::mark_line:
        return ex_line_marked(state, view, request, span.value());
    case ExLineVerb::center_lines:
    case ExLineVerb::left_lines:
    case ExLineVerb::right_lines:
        return ex_aligned(state, view, request, span.value());
    case ExLineVerb::delete_lines:
    case ExLineVerb::yank_lines:
    case ExLineVerb::put_lines:
    case ExLineVerb::retab_lines:
    case ExLineVerb::goto_byte:
    case ExLineVerb::sort_lines:
        break;
    }
    return VimStep{ex_rested(state), VimNoEffect{}};
}

VimStep global_lines_rearranged(const VimState &state, const VimEditorView &view,
                                const ExLinesRequest &request, std::span<const std::size_t> marked)
{
    switch (request.verb)
    {
    case ExLineVerb::move_lines:
        // `''` は global_moved が並べ直したマークと一緒に置く。
        return global_moved(state, view, marked, destination_base(request));
    case ExLineVerb::copy_lines:
    {
        const ExAddressBase base = destination_base(request);
        return context_marked(
            base == ExAddressBase::current
                ? global_copied_below(state, view, marked)
                : global_copied_to_edge(state, view, marked, base == ExAddressBase::number),
            view);
    }
    case ExLineVerb::join_lines:
        return context_marked(global_joined(state, view, request, marked), view);
    case ExLineVerb::shift_right:
    case ExLineVerb::shift_left:
        return context_marked(global_shifted(state, view, request, marked), view);
    case ExLineVerb::mark_line:
        return global_line_marked(state, view, request, marked);
    case ExLineVerb::center_lines:
    case ExLineVerb::left_lines:
    case ExLineVerb::right_lines:
        return global_aligned(state, view, request, marked);
    case ExLineVerb::delete_lines:
    case ExLineVerb::yank_lines:
    case ExLineVerb::put_lines:
    case ExLineVerb::retab_lines:
    case ExLineVerb::goto_byte:
    case ExLineVerb::sort_lines:
        break;
    }
    return VimStep{ex_rested(state), VimNoEffect{}};
}
} // namespace detail
} // namespace nenenib::core
