#include "ExReloadCommand.hpp"

#include "DisplayText.hpp"
#include "ExDocumentRequest.hpp"
#include "ExDocumentVerb.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>

namespace nenenib::core
{
namespace
{
constexpr std::string_view edit_name = "edit";

[[nodiscard]] bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

// 空白と Tab だけか（STL の検索の memchr を core の外へ出さない・ARC-003）。
[[nodiscard]] bool only_blanks(std::string_view text) noexcept
{
    for (const char letter : text)
    {
        if (letter != ' ' && letter != '\t')
        {
            return false;
        }
    }
    return true;
}
} // namespace

std::optional<std::expected<ExResult, ExEvaluationFailure>> reload_command(std::string_view text)
{
    std::size_t letters = 0;
    while (letters < text.size() && is_letter(text[letters]))
    {
        ++letters;
    }
    const auto name = text.substr(0, letters);
    const auto suffix = text.substr(letters);
    if (name.empty() || !edit_name.starts_with(name) || !suffix.starts_with('!') ||
        !only_blanks(suffix.substr(1)))
    {
        return std::nullopt;
    }
    return ExResult{std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    DisplayText::parse("edit!").value(),
                    std::nullopt,
                    std::nullopt,
                    ExDocumentRequest{ExDocumentVerb::reload, std::nullopt, false}};
}
} // namespace nenenib::core
