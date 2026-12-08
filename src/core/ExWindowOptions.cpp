#include "ExWindowOptions.hpp"

#include "DisplayText.hpp"
#include "ExFeatureOptions.hpp"
#include "ExNumberValue.hpp"
#include "VimIndent.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::core::detail
{
namespace
{
// `wrapscan` `nowrapscan`（#1561）。incsearch と同じく保存しない Vim の状態で、文言は
// `wrapscan=on` の形。wrapscan の形でなければ値なし。
[[nodiscard]] std::optional<ExResult> wrapscan_option(std::string_view option)
{
    if (option != "wrapscan" && option != "nowrapscan")
    {
        return std::nullopt;
    }
    const bool wanted = option == "wrapscan";
    ExResult result{std::nullopt, std::nullopt, std::nullopt, switch_message("wrapscan", wanted)};
    result.wrapscan = wanted;
    return result;
}

// 字下げの値（ADR 0196 の段 1）。文言は `set wrap` と同じ `name=on` の形と、数は問いと同じ
// `shiftwidth=N`。字下げの形でなければ値なし。
[[nodiscard]] std::optional<ExResult> indent_option(std::string_view option,
                                                    const ExWindowState &window)
{
    VimIndent indent = window.indent;
    std::string message;
    constexpr std::string_view width_head = "shiftwidth=";
    if (option.starts_with(width_head))
    {
        const auto width = number_value(option.substr(width_head.size()));
        if (!width.has_value())
        {
            return std::nullopt;
        }
        indent.shift_width = static_cast<std::size_t>(width.value());
        message = std::string(option);
    }
    else if (option == "expandtab" || option == "noexpandtab")
    {
        indent.expand_tab = option == "expandtab";
        message = std::string(switch_message("expandtab", indent.expand_tab).text());
    }
    else if (option == "shiftround" || option == "noshiftround")
    {
        indent.shift_round = option == "shiftround";
        message = std::string(switch_message("shiftround", indent.shift_round).text());
    }
    // 'smartindent'（#2194 の段 1）。字下げの値と同じ窓の記憶で、保存しない。
    else if (option == "smartindent" || option == "nosmartindent")
    {
        indent.smart_indent = option == "smartindent";
        message = std::string(switch_message("smartindent", indent.smart_indent).text());
    }
    else
    {
        return std::nullopt;
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt, DisplayText::parse(message).value()};
    result.indent = indent;
    return result;
}

// `restorewindow` `norestorewindow`（ADR 0199 の決定 10）。wrapscan と同じ `restorewindow=on` の
// 文言。値を window.v1 に書くのは controller。
[[nodiscard]] std::optional<ExResult> restore_window_option(std::string_view option)
{
    if (option != "restorewindow" && option != "norestorewindow")
    {
        return std::nullopt;
    }
    const bool wanted = option == "restorewindow";
    ExResult result{std::nullopt, std::nullopt, std::nullopt,
                    switch_message("restorewindow", wanted)};
    result.restore_window = wanted;
    return result;
}
} // namespace

std::optional<ExResult> window_option(std::string_view option, const ExWindowState &window)
{
    auto wrapscan = wrapscan_option(option);
    if (wrapscan.has_value())
    {
        return wrapscan;
    }
    auto restore = restore_window_option(option);
    if (restore.has_value())
    {
        return restore;
    }
    return indent_option(option, window);
}

std::expected<ExResult, ExEvaluationFailure> shift_width_refusal(std::string_view option,
                                                                 const ExWindowState &window,
                                                                 ExEvaluationFailure failure)
{
    constexpr std::string_view name = "shiftwidth";
    const std::size_t equals = option.find('=');
    const std::string_view head = option.substr(0, equals);
    const bool named =
        head == name || (head.size() == name.size() + 1 && head.starts_with(name) &&
                         (head.back() == '+' || head.back() == '-' || head.back() == '^'));
    if (equals == std::string_view::npos || !named || !numeric_text(option.substr(equals + 1)))
    {
        return std::unexpected(failure);
    }
    VimIndent indent = window.indent;
    indent.shift_width = vim_tab_stop;
    ExResult result{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse("shiftwidth=" + std::to_string(vim_tab_stop)).value()};
    result.indent = indent;
    result.stopped = failure;
    return result;
}

bool reads_restore_window(std::string_view option) noexcept
{
    constexpr std::string_view name = "restorewindow";
    const bool inverted = option.starts_with("inv");
    if (inverted)
    {
        option.remove_prefix(3);
    }
    else if (option.starts_with("no"))
    {
        option.remove_prefix(2);
    }
    if (inverted)
    {
        return option == name;
    }
    return option.size() == name.size() + 1 && option.starts_with(name) &&
           (option.back() == '!' || option.back() == '?' || option.back() == '<');
}
} // namespace nenenib::core::detail
