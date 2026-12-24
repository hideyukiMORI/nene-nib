#include "VimSearch.hpp"

#include "LineNumber.hpp"
#include "Utf8.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimPatternMatch.hpp"
#include "VimSearchWalk.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
// 数え直しを始める次の位置。長さ 0 の一致は 1 文字進める（ADR 0032 の決定 4 の追記）。
[[nodiscard]] std::size_t advanced(std::string_view content, const VimPatternMatch &match)
{
    return match.end > match.begin ? match.end
                                   : next_code_point(content, Offset{match.begin}).value;
}

// window の始まりから数え、数え直す位置が window の終わりに達したら打ち切る。行の全体は
// [0, 行の長さ)。
template <typename Visitor>
void visit_matches(std::string_view line, OffsetRange window, const VimPattern &pattern,
                   const Visitor &visitor)
{
    std::size_t at = window.begin.value;
    while (true)
    {
        const auto match = pattern.matched(line, at);
        if (!match.has_value() || !visitor(match.value()))
        {
            return;
        }
        at = advanced(line, match.value());
        if (at >= window.end.value)
        {
            return;
        }
    }
}

template <typename Visitor>
void visit_line_matches(std::string_view line, const VimPattern &pattern, const Visitor &visitor)
{
    visit_matches(line, OffsetRange{Offset{0}, Offset{line.size()}}, pattern, visitor);
}

// 行の区切りの一致（vim_line_matches と同じ走査）のうち、（置き直した）始まりが lower 以降の最初の
// 一致。`\zs` は照合の始まりより後ろに当たりを置くので、照合を lower から始めると at の手前で
// 始まる区切りの一致を見落とす（`foo\zsbar` の `bar` の上の `gn`・ADR 0184 の決定 5・Vim の
// searchit が行頭から数える形）。
[[nodiscard]] std::optional<VimPatternMatch>
first_match(std::string_view content, const VimPattern &pattern, std::size_t lower)
{
    std::optional<VimPatternMatch> found;
    visit_line_matches(content, pattern,
                       [&found, lower](const VimPatternMatch &match)
                       {
                           if (match.begin < lower)
                           {
                               return true;
                           }
                           found = match;
                           return false;
                       });
    return found;
}

// 当たりの、着く端の桁（Vim の searchit の SEARCH_END の後半・#2469）。
[[nodiscard]] std::size_t edge_column(std::string_view content, const VimPatternMatch &match,
                                      VimMatchEdge edge)
{
    return edge == VimMatchEdge::begin || match.end == match.begin
               ? match.begin
               : vim_character_start(content, Offset{match.end}).value;
}

// 行の中の一致のうち、accepted が真を返し続ける間の最後の一致。
template <typename Accepted>
[[nodiscard]] std::optional<VimPatternMatch>
last_match(std::string_view content, const VimPattern &pattern, const Accepted &accepted)
{
    std::optional<VimPatternMatch> found;
    visit_line_matches(content, pattern,
                       [&found, &accepted](const VimPatternMatch &match)
                       {
                           if (!accepted(match))
                           {
                               return false;
                           }
                           found = match;
                           return true;
                       });
    return found;
}

// 起点の行の前向きの一致（起点の次の桁以降）。行の内容の終わり（Vim の NUL）に始まる一致は、NORMAL
// のキャレットが着いた後に寄る最後の文字の桁で比べるので、起点が最後の文字の上か行の内容の終わり
// なら起点の行の答えにしない（Vim の searchit の `matchpos.col - (ptr[matchpos.col] == NUL) <
// start_pos.col + extra_col`・extra_col は起点の 1 文字の長さ）。そうしないと `/$` の `n` が同じ
// 行の行末に留まる（#1606）。
[[nodiscard]] std::optional<VimPatternMatch>
first_match_past(std::string_view content, const VimPattern &pattern, std::size_t index)
{
    const auto found = first_match(content, pattern, index + 1);
    const bool on_last =
        vim_character_end(content, Offset{std::min(index, content.size())}).value >= content.size();
    return found.has_value() && found.value().begin == content.size() && on_last ? std::nullopt
                                                                                 : found;
}

