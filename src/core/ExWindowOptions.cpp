#include "ExWindowOptions.hpp"

#include "DisplayText.hpp"
#include "ExFeatureOptions.hpp"
#include "VimIndent.hpp"

#include <charconv>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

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

// `shiftwidth=N` の N。数の形（基数・負・範囲の外）は前の読み（ExResult.cpp の number_assigned）が
// 10 進の `shiftwidth=N` へ写してあるので、ここは 10 進だけを読む。読めなければ値なし。
[[nodiscard]] std::optional<std::size_t> decimal_value(std::string_view text) noexcept
{
    std::size_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
    {
        return std::nullopt;
    }
    return value;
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
        const auto width = decimal_value(option.substr(width_head.size()));
        if (!width.has_value())
        {
            return std::nullopt;
        }
        indent.shift_width = width.value();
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
    else
    {
        return std::nullopt;
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt, DisplayText::parse(message).value()};
    result.indent = indent;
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
    return indent_option(option, window);
}
} // namespace nenenib::core::detail
