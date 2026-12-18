#include "ExEvaluationFailure.hpp"

#include "DisplayText.hpp"
#include "ExArgumentRanges.hpp"
#include "ExOptionLetter.hpp"
#include "VimOptions.hpp"

#include <algorithm>
#include <string>

namespace nenenib::core
{
namespace
{
[[nodiscard]] DisplayText message_for(ExFailure failure)
{
    return ex_failure_message(failure);
}

[[nodiscard]] DisplayText message_for(const ThemeLookupFailure &failure)
{
    return theme_failure_message(failure);
}

[[nodiscard]] std::string_view trimmed_input(std::string_view input) noexcept
{
    const auto first = input.find_first_not_of(' ');
    return first == std::string_view::npos
               ? std::string_view{}
               : input.substr(first, input.find_last_not_of(' ') - first + 1);
}

// 引数の頭の option の名前（`features=` の名前の `_` も・`no` `inv` は落とさない）。
[[nodiscard]] std::string_view option_name(std::string_view argument) noexcept
{
    const auto stop = std::ranges::find_if_not(
        argument, [](char letter) { return detail::ex_option_letter(letter) || letter == '_'; });
    return argument.substr(0, static_cast<std::size_t>(stop - argument.begin()));
}

// 名前（`no` `inv` の後ろも）の表の行。
[[nodiscard]] std::optional<VimOptionRow> row_of(std::string_view name) noexcept
{
    return vim_option_named(name)
        .or_else(
            [name]
            { return name.starts_with("no") ? vim_option_named(name.substr(2)) : std::nullopt; })
        .or_else(
            [name]
            { return name.starts_with("inv") ? vim_option_named(name.substr(3)) : std::nullopt; });
}

[[nodiscard]] bool unknown_argument(std::string_view argument) noexcept
{
    const std::string_view name = option_name(argument);
    const bool negated = name.starts_with("no") && vim_option_known(name.substr(2));
    const bool inverted = name.starts_with("inv") && vim_option_known(name.substr(3));
    return !vim_option_known(name) && !negated && !inverted;
}

[[nodiscard]] bool refused_argument(std::string_view argument) noexcept
{
    const auto row = row_of(option_name(argument));
    return row.has_value() && row.value().treatment == VimOptionTreatment::refused;
}

// `:set` の行の、picked に当たる最初の引数（無ければ最初の引数）。`:set` の行でなければ値なし。
[[nodiscard]] std::optional<std::string_view>
set_argument(std::string_view input, bool (*picked)(std::string_view) noexcept)
{
    const auto ranges = ex_set_argument_ranges(input);
    if (!ranges.has_value() || ranges.value().empty())
    {
        return std::nullopt;
    }
    const auto part = [input](OffsetRange range)
    { return input.substr(range.begin.value, range.end.value - range.begin.value); };
    const auto found = std::ranges::find_if(ranges.value(), [&part, picked](OffsetRange range)
                                            { return picked(part(range)); });
    return part(found == ranges.value().end() ? ranges.value().front() : *found);
}

// 入力を添えた文（添えない失敗は値なし）。
[[nodiscard]] std::optional<std::string> input_text(ExFailure failure, std::string_view input)
{
    if (failure == ExFailure::unsupported_argument)
    {
        return "Not supported: " + std::string(trimmed_input(input));
    }
    if (failure == ExFailure::unknown_option)
    {
        // Vim の E518 は打った引数を添える（`E518: Unknown option: foo=1`・Vim 9.1
        // の実測・#2336）。
        const auto argument = set_argument(input, unknown_argument);
        return argument.transform([](std::string_view text)
                                  { return "E518: Unknown option: " + std::string(text); });
    }
    if (failure == ExFailure::refused_option)
    {
        const auto argument = set_argument(input, refused_argument);
        return argument.transform(
            [](std::string_view text)
            {
                return "Not supported in Nib: " + std::string(text) +
                       " (it changes how the text is read or saved)";
            });
    }
    return std::nullopt;
}
} // namespace

DisplayText ex_failure_message(const ExEvaluationFailure &failure)
{
    return std::visit([](const auto &value) { return message_for(value); }, failure);
}

DisplayText ex_failure_message(const ExEvaluationFailure &failure, std::string_view input)
{
    const auto *const reason = std::get_if<ExFailure>(&failure);
    const auto text = reason == nullptr ? std::nullopt : input_text(*reason, input);
    if (!text.has_value())
    {
        return ex_failure_message(failure);
    }
    // 打った命令は入力行の上限まで長くなるので、知らせの 1 行に切る（#1616・切り方は 1 本）。
    const auto message = clipped_display_text(text.value());
    return message ? message.value() : ex_failure_message(failure);
}
} // namespace nenenib::core
