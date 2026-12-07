#include "ReloadSpan.hpp"

#include <algorithm>
#include <cstddef>

namespace nenenib::core
{
namespace
{
// at の字がコードポイントの続きのバイトか。
[[nodiscard]] bool continuation(std::string_view text, std::size_t at) noexcept
{
    return at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0U) == 0x80U;
}

// at が字の途中か（コードポイントの続きのバイトの前か、CRLF の CR と LF
// の間）。区間の端に置けない。
[[nodiscard]] bool inside(std::string_view text, std::size_t at) noexcept
{
    return continuation(text, at) ||
           (at > 0 && at < text.size() && text[at - 1] == '\r' && text[at] == '\n');
}

// 共通の頭のバイト数（両方の本文で字の境目まで戻す）。
[[nodiscard]] std::size_t common_head(std::string_view before, std::string_view after) noexcept
{
    const std::size_t limit = std::min(before.size(), after.size());
    std::size_t length = 0;
    while (length < limit && before[length] == after[length])
    {
        ++length;
    }
    while (length > 0 && (inside(before, length) || inside(after, length)))
    {
        --length;
    }
    return length;
}

// 頭の後ろに残る共通の尻のバイト数（両方の本文で字の境目まで戻す）。
[[nodiscard]] std::size_t common_tail(std::string_view before, std::string_view after,
                                      std::size_t head) noexcept
{
    const std::size_t limit = std::min(before.size(), after.size()) - head;
    std::size_t length = 0;
    while (length < limit && before[before.size() - 1 - length] == after[after.size() - 1 - length])
    {
        ++length;
    }
    while (length > 0 &&
           (inside(before, before.size() - length) || inside(after, after.size() - length)))
    {
        --length;
    }
    return length;
}
} // namespace

ReloadSpan reload_span(std::string_view before, std::string_view after, Offset caret)
{
    const std::size_t head = common_head(before, after);
    const std::size_t tail = common_tail(before, after, head);
    const std::size_t end_before = before.size() - tail;
    const std::size_t end_after = after.size() - tail;
    std::size_t placed = caret.value;
    if (placed >= end_before && placed > head)
    {
        placed = std::min(placed - end_before + end_after, after.size());
    }
    else if (placed > head)
    {
        placed = std::min(placed, end_after);
        while (placed > head && inside(after, placed))
        {
            --placed;
        }
    }
    return ReloadSpan{OffsetRange{Offset{head}, Offset{end_before}},
                      std::string(after.substr(head, end_after - head)), Offset{placed}};
}
} // namespace nenenib::core
