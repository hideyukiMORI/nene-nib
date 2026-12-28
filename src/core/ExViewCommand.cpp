#include "ExViewCommand.hpp"

#include "DisplayText.hpp"
#include "ExCommandAddress.hpp"
#include "ExFailure.hpp"
#include "ExViewName.hpp"
#include "ExViewRequest.hpp"
#include "ExViewVerb.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::core
{
namespace
{
constexpr std::array<ExViewName, 8> view_names{{
    {"registers", 3, ExViewVerb::registers, true},
    {"display", 2, ExViewVerb::registers, true},
    {"jumps", 2, ExViewVerb::jumps, false},
    {"changes", 7, ExViewVerb::changes, false},
    {"messages", 3, ExViewVerb::messages, false},
    {"file", 1, ExViewVerb::file, false},
    {"ascii", 2, ExViewVerb::ascii, false},
    {"pwd", 2, ExViewVerb::working_folder, false},
}};
static_assert(addresses_listed(view_names),
              "every Ex command name needs a row in ex_command_addresses");

constexpr std::string_view clear_argument = "clear";

[[nodiscard]] std::size_t letters_of(std::string_view text) noexcept
{
    const auto end = std::ranges::find_if_not(text, [](char letter)
                                              { return (letter >= 'a' && letter <= 'z'); });
    return static_cast<std::size_t>(end - text.begin());
}

[[nodiscard]] std::string_view skipped_spaces(std::string_view text) noexcept
{
    while (text.starts_with(' '))
    {
        text.remove_prefix(1);
    }
    while (text.ends_with(' '))
    {
        text.remove_suffix(1);
    }
    return text;
}

// 引数を読んだ要求。`:reg` `:di` は残りの全部が名前の字の列、`:mes` は `clear` だけ、ほかは
// 引数を取らない（E488）。
[[nodiscard]] std::expected<ExViewRequest, ExFailure> request_of(const ExViewName &row,
                                                                 std::string_view argument)
{
    if (row.takes_names)
    {
        return ExViewRequest{row.verb, std::string(argument)};
    }
    if (argument.empty())
    {
        return ExViewRequest{row.verb, {}};
    }
    if (row.verb == ExViewVerb::messages && argument == clear_argument)
    {
        return ExViewRequest{ExViewVerb::clear_messages, {}};
    }
    return std::unexpected(ExFailure::trailing_characters);
}
} // namespace

std::optional<std::expected<ExResult, ExEvaluationFailure>> view_command(std::string_view text)
{
    const std::size_t length = letters_of(text);
    const std::string_view name = text.substr(0, length);
    const auto row = std::ranges::find_if(
        view_names, [name](const ExViewName &entry)
        { return name.size() >= entry.shortest && entry.name.starts_with(name); });
    if (row == view_names.end())
    {
        return std::nullopt;
    }
    std::string_view rest = text.substr(length);
    if (rest.starts_with('!'))
    {
        return std::unexpected(ExFailure::no_bang_allowed);
    }
    if (!row->takes_names && !rest.empty() && rest.front() != ' ')
    {
        return std::unexpected(ExFailure::trailing_characters);
    }
    auto request = request_of(*row, skipped_spaces(rest));
    if (!request)
    {
        return std::unexpected(request.error());
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse(row->name).value()};
    result.view = std::move(request).value();
    return result;
}
} // namespace nenenib::core
