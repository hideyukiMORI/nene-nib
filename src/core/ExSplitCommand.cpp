#include "ExSplitCommand.hpp"

#include "DisplayText.hpp"
#include "ExCommandAddress.hpp"
#include "ExDocumentPath.hpp"
#include "ExFailure.hpp"
#include "ExWindowCommand.hpp"
#include "ExWindowName.hpp"

#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>
#include <utility>

namespace nenenib::core
{
namespace
{
// 名前の表（CPP-012）。省略は Vim 9.1 の最短の形から完全な形までの前方一致（`:sp` `:vs` `:vne`
// `:clo`）。`:new` は完全な形だけ。
constexpr std::array<ExWindowName, 5> split_names{{{"split", 2, ExWindowCommand::split_horizontal},
                                                   {"vsplit", 2, ExWindowCommand::split_vertical},
                                                   {"new", 3, ExWindowCommand::new_horizontal},
                                                   {"vnew", 3, ExWindowCommand::new_vertical},
                                                   {"close", 3, ExWindowCommand::close}}};
static_assert(addresses_listed(split_names),
              "every Ex command name needs a row in ex_command_addresses");

using ExSplitResult = std::expected<ExResult, ExEvaluationFailure>;

[[nodiscard]] bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

[[nodiscard]] std::size_t letters_of(std::string_view text) noexcept
{
    std::size_t length = 0;
    while (length < text.size() && is_letter(text[length]))
    {
        ++length;
    }
    return length;
}

[[nodiscard]] std::string_view trimmed_blanks(std::string_view text) noexcept
{
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t'))
    {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t'))
    {
        text.remove_suffix(1);
    }
    return text;
}

[[nodiscard]] std::optional<ExWindowName> row_of(std::string_view name) noexcept
{
    for (const ExWindowName &row : split_names)
    {
        if (name.size() >= row.shortest && row.name.starts_with(name))
        {
            return row;
        }
    }
    return std::nullopt;
}

[[nodiscard]] ExResult answered(const ExWindowName &row)
{
    ExResult result{std::nullopt, std::nullopt, std::nullopt, DisplayText::parse(row.name).value()};
    result.window = row.command;
    return result;
}

// `:clo[se][!]`。2 枠の Nib では `!` で捨てる物が無いので、受けて形を変えない。引数は受けない。
[[nodiscard]] ExSplitResult closed(const ExWindowName &row, std::string_view argument)
{
    if (!argument.empty())
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return answered(row);
}

// 分ける命令の引数。空か、空白に続くファイル名 1 つ（`:tabedit {file}` と同じ読み）。`!`
// は受けない。
[[nodiscard]] ExSplitResult split_with(const ExWindowName &row, bool bang, std::string_view suffix,
                                       std::string_view argument)
{
    if (bang)
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    if (argument.empty())
    {
        return answered(row);
    }
    if (!suffix.starts_with(' ') && !suffix.starts_with('\t'))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    auto path = ex_document_path(argument);
    if (!path)
    {
        return std::unexpected(path.error());
    }
    ExResult result = answered(row);
    result.window_path = std::move(path).value();
    return result;
}
} // namespace

std::optional<std::expected<ExResult, ExEvaluationFailure>> split_command(std::string_view text)
{
    const std::string_view command = trimmed_blanks(text);
    const std::size_t letters = letters_of(command);
    const auto row = row_of(command.substr(0, letters));
    if (!row.has_value())
    {
        return std::nullopt;
    }
    std::string_view suffix = command.substr(letters);
    const bool bang = suffix.starts_with('!');
    if (bang)
    {
        suffix.remove_prefix(1);
    }
    const std::string_view argument = trimmed_blanks(suffix);
    if (row.value().command == ExWindowCommand::close)
    {
        return closed(row.value(), argument);
    }
    return split_with(row.value(), bang, suffix, argument);
}
} // namespace nenenib::core
