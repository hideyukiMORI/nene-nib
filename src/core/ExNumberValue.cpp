#include "ExNumberValue.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace nenenib::core::detail
{
namespace
{
constexpr std::uint64_t value_limit = 2147483647;

// 数の値の基数（#1561）。`08` は 10 進の 8（実測）。
[[nodiscard]] std::pair<std::string_view, int> number_base(std::string_view text) noexcept
{
    constexpr int hexadecimal = 16;
    constexpr int octal = 8;
    constexpr int binary = 2;
    constexpr int decimal = 10;
    if (text.size() > 2 && text.front() == '0' && (text[1] == 'x' || text[1] == 'X'))
    {
        return {text.substr(2), hexadecimal};
    }
    if (text.size() > 2 && text.front() == '0' && (text[1] == 'b' || text[1] == 'B'))
    {
        return {text.substr(2), binary};
    }
    if (text.size() > 1 && text.front() == '0' &&
        std::ranges::none_of(text, [](char letter) { return letter == '8' || letter == '9'; }))
    {
        return {text.substr(1), octal};
    }
    return {text, decimal};
}
} // namespace

std::optional<std::uint64_t> number_value(std::string_view text) noexcept
{
    const auto [digits, base] = number_base(text);
    std::uint64_t value = 0;
    const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), value, base);
    if (digits.empty() || parsed.ec != std::errc{} || parsed.ptr != digits.data() + digits.size() ||
        digits.front() == '+' || digits.front() == '-')
    {
        return std::nullopt;
    }
    return value <= value_limit ? std::optional{value} : std::nullopt;
}

std::optional<std::uint64_t> operated(char operation, std::uint64_t current,
                                      std::uint64_t value) noexcept
{
    std::uint64_t result = value;
    if (operation == '+')
    {
        result = current + value;
    }
    if (operation == '-')
    {
        if (value > current)
        {
            return std::nullopt;
        }
        result = current - value;
    }
    if (operation == '^')
    {
        if (value != 0 && current > value_limit / value)
        {
            return std::nullopt;
        }
        result = current * value;
    }
    return result <= value_limit ? std::optional{result} : std::nullopt;
}

bool numeric_text(std::string_view text) noexcept
{
    if (text.starts_with('-'))
    {
        text.remove_prefix(1);
    }
    const auto [digits, base] = number_base(text);
    std::uint64_t value = 0;
    const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), value, base);
    return !digits.empty() && digits.front() != '+' && digits.front() != '-' &&
           parsed.ptr == digits.data() + digits.size() &&
           (parsed.ec == std::errc{} || parsed.ec == std::errc::result_out_of_range);
}
} // namespace nenenib::core::detail
