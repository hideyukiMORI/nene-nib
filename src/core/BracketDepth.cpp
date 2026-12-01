// 括弧の色分けの深さ（ADR 0193 の決定 11・#2093）。
#include "BracketDepth.hpp"

#include "BracketDepthMark.hpp"
#include "ColorSpan.hpp"
#include "Column.hpp"
#include "MatchPairs.hpp"
#include "SyntaxRole.hpp"

#include <cstddef>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
constexpr unsigned char continuation_mask = 0xC0;
constexpr unsigned char continuation_bits = 0x80;

[[nodiscard]] bool continues(char byte) noexcept
{
    return (static_cast<unsigned char>(byte) & continuation_mask) == continuation_bits;
}

// 桁 column が文字列かコメントの区間の中か。区間は昇順なので、span（区間の位置）を
// 桁と一緒に前へだけ進める（区間ごとに行頭へ戻らない）。
[[nodiscard]] bool hidden_at(std::span<const ColorSpan> spans, std::size_t &span,
                             std::size_t column) noexcept
{
    while (span < spans.size() && spans[span].end.value <= column)
    {
        ++span;
    }
    return span < spans.size() && spans[span].begin.value <= column &&
           bracket_skipped_role(spans[span].role);
}

// 数える括弧か（括弧の表にあって、文字列とコメントの区間の外）。
[[nodiscard]] bool counted(char byte, std::span<const ColorSpan> spans, std::size_t &span,
                           std::size_t column) noexcept
{
    return bracket_of(byte).has_value() && !hidden_at(spans, span, column);
}

// 閉じた後の深さ（負は 0 に留める）。
[[nodiscard]] std::size_t lowered(std::size_t depth) noexcept
{
    return depth > 0 ? depth - 1 : 0;
}

// 行を 1 回だけ歩き、数えた括弧ごとに mark(桁, 深さ) を呼んで歩いた後の深さを返す。
template <typename Mark>
[[nodiscard]] std::size_t walked(std::string_view line, std::span<const ColorSpan> spans,
                                 std::size_t depth, Mark &&mark)
{
    std::size_t span = 0;
    std::size_t column = 0;
    for (const char byte : line)
    {
        if (continues(byte))
        {
            continue;
        }
        ++column;
        if (!counted(byte, spans, span, column))
        {
            continue;
        }
        const bool opening = bracket_opens(byte);
        const std::size_t at = opening ? depth : lowered(depth);
        mark(Column{column}, at);
        depth = opening ? depth + 1 : at;
    }
    return depth;
}
} // namespace

bool bracket_skipped_role(SyntaxRole role) noexcept
{
    switch (role)
    {
    case SyntaxRole::comment:
    case SyntaxRole::string:
        return true;
    case SyntaxRole::keyword:
    case SyntaxRole::number:
    case SyntaxRole::type:
    case SyntaxRole::function:
    case SyntaxRole::constant:
    case SyntaxRole::operators:
    case SyntaxRole::error:
    case SyntaxRole::warning:
        return false;
    }
    std::unreachable();
}

std::size_t bracket_depth_after(std::string_view line, std::span<const ColorSpan> spans,
                                std::size_t depth) noexcept
{
    return walked(line, spans, depth, [](Column, std::size_t) noexcept {});
}

std::size_t bracket_depth_marks(std::string_view line, std::span<const ColorSpan> spans,
                                std::size_t depth, std::vector<BracketDepthMark> &marks)
{
    return walked(line, spans, depth, [&marks](Column column, std::size_t at)
                  { marks.push_back(BracketDepthMark{column, at}); });
}
} // namespace nenenib::core