// 起点の行の、終わりが起点の文字より後ろにある最初の一致（Vim の searchit の SEARCH_END の 1 回目の
// `endpos.col - 1 < start_pos.col + extra_col`・#2469）。
[[nodiscard]] std::optional<VimPatternMatch>
first_match_ending_past(std::string_view content, const VimPattern &pattern, std::size_t index)
{
    const std::size_t next =
        index < content.size() ? vim_character_end(content, Offset{index}).value : index + 1;
    std::optional<VimPatternMatch> found;
    visit_line_matches(content, pattern,
                       [&found, next](const VimPatternMatch &match)
                       {
                           if (match.end <= next)
                           {
                               return true;
                           }
                           found = match;
                           return false;
                       });
    return found;
}

// 起点の行の一致。前向きは起点の次の桁以降（first_match_past）、後ろ向きは起点より前。終わりへ着く
// 検索は終わりで比べるが、前向きの 2 回目からは始まりで比べる（Vim の first_match・#2469）。起点が
// 行頭の後ろ向きは起点の行を見ない。比べる端は request.edge
// で、前向きの 2 回目からは呼ぶ側が始まりに置く。
[[nodiscard]] std::optional<VimPatternMatch> found_in_line(std::string_view content,
                                                           const VimPattern &pattern,
                                                           const VimMatchRequest &request,
                                                           std::size_t index)
{
    const bool ends = request.edge == VimMatchEdge::end;
    if (request.direction == VimSearchDirection::forward)
    {
        return ends ? first_match_ending_past(content, pattern, index)
                    : first_match_past(content, pattern, index);
    }
    if (index == 0)
    {
        return std::nullopt;
    }
    return last_match(content, pattern, [index, ends](const VimPatternMatch &match)
                      { return ends ? match.end <= index : match.begin < index; });
}

// 前向きに、lines
// の始まりの行から終わりの行までを見る（どちらも行の始まり）。値は当たりのバイト位置。
// 起点でない行は行全体を見るので、行の中の最初の一致がその行の答え。
[[nodiscard]] std::optional<std::size_t>
found_forward(VimSearchWalk &walk, const VimPattern &pattern, OffsetRange lines, VimMatchEdge edge)
{
    std::optional<std::size_t> line = walk.candidate_after(lines.begin.value);
    const std::size_t last = lines.end.value;
    while (line.has_value() && line.value() <= last)
    {
        const std::size_t start = line.value();
        const std::string_view content = walk.line_at(start);
        const auto found = first_match(content, pattern, 0);
        if (found.has_value())
        {
            return start + edge_column(content, found.value(), edge);
        }
        const auto next = walk.line_after(start);
        line = next.has_value() && start < last ? walk.candidate_after(next.value()) : std::nullopt;
    }
    return std::nullopt;
}

// 後ろ向きに、lines
// の終わりの行から始まりの行までを見る（どちらも行の始まり）。行の中の最後の一致がその行の答え。
[[nodiscard]] std::optional<std::size_t>
found_backward(VimSearchWalk &walk, const VimPattern &pattern, OffsetRange lines, VimMatchEdge edge)
{
    std::optional<std::size_t> line = walk.candidate_before(lines.end.value);
    const std::size_t lowest = lines.begin.value;
    while (line.has_value() && line.value() >= lowest)
    {
        const std::size_t start = line.value();
        const std::string_view content = walk.line_at(start);
        const auto found =
            last_match(content, pattern, [](const VimPatternMatch & /*match*/) { return true; });
        if (found.has_value())
        {
            return start + edge_column(content, found.value(), edge);
        }
        const auto previous = walk.line_before(start);
        line = previous.has_value() && start > lowest ? walk.candidate_before(previous.value())
                                                      : std::nullopt;
    }
    return std::nullopt;
}

using Landing = std::optional<std::pair<Offset, bool>>;

[[nodiscard]] Landing landing(std::optional<std::size_t> found, bool wrapped)
{
    return found.has_value() ? Landing{std::pair{Offset{found.value()}, wrapped}} : std::nullopt;
}

