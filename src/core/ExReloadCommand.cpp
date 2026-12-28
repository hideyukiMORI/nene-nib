#include "ExReloadCommand.hpp"

#include "DisplayText.hpp"
#include "ExCommandAddress.hpp"
#include "ExDocumentRequest.hpp"
#include "ExDocumentVerb.hpp"
#include "ExFailure.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>

namespace nenenib::core
{
namespace
{
constexpr std::string_view edit_name = "edit";
static_assert(address_listed(edit_name, 1),
              "every Ex command name needs a row in ex_command_addresses");
// Vim の `:checkt[ime]`（短い形は 6 字）。
constexpr std::string_view checktime_name = "checktime";
constexpr std::size_t checktime_shortest = 6;
static_assert(address_listed(checktime_name, checktime_shortest),
              "every Ex command name needs a row in ex_command_addresses");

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

std::optional<std::expected<ExResult, ExEvaluationFailure>>
check_outside_command(std::string_view text)
{
    std::size_t letters = 0;
    while (letters < text.size() && is_letter(text[letters]))
    {
        ++letters;
    }
    const auto name = text.substr(0, letters);
    if (name.size() < checktime_shortest || !checktime_name.starts_with(name))
    {
        return std::nullopt;
    }
    if (!only_blanks(text.substr(letters)))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return ExResult{std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    DisplayText::parse(checktime_name).value(),
                    std::nullopt,
                    std::nullopt,
                    ExDocumentRequest{ExDocumentVerb::check_outside, std::nullopt, false}};
}
} // namespace nenenib::core
