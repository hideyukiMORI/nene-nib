// Vim の `:[range]ret[ab][!]`（#2231・ADR 0196 の 2026-12-09 の追補）。行の作り直しは core の
// vim_retabbed_line の 1 本で、本文は変わった行の変わった区間だけの編集の列を 1 回の効果（undo
// 1 単位）で写す（`:g` の `>` と同じ形・全文を写さない）。範囲の解き方と状態の止まり方は `:d` `:>`
// と同じ道を使う。
#include "VimStepDetail.hpp"

#include "Column.hpp"
#include "ExLinesRequest.hpp"
#include "LineNumber.hpp"
#include "Retab.hpp"
#include "TextPosition.hpp"
#include "VimCaret.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimMarkPosition.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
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
using detail::ex_lines_resolved;
using detail::ex_noticed;
using detail::ex_rested;
using detail::ExLineSpan;

// Vim が置き換えた（u_save した）行と、置き換えた行が元と同じバイト列か。
using SavedLine = std::pair<std::size_t, bool>;

// 作り直しの答え: 変わった区間の編集の列（first）と置き換えた行（second）。
using RetabPass = std::pair<std::vector<VimBlockEdit>, std::vector<SavedLine>>;

// 元の行 before と作り直した行 after の変わった区間（頭と尻の同じバイトを除いた区間）の編集。
[[nodiscard]] VimBlockEdit changed_piece(Offset start, std::string_view before,
                                         std::string_view after)
{
    const std::size_t shorter = std::min(before.size(), after.size());
    std::size_t head = 0;
    while (head < shorter && before[head] == after[head])
    {
        ++head;
    }
    std::size_t tail = 0;
    while (tail < shorter - head &&
           before[before.size() - 1 - tail] == after[after.size() - 1 - tail])
    {
        ++tail;
    }
    return VimBlockEdit{
        OffsetRange{Offset{start.value + head}, Offset{start.value + before.size() - tail}},
        std::string(after.substr(head, after.size() - head - tail))};
}

// 本文の Tab の幅で数え、`:retab N` の N（無ければ同じ幅）で作り直す。
[[nodiscard]] RetabStops retab_stops(const VimEditorView &view, const ExLinesRequest &request)
{
    return {view.text.tab_stop(), request.tab_stop.value_or(view.text.tab_stop())};
}

// キャレットの行の作り直した後の本文（範囲の外か Vim が置き換えない行なら元のまま）。
[[nodiscard]] std::string retabbed_caret_line(const VimEditorView &view,
                                              const ExLinesRequest &request, ExLineSpan span)
{
    const std::size_t line = view.text.line_containing(view.selection.caret).value;
    std::string before = view.text.line_text(LineNumber{line});
    if (line < span.first || line > span.second)
    {
        return before;
    }
    auto after =
        vim_retabbed_line(before, request.bang, view.indent.expand_tab, retab_stops(view, request));
    return after.has_value() ? std::move(after).value() : before;
}

// 範囲の行を 1 つずつ写して作り直す。作り直した後の文書が上限を超えるなら値なし。
[[nodiscard]] std::optional<RetabPass> retab_pass(const VimEditorView &view,
                                                  const ExLinesRequest &request, ExLineSpan span)
{
    const TextBuffer &text = view.text;
    std::size_t size = text.size_bytes();
    RetabPass pass;
    for (std::size_t line = span.first; line <= span.second; ++line)
    {
        const std::string before = text.line_text(LineNumber{line});
        const auto after = vim_retabbed_line(before, request.bang, view.indent.expand_tab,
                                             retab_stops(view, request));
        if (!after.has_value())
        {
            continue;
        }
        pass.second.emplace_back(line, after.value() == before);
        if (after.value() == before)
        {
            continue;
        }
        size = size - before.size() + after.value().size();
        if (size > view.document_limit)
        {
            return std::nullopt;
        }
        pass.first.push_back(
            changed_piece(text.line_start(LineNumber{line}), before, after.value()));
    }
    return pass;
}

// 作り直した後のキャレット（Vim の ex_retab の最後の coladvance(curswant)・行は変わらない）。欲しい
// 列が無ければキャレットの描く桁（Tab は最後の桁）。行より右なら行の最後の文字。offset は編集の後
// の本文の座標。body はキャレットの行の作り直した後の本文と、その桁を数える Tab の幅。
[[nodiscard]] Offset retab_caret(const VimState &state, const VimEditorView &view,
                                 const RetabPass &pass, std::pair<std::string_view, TabStop> after)
{
    const auto [body, stop] = after;
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const LineNumber line = text.line_containing(caret);
    // 編集は上から並び、キャレットの行より上の編集だけが行の頭を動かす（比べるのは元の座標）。
    const std::size_t original = text.line_start(line).value;
    std::size_t start = original;
    for (const VimBlockEdit &edit : pass.first)
    {
        if (edit.range.begin.value >= original)
        {
            break;
        }
        start = start + edit.utf8.size() - (edit.range.end.value - edit.range.begin.value);
    }
    const bool at_end = state.wanted_column.has_value() &&
                        state.wanted_column.value().wish == VimColumnWish::at_line_end;
    const VirtualColumn wanted = state.wanted_column.has_value()
                                     ? state.wanted_column.value().column
                                     : caret_virtual_column(text, caret);
    std::size_t byte = at_end ? body.size() : byte_at_column(body, wanted, stop);
    if (byte >= body.size() && !body.empty())
    {
        byte = vim_character_start(body, Offset{body.size()}).value;
    }
    return Offset{start + byte};
}

