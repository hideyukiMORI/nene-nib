#include "VimStepDetail.hpp"

#include "TextBuffer.hpp"
#include "VimIndent.hpp"
#include "VimLineMarks.hpp"
#include "VirtualColumn.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// 'softtabstop' と 'expandtab' の INSERT の `<Tab>` `<BS>`（#1991 の段 B・ADR 0196 の 2026-12-10 の
// 追補の決定 2・3）。本物の Vim 9.1 の edit.c の ins_tab と ins_bs の softtabstop の枝を写す。
// 読むのはキャレットの手前（行頭からキャレットまでの桁と、手前の空白と Tab の連なり）だけ。
namespace nenenib::core::detail
{
namespace
{
// 行頭 start から at までの桁（0 始まり・Vim の getvcol の start）。索引を持つ本文は索引から引き、
// 持たなければ行頭から at までだけを写して数える（行の残りは読まない）。
[[nodiscard]] std::size_t columns_before(const TextBuffer &text, Offset start, Offset at)
{
    if (text.has_virtual_columns())
    {
        return virtual_column(text, at).value - 1;
    }
    return virtual_width(text.text_range(start, at));
}

// 桁 column に置いた Tab が伸ばす桁（1 文字の桁の column_advance の 1 本・ADR 0034）。
[[nodiscard]] std::size_t tab_cells(std::size_t column) noexcept
{
    return column_advance(U'\t', column);
}

// 'noexpandtab' の ins_tab の後半（Use as many TABs as possible）。桁 from から始まる空白と Tab の
// 連なり run（キャレットまで）を、頭から 1 文字ずつ Tab に置き換えられるだけ置き換え（Tab が wanted
// を越えたら止める）、続く元の空白を wanted まで残し、残りを消す。最適な Tab と空白の組ではなく
// Vim の歩きのまま（` \t` の後の `<Tab>` は wanted に届かない・実測）。
[[nodiscard]] std::string tabbed_run(std::string_view run, std::size_t from, std::size_t wanted)
{
    std::string body;
    std::size_t column = from;
    std::size_t at = 0;
    while (at < run.size() && column + tab_cells(column) <= wanted)
    {
        column += tab_cells(column);
        body.push_back('\t');
        ++at;
    }
    while (at < run.size() && column < wanted && run[at] == ' ')
    {
        ++column;
        body.push_back(' ');
        ++at;
    }
    return body;
}

// 連なり run の各文字の最初の桁（桁 from から）。
[[nodiscard]] std::vector<std::size_t> run_columns(std::string_view run, std::size_t from)
{
    std::vector<std::size_t> starts;
    starts.reserve(run.size());
    std::size_t column = from;
    for (const char unit : run)
    {
        starts.push_back(column);
        column += column_advance(static_cast<char32_t>(static_cast<unsigned char>(unit)), column);
    }
    return starts;
}

// Tab に畳んだ連なりが挿入を始めた桁より左から始まるなら、始めの桁をそこへ下げる（Vim の ins_tab の
// `Insstart.col = fpos.col`）。`<C-w>` `<C-u>` は畳んだ Tab の手前で止まる（fixture
// soft-tab-fold-then-ctrl-w・レビュー m3 で実測）。
[[nodiscard]] VimState started_before(const VimState &state, LineNumber line, std::size_t column)
{
    VimState next = state;
    if (next.insert_start.has_value() && next.insert_start.value().line == line &&
        column < next.insert_start.value().byte_column)
    {
        next.insert_start.value().byte_column = column;
    }
    return next;
}

// 'softtabstop' の枝を通った `<BS>` の後の状態（Vim の ins_bs の `*inserted_space_p = FALSE`）。
// 鍵の後の印は typed_space_noted が決めるが、`<BS>` は印を保つ鍵なので、この枝だけはここで消す。
[[nodiscard]] VimState space_forgotten(const VimState &state)
{
    VimState next = state;
    next.typed_space = false;
    return next;
}
} // namespace

std::optional<VimStep> soft_tab_inserted(const VimState &state, const VimEditorView &view)
{
    const VimIndent &indent = view.indent;
    const std::size_t soft = vim_soft_tab_columns(indent);
    if (!indent.expand_tab && soft == 0)
    {
        return std::nullopt;
    }
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const LineNumber line = line_of(text, caret);
    const Offset start = text.line_start(line);
    const std::size_t column = columns_before(text, start, caret);
    const std::size_t stop = soft == 0 ? vim_tab_stop : soft;
    const std::size_t wanted = column + (stop - column % stop);
    // 埋める空白が文書の上限に収まらなければ何もしない（`<C-t>` の shifted_target と同じ・巨大な
    // 'softtabstop' で数 GB の文字列を作らない）。
    if (wanted - column > count_room(text, view.document_limit))
    {
        return VimStep{state, VimNoEffect{}};
    }
    if (indent.expand_tab)
    {
        return VimStep{state, VimInsertString{std::string(wanted - column, ' ')}};
    }
    const Offset begin{caret.value - trailing_blank_bytes(text, start, caret)};
    std::string run = text.text_range(begin, caret);
    run.append(wanted - column, ' ');
    std::string body = tabbed_run(run, columns_before(text, start, begin), wanted);
    const Offset landing{begin.value + body.size()};
    return VimStep{started_before(state, line, begin.value - start.value),
                   VimReplaceRange{OffsetRange{begin, caret}, std::move(body), landing,
                                   EditBoundary::absorb, VimLineMarks::kept}};
}

std::optional<VimStep> soft_tab_erased(const VimState &state, const VimEditorView &view)
{
    const std::size_t soft = vim_soft_tab_columns(view.indent);
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const Offset start = text.line_start(line_of(text, caret));
    if (soft == 0 || caret == start)
    {
        return std::nullopt;
    }
    const std::string previous = text.text_range(Offset{caret.value - 1}, caret);
    if (previous != "\t" && (previous != " " || state.typed_space))
    {
        return std::nullopt;
    }
    const Offset begin{caret.value - trailing_blank_bytes(text, start, caret)};
    const std::string run = text.text_range(begin, caret);
    const std::vector<std::size_t> starts = run_columns(run, columns_before(text, start, begin));
    // 直前の文字の最後の桁を 'softtabstop' で切り下げた桁まで、手前の空白と Tab を消す。
    std::size_t column = columns_before(text, start, caret);
    const std::size_t wanted = (column - 1) / soft * soft;
    std::size_t kept = run.size();
    while (column > wanted && kept > 0)
    {
        --kept;
        column = starts[kept];
    }
    const Offset cut{begin.value + kept};
    const std::size_t padding = wanted > column ? wanted - column : 0;
    if (padding > count_room(text, view.document_limit) + (caret.value - cut.value))
    {
        return VimStep{space_forgotten(state), VimNoEffect{}};
    }
    if (padding == 0)
    {
        return VimStep{space_forgotten(state), VimRemoveRange{OffsetRange{cut, caret}}};
    }
    return VimStep{space_forgotten(state),
                   VimReplaceRange{OffsetRange{cut, caret}, std::string(padding, ' '),
                                   Offset{cut.value + padding}, EditBoundary::absorb,
                                   VimLineMarks::kept}};
}
} // namespace nenenib::core::detail
