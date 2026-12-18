#include "ExSetText.hpp"

#include <cstddef>

namespace nenenib::core::detail
{
std::string_view ex_trimmed(std::string_view text) noexcept
{
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos)
    {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

std::string_view ex_uncommented(std::string_view text) noexcept
{
    std::size_t end = text.size();
    for (std::size_t at = 0; at < text.size(); ++at)
    {
        if (text[at] == '"' && (at == 0 || text[at - 1] != '\\'))
        {
            end = at;
            break;
        }
    }
    while (end > 0 && ex_set_blank(text[end - 1]))
    {
        --end;
    }
    return text.substr(0, end);
}

std::string ex_without_tabs(std::string_view text)
{
    std::string kept;
    kept.reserve(text.size());
    for (const char letter : text)
    {
        if (letter != '\t')
        {
            kept.push_back(letter);
        }
    }
    return kept;
}

bool ex_reads_tabs(std::string_view text, bool (*is_set_name)(std::string_view) noexcept)
{
    std::size_t begin = 0;
    while (begin < text.size() && ex_set_blank(text[begin]))
    {
        ++begin;
    }
    std::size_t end = begin;
    while (end < text.size() && !ex_set_blank(text[end]))
    {
        ++end;
    }
    const std::string_view name = text.substr(begin, end - begin);
    return name == "colorscheme" || is_set_name(name);
}
} // namespace nenenib::core::detail
