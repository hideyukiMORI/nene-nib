#include "EmmetExtract.hpp"

#include <string>

namespace nenenib::core
{
namespace
{
[[nodiscard]] constexpr bool is_abbreviation_character(char letter) noexcept
{
    constexpr std::string_view marks = "#.*:$-_!@%^+>/";
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
           (letter >= '0' && letter <= '9') || marks.find(letter) != std::string_view::npos;
}

[[nodiscard]] constexpr char opening_of(char closing) noexcept
{
    return closing == ')' ? '(' : closing == ']' ? '[' : '{';
}

// HTML の名前の 1 字（上流の extract の isIdent と同じ集合: 英字・数字・`-`・`:`）。
[[nodiscard]] constexpr bool is_tag_name_character(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
           (letter >= '0' && letter <= '9') || letter == '-' || letter == ':';
}

// end の手前の `>` が HTML のタグを閉じるか（同じ窓の最後の `<` から `>` までに `>` が無く、`<` の
// 次が名前の 1 字か `/`・`<2>` `<->` `<:a>` も上流と同じくタグ）。
[[nodiscard]] bool closes_tag(std::string_view before, std::size_t end) noexcept
{
    const std::size_t angle = before.rfind('<', end - 1);
    if (angle == std::string_view::npos || angle + 1 >= end - 1)
    {
        return false;
    }
    const char first = before[angle + 1];
    return (is_tag_name_character(first) || first == '/') &&
           before.substr(angle + 1, end - angle - 2).find('>') == std::string_view::npos;
}

// 開く括弧で、待っている閉じる括弧と対応すれば外して true。
[[nodiscard]] bool opened(std::string &waiting, char letter)
{
    if (waiting.empty() || opening_of(waiting.back()) != letter)
    {
        return false;
    }
    waiting.pop_back();
    return true;
}

// end の手前の 1 文字を省略記法に含めるか。waiting は右から読んだ閉じる括弧の待ち。
[[nodiscard]] bool takes(std::string &waiting, std::string_view before, std::size_t end)
{
    const char letter = before[end - 1];
    const bool in_text = waiting.find('}') != std::string::npos;
    if (in_text && letter != '{')
    {
        waiting.append(letter == '}' ? "}" : "");
        return true;
    }
    if (letter == ')' || letter == ']' || letter == '}')
    {
        waiting.push_back(letter);
        return true;
    }
    if (letter == '(' || letter == '[' || letter == '{')
    {
        return opened(waiting, letter);
    }
    if (waiting.find(']') != std::string::npos)
    {
        return true;
    }
    return is_abbreviation_character(letter) && !(letter == '>' && closes_tag(before, end));
}
} // namespace

std::optional<std::size_t> emmet_abbreviation_start(std::string_view before)
{
    std::string waiting;
    std::size_t start = before.size();
    while (start > 0 && takes(waiting, before, start))
    {
        --start;
    }
    if (!waiting.empty())
    {
        return std::nullopt;
    }
    const std::size_t first = before.find_first_not_of("*+>^", start);
    if (first == std::string_view::npos || first >= before.size())
    {
        return std::nullopt;
    }
    return first;
}
} // namespace nenenib::core