// 起点の行の外。前向きは下の行から本文の末尾まで、折り返して先頭から起点の行（行全体）まで。
// 後ろ向きは上の行から先頭まで、折り返して末尾から起点の行まで（#583・意味は行ごとの走査と同じ）。
// request.wrapscan が偽なら折り返さない（Vim の searchit の `!p_ws` で 1 周目だけ・#1561）。
[[nodiscard]] Landing searched_outside(VimSearchWalk &walk, const VimPattern &pattern,
                                       std::size_t first, const VimMatchRequest &request)
{
    const bool wrapscan = request.wrapscan;
    if (request.direction == VimSearchDirection::forward)
    {
        const auto next = walk.line_after(first);
        const auto below =
            next.has_value()
                ? found_forward(walk, pattern,
                                OffsetRange{Offset{next.value()}, Offset{walk.last_line()}},
                                request.edge)
                : std::nullopt;
        if (below.has_value() || !wrapscan)
        {
            return landing(below, false);
        }
        return landing(
            found_forward(walk, pattern, OffsetRange{Offset{0}, Offset{first}}, request.edge),
            true);
    }
    const auto previous = walk.line_before(first);
    const auto above =
        previous.has_value()
            ? found_backward(walk, pattern, OffsetRange{Offset{0}, Offset{previous.value()}},
                             request.edge)
            : std::nullopt;
    if (above.has_value() || !wrapscan)
    {
        return landing(above, false);
    }
    return landing(found_backward(walk, pattern,
                                  OffsetRange{Offset{first}, Offset{walk.last_line()}},
                                  request.edge),
                   true);
}

// 起点が本文の外の 1 回（#2469）。探す向きに本文があれば折り返さずに全部の行を、無ければ折り返して
// 反対の端から全部の行を見る。
[[nodiscard]] Landing searched_whole(const TextBuffer &text, const VimPattern &pattern,
                                     const VimMatchRequest &request)
{
    const bool forward = request.direction == VimSearchDirection::forward;
    const bool ahead = forward == (request.origin == VimMatchOrigin::before_text);
    if (!ahead && !request.wrapscan)
    {
        return std::nullopt;
    }
    VimSearchWalk walk(text, pattern);
    const OffsetRange all{Offset{0}, Offset{walk.last_line()}};
    return landing(forward ? found_forward(walk, pattern, all, request.edge)
                           : found_backward(walk, pattern, all, request.edge),
                   !ahead);
}

// 1 回ぶんの検索。着いたバイト位置と、本文の端を越えて折り返したか。起点の行では必要な桁を
// 要求する（前向きは起点の次の桁以降、後ろ向きは起点より前）。向きと折り返しは request から読む。
// again は 2 回目より後か。起点の置き方と、前向きで終わりを比べるのは 1 回目だけ。
[[nodiscard]] Landing searched_once(const TextBuffer &text, const VimPattern &pattern,
                                    const VimMatchRequest &request, bool again)
{
    if (!again && request.origin != VimMatchOrigin::inside)
    {
        return searched_whole(text, pattern, request);
    }
    VimSearchWalk walk(text, pattern);
    const std::size_t first = text.line_start(request.from.line).value;
    const std::size_t index = text.offset_of(request.from).value - first;
    const std::string_view content = walk.line_at(first);
    VimMatchRequest here = request;
    if (again && request.direction == VimSearchDirection::forward)
    {
        here.edge = VimMatchEdge::begin;
    }
    const auto own = found_in_line(content, pattern, here, index);
    return own.has_value() ? landing(first + edge_column(content, own.value(), request.edge), false)
                           : searched_outside(walk, pattern, first, request);
}

// 見つからないときの報せ（Vim の searchit: 'wrapscan' なら E486、無ければ向きの端の E385 / E384）。
[[nodiscard]] VimSearchNoticeKind missed(const VimMatchRequest &request) noexcept
{
    if (request.wrapscan)
    {
        return VimSearchNoticeKind::pattern_not_found;
    }
    return request.direction == VimSearchDirection::forward
               ? VimSearchNoticeKind::hit_bottom_without_match
               : VimSearchNoticeKind::hit_top_without_match;
}
} // namespace

