#include "QuickSuggest.hpp"

#include "BracketDepth.hpp"
#include "CompletionCandidates.hpp"
#include "Offset.hpp"
#include "SyntaxRole.hpp"
#include "VimCharacterBoundary.hpp"

#include <algorithm>

namespace nenenib::core
{
bool quick_suggest_reached(std::string_view content, bool whole, std::string_view typed) noexcept
{
    if (typed.empty() || !content.ends_with(typed))
    {
        return false;
    }
    const std::size_t start = completion_prefix_start(content, content.size());
    if (start == content.size() || (start == 0 && !whole))
    {
        return false;
    }
    const std::string_view word = content.substr(start);
    if (typed.size() > word.size() || (word.front() >= '0' && word.front() <= '9'))
    {
        return false;
    }
    std::size_t characters = 0;
    for (Offset at{0}; at.value < word.size() && characters <= quick_suggest_threshold;
         at = vim_character_end(word, at))
    {
        ++characters;
    }
    return characters == quick_suggest_threshold;
}

bool quick_suggest_quiet(std::span<const ColorSpan> spans, Column at) noexcept
{
    // 構文の色で中の括弧を数えない役割（文字列とコメント）と同じ 1 本（ARC-001）に、閉じていない
    // 引用符の error（字句器は閉じていない文字列を行末まで error で塗る・打っている途中の文字列）を
    // 足す。
    return std::ranges::any_of(spans,
                               [at](const ColorSpan &span)
                               {
                                   return !(at < span.begin) && at < span.end &&
                                          (bracket_skipped_role(span.role) ||
                                           span.role == SyntaxRole::error);
                               });
}
} // namespace nenenib::core