// Vim が戻すときに選ぶ行（下の行の単位から順に見る）。
[[nodiscard]] std::size_t restored_line(std::size_t remembered, std::span<const SavedLine> saved)
{
    std::size_t newest = std::numeric_limits<std::size_t>::max();
    std::size_t chosen = saved.front().first;
    for (std::size_t index = saved.size(); index-- > 0;)
    {
        const auto [line, same] = saved[index];
        const std::size_t top = line - 1;
        if (top >= newest)
        {
            continue;
        }
        if (remembered >= top && remembered <= top + 2)
        {
            chosen = remembered;
            newest = remembered - 1;
        }
        else if (!same || (index == 0 && newest == std::numeric_limits<std::size_t>::max()))
        {
            chosen = line;
            newest = top;
        }
    }
    return chosen;
}

// `u` の戻り先（Vim の u_undoredo のカーソルの式・今の本文の座標）。Vim は置き換えた行ごとに 1 行の
// 単位を積み、戻すときは下の行から順に「覚えたカーソルの行がその単位の前後 1 行に入るならそこ、
// 入らなければ本当に変わった最初の行」を選ぶ（同じバイト列の行は、ほかに選ぶ行が無い最初の単位
// だけが選ぶ）。選んだ行が覚えた行の 1 つ下なら覚えた行に戻し、覚えた行なら覚えたカーソル、ほかは
// その行の最初の非空白（beginline(BL_SOL | BL_FIX)）。saved は空でない。
[[nodiscard]] Offset retab_restore(const TextBuffer &text, Offset caret,
                                   std::span<const SavedLine> saved)
{
    const std::size_t remembered = text.line_containing(caret).value;
    std::size_t chosen = restored_line(remembered, saved);
    if (chosen == remembered + 1 && chosen > 1)
    {
        chosen = remembered;
    }
    if (chosen == remembered)
    {
        return caret;
    }
    return vim_first_non_blank(text, text.line_start(LineNumber{chosen}));
}
} // namespace

namespace detail
{
VimStep ex_retabbed(const VimState &state, const VimEditorView &view, const ExLinesRequest &request)
{
    const auto span =
        request.range.has_value()
            ? ex_lines_resolved(view, request.range)
            : std::expected<ExLineSpan, VimSearchNoticeKind>{ExLineSpan{1, view.text.line_count()}};
    if (!span)
    {
        return ex_noticed(state, VimSearchNotice{span.error(), std::string{}, std::nullopt},
                          VimRepeatFailure::refused);
    }
    auto pass = retab_pass(view, request, span.value());
    if (!pass.has_value())
    {
        return failed(VimStep{ex_rested(state), VimNoEffect{}}, VimRepeatFailure::too_large);
    }
    VimState next = ex_rested(state);
    // Vim の coladvance は curswant を変えない（`$` の後の `:retab` の後の `j` も行末へ）。
    next.wanted_column = state.wanted_column;
    const std::string body = retabbed_caret_line(view, request, span.value());
    const Offset caret =
        retab_caret(state, view, pass.value(), {body, retab_stops(view, request).second});
    if (pass.value().second.empty())
    {
        return VimStep{std::move(next), VimMoveTo{caret}};
    }
    const std::size_t first = pass.value().second.front().first;
    const Offset restore = retab_restore(view.text, view.selection.caret, pass.value().second);
    // 同じバイト列だけを置き換えた行も Vim は変更に数える（undo の単位と `'.`）。本文に触れない
    // ときは空の単位（ADR 0181 の決定 3）。
    VimStep step =
        pass.value().first.empty()
            ? VimStep{std::move(next), VimMoveTo{caret}}
            : VimStep{std::move(next), VimReplaceBlock{std::move(pass.value().first), caret,
                                                       VimMarkPosition{LineNumber{first}, 0}}};
    step.restore = restore;
    step.change = VimChangeMark{VimChange::changed, TextPosition{LineNumber{first}, Column{1}}};
    return step;
}
} // namespace detail
} // namespace nenenib::core
