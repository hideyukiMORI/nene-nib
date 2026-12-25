#include "VimSearchCommand.hpp"

#include "ExSubstituteCommand.hpp"

#include <algorithm>
#include <charconv>
#include <limits>
#include <string>
#include <system_error>

namespace nenenib::core
{
namespace
{
[[nodiscard]] char separator_of(VimSearchDirection direction) noexcept
{
    return direction == VimSearchDirection::forward ? '/' : '?';
}

[[nodiscard]] bool digit(char letter) noexcept
{
    return letter >= '0' && letter <= '9';
}

// 閉じる区切りの後ろの足し（`e` `s` `b` と数）と、その長さ。`s` `b` だけの足しは足し無しと同じ。
[[nodiscard]] std::pair<std::optional<VimSearchOffset>, std::size_t>
offset_read(std::string_view text) noexcept
{
    if (text.empty())
    {
        return {std::nullopt, 0};
    }
    const char first = text.front();
    const bool end = first == 'e';
    const std::size_t letter = end || first == 's' || first == 'b' ? 1 : 0;
    const auto [amount, length] = vim_search_amount(text.substr(letter));
    if (letter == 0)
    {
        return {length > 0 ? std::optional{VimSearchOffset{VimSearchOffsetKind::line, amount}}
                           : std::nullopt,
                length};
    }
    const VimSearchOffset offset{end ? VimSearchOffsetKind::end : VimSearchOffsetKind::begin,
                                 amount};
    return {end || amount != 0 ? std::optional{offset} : std::nullopt, letter + length};
}
} // namespace

VimSearchCommand vim_search_command(std::string_view text, VimSearchDirection direction) noexcept
{
    const std::size_t end = ex_pattern_end(text, separator_of(direction));
    VimSearchCommand command{text.substr(0, end), end < text.size(), std::nullopt, std::nullopt};
    if (!command.closed)
    {
        return command;
    }
    const std::string_view tail = text.substr(end + 1);
    const auto [offset, length] = offset_read(tail);
    command.offset = offset;
    if (tail.substr(length).starts_with(';'))
    {
        command.next = tail.substr(length + 1);
    }
    return command;
}

std::pair<std::int64_t, std::size_t> vim_search_amount(std::string_view text) noexcept
{
    const bool negative = text.starts_with('-');
    const std::size_t sign = negative || text.starts_with('+') ? 1 : 0;
    std::size_t end = sign;
    while (end < text.size() && digit(text[end]))
    {
        ++end;
    }
    if (end == 0)
    {
        return {0, 0};
    }
    std::int64_t amount = 1;
    if (end > sign)
    {
        const auto parsed = std::from_chars(text.data() + sign, text.data() + end, amount);
        // 行番号と足してもあふれない大きさで止める（本文の外はどれも同じ答えになる）。
        constexpr std::int64_t limit = std::numeric_limits<std::int64_t>::max() / 4;
        amount = parsed.ec == std::errc{} ? std::min(amount, limit) : limit;
    }
    return {negative ? -amount : amount, end};
}

std::expected<VimPattern, VimPatternFailure> vim_search_pattern(std::string_view pattern,
                                                                VimSearchDirection direction,
                                                                VimPatternCase letter_case)
{
    auto parsed = VimPattern::parse(pattern, direction, letter_case);
    if (parsed.has_value() || parsed.error() != VimPatternFailure::offset)
    {
        return parsed;
    }
    const std::size_t open = ex_unclosed_collection(pattern);
    if (open == pattern.size())
    {
        return parsed;
    }
    std::string escaped{pattern.substr(0, open + 1)};
    for (std::size_t at = open + 1; at < pattern.size(); ++at)
    {
        const bool paired = pattern[at] == '\\' && at + 1 < pattern.size();
        if (pattern[at] == separator_of(direction))
        {
            escaped += '\\';
        }
        escaped += pattern[at];
        if (paired)
        {
            ++at;
            escaped += pattern[at];
        }
    }
    return VimPattern::parse(escaped, direction, letter_case);
}
} // namespace nenenib::core
