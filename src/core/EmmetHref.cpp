#include "EmmetHref.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace nenenib::core
{
namespace
{
[[nodiscard]] constexpr bool is_lower_or_digit(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9');
}

// 正規表現の `\w`。
[[nodiscard]] constexpr bool is_word(char letter) noexcept
{
    return is_lower_or_digit(letter) || (letter >= 'A' && letter <= 'Z') || letter == '_';
}

// 上流の urlRegex `^((https?:|ftp:|file:)?\/\/|(www|ftp)\.)[^ ]*$`。
[[nodiscard]] bool is_url(std::string_view text) noexcept
{
    constexpr std::array<std::string_view, 7> heads{"http://", "https://", "ftp://", "file://",
                                                    "//",      "www.",     "ftp."};
    return !text.contains(' ') && std::ranges::any_of(heads, [text](std::string_view head)
                                                      { return text.starts_with(head); });
}

// 上流の emailRegex `^[a-z0-9._%+-]+@[a-z0-9.-]+\.[a-z]{2,5}$`。
[[nodiscard]] bool is_email(std::string_view text) noexcept
{
    const std::size_t at = text.find('@');
    const std::size_t dot = text.rfind('.');
    if (at == std::string_view::npos || dot == std::string_view::npos || at == 0 || dot < at + 2)
    {
        return false;
    }
    const std::string_view name = text.substr(0, at);
    const std::string_view host = text.substr(at + 1, dot - at - 1);
    const std::string_view top = text.substr(dot + 1);
    return top.size() >= 2 && top.size() <= 5 &&
           std::ranges::all_of(name,
                               [](char letter)
                               {
                                   return is_lower_or_digit(letter) ||
                                          std::string_view{"._%+-"}.contains(letter);
                               }) &&
           std::ranges::all_of(
               host, [](char letter)
               { return is_lower_or_digit(letter) || letter == '.' || letter == '-'; }) &&
           std::ranges::all_of(top, [](char letter) { return letter >= 'a' && letter <= 'z'; });
}

// 上流の `/\w+:/`（字の直後の `:` がどこかに在るか）。
[[nodiscard]] bool has_scheme(std::string_view text) noexcept
{
    for (std::size_t at = text.find(':'); at != std::string_view::npos; at = text.find(':', at + 1))
    {
        if (at > 0 && is_word(text[at - 1]))
        {
            return true;
        }
    }
    return false;
}
} // namespace

std::string emmet_href(std::string_view text)
{
    if (is_url(text))
    {
        const bool whole = has_scheme(text) || text.starts_with("//");
        return (whole ? "" : "http://") + std::string(text);
    }
    return is_email(text) ? "mailto:" + std::string(text) : std::string{};
}
} // namespace nenenib::core
