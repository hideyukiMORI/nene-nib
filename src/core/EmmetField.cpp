#include "EmmetField.hpp"

namespace nenenib::core
{
namespace
{
// 跳び先の番号の桁の上限（それより長い列は印として読まず、文字のまま書く）。
constexpr std::size_t field_digit_limit = 6;

[[nodiscard]] constexpr bool is_digit(char letter) noexcept
{
    return letter >= '0' && letter <= '9';
}

// at からの 1 字の長さ（逃がし `\x` は 2 字）。
[[nodiscard]] std::size_t letter_size(std::string_view text, std::size_t at) noexcept
{
    return text[at] == '\\' && at + 1 < text.size() ? 2U : 1U;
}

} // namespace

std::size_t emmet_closing_brace(std::string_view text, std::size_t from) noexcept
{
    std::size_t depth = 1;
    for (std::size_t at = from; at < text.size(); at += letter_size(text, at))
    {
        depth += text[at] == '{' ? 1U : 0U;
        depth -= text[at] == '}' ? 1U : 0U;
        if (depth == 0)
        {
            return at;
        }
    }
    return std::string_view::npos;
}

std::optional<EmmetField> emmet_field_at(std::string_view text, std::size_t mark)
{
    if (mark + 1 >= text.size() || text[mark + 1] != '{')
    {
        return std::nullopt;
    }
    std::size_t at = mark + 2;
    std::size_t index = 0;
    while (at < text.size() && is_digit(text[at]) && at - mark - 2 < field_digit_limit)
    {
        index = index * 10U + static_cast<std::size_t>(text[at] - '0');
        ++at;
    }
    if (at == mark + 2 || at >= text.size() || (text[at] != '}' && text[at] != ':'))
    {
        return std::nullopt;
    }
    const std::size_t close = text[at] == '}' ? at : emmet_closing_brace(text, at + 1);
    if (close == std::string_view::npos)
    {
        return std::nullopt;
    }
    return EmmetField{mark, index, close};
}

std::optional<EmmetField> emmet_first_field(std::string_view text)
{
    for (std::size_t at = text.find_first_of("\\$"); at != std::string_view::npos;
         at = text.find_first_of("\\$", at + letter_size(text, at)))
    {
        const auto field = text[at] == '$' ? emmet_field_at(text, at) : std::nullopt;
        if (field.has_value())
        {
            return field;
        }
    }
    return std::nullopt;
}
} // namespace nenenib::core