std::vector<OffsetRange> vim_line_matches(std::string_view line, const VimPattern &pattern)
{
    std::vector<OffsetRange> matches;
    visit_line_matches(line, pattern,
                       [&matches](const VimPatternMatch &match)
                       {
                           matches.push_back(OffsetRange{Offset{match.begin}, Offset{match.end}});
                           return true;
                       });
    return matches;
}

std::vector<OffsetRange> vim_window_matches(std::string_view text, OffsetRange window,
                                            const VimPattern &pattern)
{
    std::vector<OffsetRange> matches;
    visit_matches(text, window, pattern,
                  [&matches, window](const VimPatternMatch &match)
                  {
                      if (match.begin >= window.end.value)
                      {
                          return false;
                      }
                      matches.push_back(OffsetRange{Offset{match.begin},
                                                    Offset{std::min(match.end, window.end.value)}});
                      return true;
                  });
    return matches;
}

std::optional<OffsetRange> vim_match_from(const TextBuffer &text, const VimPattern &pattern,
                                          Offset at)
{
    VimSearchWalk walk(text, pattern);
    const std::size_t start = text.line_start(text.position_of(at).line).value;
    const std::string_view line = walk.line_at(start);
    const std::size_t lower = std::min(at.value - start, line.size());
    const auto match =
        pattern.bounded() ? first_match(line, pattern, lower) : pattern.matched(line, lower);
    if (!match.has_value())
    {
        return std::nullopt;
    }
    return OffsetRange{Offset{start + match.value().begin}, Offset{start + match.value().end}};
}

std::optional<OffsetRange> vim_last_match_ending_by(const TextBuffer &text,
                                                    const VimPattern &pattern, Offset at)
{
    VimSearchWalk walk(text, pattern);
    const std::size_t start = text.line_start(text.position_of(at).line).value;
    const std::string_view line = walk.line_at(start);
    const std::size_t limit = std::min(at.value - start, line.size());
    std::optional<OffsetRange> found;
    visit_line_matches(line, pattern,
                       [&found, limit, start](const VimPatternMatch &match)
                       {
                           if (match.end > limit)
                           {
                               return false;
                           }
                           found =
                               OffsetRange{Offset{start + match.begin}, Offset{start + match.end}};
                           return true;
                       });
    return found;
}

namespace
{
// 折り返しで最初の当たりへ戻ったら、当たりの列は step 歩ごとの繰り返しなので、残りの回数から
// 繰り返しの分を飛ばす（巨大な回数の `n` `N` `*` `#` が折り返しを回り続けない・#1334）。1 歩の
// 当たりは位置だけで決まり、戻るまでに折り返しは必ず起きている。
[[nodiscard]] std::size_t cycled_step(std::optional<Offset> &first, Offset at, std::size_t step,
                                      std::size_t count)
{
    if (!first.has_value())
    {
        first = at;
        return step;
    }
    if (!(first.value() == at))
    {
        return step;
    }
    const std::size_t remaining = count - 1U - step;
    return step + (remaining / step) * step;
}
} // namespace

std::expected<VimSearchHit, VimSearchNoticeKind>
vim_find_match(const TextBuffer &text, const VimPattern &pattern, const VimMatchRequest &request)
{
    VimMatchRequest next = request;
    bool wrapped = false;
    std::optional<Offset> first = std::nullopt;
    for (std::size_t step = 0; step < request.count; ++step)
    {
        const auto hit = searched_once(text, pattern, next, step > 0);
        if (!hit.has_value())
        {
            return std::unexpected(missed(request));
        }
        next.from = text.position_of(hit.value().first);
        wrapped = wrapped || hit.value().second;
        step = cycled_step(first, hit.value().first, step, request.count);
    }
    return VimSearchHit{next.from, wrapped};
}
} // namespace nenenib::core
