#include "ExWindowOptions.hpp"

#include "DisplayText.hpp"
#include "ExFeatureOptions.hpp"
#include "ExNumberValue.hpp"
#include "VimIndent.hpp"

#include <cstddef>
#include <cstdint>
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

// `joinspaces` `nojoinspaces`（#2367・D178）。wrapscan と同じく保存しない Vim の状態で、文言は
// `joinspaces=on` の形。joinspaces の形でなければ値なし。
[[nodiscard]] std::optional<ExResult> joinspaces_option(std::string_view option)
{
    if (option != "joinspaces" && option != "nojoinspaces")
    {
        return std::nullopt;
    }
    const bool wanted = option == "joinspaces";
    ExResult result{std::nullopt, std::nullopt, std::nullopt, switch_message("joinspaces", wanted)};
    result.joinspaces = wanted;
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
    // 'smartindent'（#2194 の段 1）。字下げの値と同じく settings.v8 に保存する。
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

// 'softtabstop' の名前（#1991 の段 B）。
constexpr std::string_view soft_tab_name = "softtabstop";

// 符号つきの値（Vim の vim_str2nr の `-`）。大きさは number_value の読みと範囲（0〜2147483647）。
[[nodiscard]] std::optional<std::int64_t> signed_value(std::string_view text) noexcept
{
    const bool negative = text.starts_with('-');
    const auto size = number_value(negative ? text.substr(1) : text);
    if (!size.has_value())
    {
        return std::nullopt;
    }
    const auto value = static_cast<std::int64_t>(size.value());
    return negative ? -value : value;
}

// `+=` `-=` `^=` の計算（Vim の OP_ADDING・OP_REMOVING・OP_PREPENDING は掛け算）。
[[nodiscard]] std::int64_t signed_operated(char operation, std::int64_t current,
                                           std::int64_t value) noexcept
{
    if (operation == '+')
    {
        return current + value;
    }
    if (operation == '-')
    {
        return current - value;
    }
    return current * value;
}

// 'softtabstop' の名前の後ろ rest が置く値。外側の値なしは値を変える書き方でない（問いなど）、
// 内側の値なしは数でない値。
using SoftTabWanted = std::optional<std::optional<std::int64_t>>;
[[nodiscard]] SoftTabWanted soft_tab_wanted(std::string_view rest, std::int64_t current)
{
    if (rest == "&" || rest == "&vim" || rest == "&vi")
    {
        return std::optional<std::int64_t>{VimIndent{}.soft_tab_stop};
    }
    if (rest == "<")
    {
        return std::optional<std::int64_t>{current};
    }
    if (rest.starts_with('='))
    {
        return signed_value(rest.substr(1));
    }
    const bool operating =
        rest.size() > 1 && rest[1] == '=' && (rest[0] == '+' || rest[0] == '-' || rest[0] == '^');
    if (!operating)
    {
        return std::nullopt;
    }
    return signed_value(rest.substr(2))
        .transform([current, operation = rest[0]](std::int64_t value)
                   { return signed_operated(operation, current, value); });
}

// `softtabstop=N`（写した後の形）と問い（`softtabstop` `softtabstop?`）。値は答えの indent に
// 置き、文言は `shiftwidth=N` と同じ `softtabstop=N`。'softtabstop' の形でなければ空。
[[nodiscard]] std::optional<ExResult> soft_tab_option(std::string_view option,
                                                      const ExWindowState &window)
{
    if (!option.starts_with(soft_tab_name))
    {
        return std::nullopt;
    }
    const std::string_view rest = option.substr(soft_tab_name.size());
    VimIndent indent = window.indent;
    const bool asking = rest.empty() || rest == "?";
    if (!asking)
    {
        const auto value = rest.starts_with('=') ? signed_value(rest.substr(1)) : std::nullopt;
        if (!value.has_value())
        {
            return std::nullopt;
        }
        indent.soft_tab_stop = static_cast<std::int32_t>(value.value());
    }
    const std::string message =
        std::string(soft_tab_name) + "=" + std::to_string(indent.soft_tab_stop);
    ExResult result{std::nullopt, std::nullopt, std::nullopt, DisplayText::parse(message).value()};
    if (!asking)
    {
        result.indent = indent;
    }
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
    auto joinspaces = joinspaces_option(option);
    if (joinspaces.has_value())
    {
        return joinspaces;
    }
    auto restore = restore_window_option(option);
    if (restore.has_value())
    {
        return restore;
    }
    auto soft = soft_tab_option(option, window);
    if (soft.has_value())
    {
        return soft;
    }
    return indent_option(option, window);
}

std::optional<std::expected<std::string, ExEvaluationFailure>>
soft_tab_rewritten(std::string_view option, const ExWindowState &window)
{
    if (!option.starts_with(soft_tab_name))
    {
        return std::nullopt;
    }
    const auto wanted =
        soft_tab_wanted(option.substr(soft_tab_name.size()), window.indent.soft_tab_stop);
    if (!wanted.has_value())
    {
        return std::nullopt;
    }
    constexpr std::int64_t limit = 2147483647;
    const auto &value = wanted.value();
    if (!value.has_value() || value.value() > limit || value.value() < -limit)
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    return std::string(soft_tab_name) + "=" + std::to_string(value.value());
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
