#include "ExDocumentPath.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::core
{
namespace
{
[[nodiscard]] bool unsupported_filename_character(char value) noexcept
{
    return value == '%' || value == '#' || value == '$' || value == '~' || value == '*' ||
           value == '?' || value == '`' || value == '"' || value == '<' || value == '>' ||
           value == '!';
}
} // namespace

std::expected<FilePath, ExFailure> ex_document_path(std::string_view text)
{
    if (text.starts_with('+') || std::ranges::any_of(text, unsupported_filename_character))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    std::string path;
    for (std::size_t index = 0; index < text.size(); ++index)
    {
        if (text[index] == '\\' && index + 1 < text.size() && text[index + 1] == ' ')
        {
            ++index;
        }
        path += text[index];
    }
    auto parsed = FilePath::parse(path);
    if (!parsed)
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return std::move(parsed).value();
}
} // namespace nenenib::core
