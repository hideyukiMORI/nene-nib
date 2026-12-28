// Vim の `:[range]k{x}` `:[range]ma[rk] {x}` と `:[count]go[to] [count]`、`:g` の中の `:k` `:ma`
// （#2320・#2193 の段 3）。マークを置くのは `m` と同じ vim_mark_set の 1 本で、本文は変えない。
#include "VimStepDetail.hpp"

#include "ExAddress.hpp"
#include "ExAddressBase.hpp"
#include "ExLinesRequest.hpp"
#include "ExRange.hpp"
#include "LineNumber.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimColumnWish.hpp"
#include "VimMarkEdits.hpp"
#include "VimMarkPosition.hpp"
#include "VimWantedColumn.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace nenenib::core
{
namespace
{
using detail::ex_landing_column;
using detail::ex_noticed;
using detail::ex_rested;

[[nodiscard]] VimStep refused(const VimState &state, VimSearchNoticeKind kind)
{
    return ex_noticed(state, VimSearchNotice{kind, std::string{}, std::nullopt},
                      VimRepeatFailure::refused);
}

// step.marks（呼び出し元が置いた元のマーク）に名前 name のマークを line 行の最初の非空白に置いた 1
// 歩（Vim の ex_mark は行の beginline(BL_WHITE | BL_FIX) で
// setmark）。名前は字面が確かめた（a〜z・A〜Z・0〜9・`'` `` ` ``
// `[` `]` `<` `>`）ので vim_mark_set は断らない。
[[nodiscard]] VimStep marked_step(VimStep step, const VimEditorView &view, char name,
                                  std::size_t line)
{
    const LineNumber number{line};
    const VimMarkPosition at{number, ex_landing_column(view.text.line_text(number))};
    auto placed = vim_mark_set(step.marks.value_or(VimMarks{}), static_cast<char32_t>(name), at);
    if (!placed)
    {
        return detail::failed(std::move(step), placed.error());
    }
    step.marks = std::move(placed).value();
    return step;
}

// 本文の byte 番目（0 始まり）のバイトの着地（Vim の goto_byte の check_cursor と
// mb_adjust_cursor）。改行の上と本文の外は行の最後の文字、文字の途中は文字の頭。
[[nodiscard]] Offset byte_landing(const TextBuffer &text, std::size_t byte)
{
    const bool inside = byte < text.size_bytes();
    const LineNumber line =
        inside ? text.line_containing(Offset{byte}) : LineNumber{text.line_count()};
    const std::size_t start = text.line_start(line).value;
    const std::string body = text.line_text(line);
    const std::size_t wanted = inside ? byte - start : body.size();
    if (body.empty())
    {
        return Offset{start};
    }
    if (wanted >= body.size())
    {
        // 改行の上と本文の外は行の最後の文字の頭。
        return Offset{start + vim_character_start(body, Offset{body.size()}).value};
    }
    // 文字の途中のバイトは、その文字の頭（UTF-8 の続きのバイトを戻る）。
    std::size_t head = wanted;
    while (head > 0 && (static_cast<unsigned char>(body[head]) & 0xC0U) == 0x80U)
    {
        --head;
    }
    return Offset{start + head};
}

// 行を名指す番地か（マークと検索）。
[[nodiscard]] bool names_line(const ExAddress &address) noexcept
{
    return address.base == ExAddressBase::mark || !address.searches.empty();
}

// `:go` の数（打った回数・無ければ範囲の最後の番地・どちらも無ければ 1）。
[[nodiscard]] std::expected<std::size_t, VimSearchNoticeKind>
goto_count(const VimEditorView &view, const ExLinesRequest &request)
{
    if (request.count.has_value())
    {
        if (request.count.value() == 0)
        {
            return std::unexpected(VimSearchNoticeKind::positive_count);
        }
        return request.count.value();
    }
    if (!request.range.has_value())
    {
        return 1;
    }
    return detail::ex_count_resolved(view, request.range.value());
}
} // namespace

namespace detail
{
bool ex_names_lines(const ExRange &range) noexcept
{
    return std::ranges::any_of(range.addresses, names_line);
}

VimStep ex_byte_refused(const VimState &state, const VimEditorView &view, const ExRange &range)
{
    ExRange reached;
    for (const ExAddress &address : range.addresses)
    {
        if (names_line(address))
        {
            // 番地は解かず、その前の `;` だけを効かせる。
            reached.addresses.push_back(
                ExAddress{ExAddressBase::current, 0, '\0', 0, address.after_semicolon, {}});
            break;
        }
        reached.addresses.push_back(address);
    }
    return ex_located_step(
        state, view, reached,
        [](const VimState &next, const VimEditorView & /*moved*/, const ExRange & /*lines*/)
        { return refused(next, VimSearchNoticeKind::invalid_range); });
}

VimStep ex_line_marked(const VimState &state, const VimEditorView &view,
                       const ExLinesRequest &request, ExLineSpan span)
{
    VimStep step{ex_rested(state), VimNoEffect{}};
    step.marks = *view.marks;
    return marked_step(std::move(step), view, request.mark.value_or('\''), span.second);
}

VimStep global_line_marked(const VimState &state, const VimEditorView &view,
                           const ExLinesRequest &request, std::span<const std::size_t> marked)
{
    // `:g` は前の位置を 1 回置き（setpcmark）、当たった行ごとに桁 0 へ置いて命令を流す（最後の行の
    // 頭に残る・check_cursor）。マークは最後の当たった行のものが残る。
    VimStep step{ex_rested(state), VimMoveTo{view.text.line_start(LineNumber{marked.back()})}};
    step.marks =
        vim_marks_jumped(*view.marks, vim_mark_position_of(view.text, view.selection.caret));
    return marked_step(std::move(step), view, request.mark.value_or('\''), marked.back());
}

VimStep ex_byte_reached(const VimState &state, const VimEditorView &view,
                        const ExLinesRequest &request)
{
    const auto count = goto_count(view, request);
    if (!count)
    {
        return refused(state, count.error());
    }
    const std::size_t byte = count.value() > 0 ? count.value() - 1 : 0;
    VimState next = ex_rested(state);
    // 本文の外は最後の行の行末（Vim は curswant を MAXCOL にする）。
    if (byte >= view.text.size_bytes())
    {
        next.wanted_column = VimWantedColumn{VimColumnWish::at_line_end, VirtualColumn{1}};
    }
    return context_marked(VimStep{std::move(next), VimMoveTo{byte_landing(view.text, byte)}}, view);
}
} // namespace detail
} // namespace nenenib::core
