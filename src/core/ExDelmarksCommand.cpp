#include "ExDelmarksCommand.hpp"

#include "DisplayText.hpp"
#include "ExDelmarksRequest.hpp"
#include "ExFailure.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::core
{
namespace
{
constexpr std::string_view delmarks_name = "delmarks";
constexpr std::size_t delmarks_shortest = 4;

// 字の種類（Vim の ex_delmarks は範囲の両端に同じ種類を求める）。種類はその種類の最初の字（a〜z は
// `a`・A〜Z は `A`・0〜9 は `0`）で表し、ほかの字は 0。
constexpr char other_kind = '\0';

[[nodiscard]] char kind_of(char letter) noexcept
{
    if (letter >= 'a' && letter <= 'z')
    {
        return 'a';
    }
    if (letter >= 'A' && letter <= 'Z')
    {
        return 'A';
    }
    if (letter >= '0' && letter <= '9')
    {
        return '0';
    }
    return other_kind;
}

[[nodiscard]] std::size_t letters_of(std::string_view text) noexcept
{
    std::size_t length = 0;
    while (length < text.size() && (kind_of(text[length]) == 'a' || kind_of(text[length]) == 'A'))
    {
        ++length;
    }
    return length;
}

// Nib が持たないので何もせずに受ける記号（Vim の ex_delmarks の `"` `[` `]` と区切りの空白）。
constexpr std::string_view kept_symbols = "\"[] ";

// 名前でない字（Vim の switch）。a〜z の外で Nib が持つのは `.` と `^` だけ。受けない字は偽。
[[nodiscard]] bool symbol_deleted(char letter, ExDelmarksRequest &request) noexcept
{
    if (letter == '.')
    {
        request.last_change = true;
        return true;
    }
    if (letter == '^')
    {
        request.last_insert = true;
        return true;
    }
    return std::ranges::contains(kept_symbols, letter);
}

// at の字から始まる範囲の終わりの字（範囲でなければ同じ字・`-` の後ろが同じ種類で手前でない字で
// なければ値なし）。
[[nodiscard]] std::optional<char> range_end(std::string_view argument, std::size_t at) noexcept
{
    const char from = argument[at];
    if (at + 1 >= argument.size() || argument[at + 1] != '-')
    {
        return from;
    }
    if (at + 2 >= argument.size() || kind_of(argument[at + 2]) != kind_of(from) ||
        argument[at + 2] < from)
    {
        return std::nullopt;
    }
    return argument[at + 2];
}

// 字か範囲 1 つ（at から）。読んだ長さ、受けなければ 0。
[[nodiscard]] std::size_t letter_deleted(std::string_view argument, std::size_t at,
                                         ExDelmarksRequest &request)
{
    const char from = argument[at];
    const char kind = kind_of(from);
    if (kind == other_kind)
    {
        return symbol_deleted(from, request) ? 1 : 0;
    }
    const auto end = range_end(argument, at);
    if (!end.has_value())
    {
        return 0;
    }
    const char to = end.value();
    const std::size_t length =
        to == from && (at + 1 >= argument.size() || argument[at + 1] != '-') ? 1 : 3;
    if (kind == 'a')
    {
        for (char letter = from; letter <= to; ++letter)
        {
            request.named.at(static_cast<std::size_t>(letter - 'a')) = true;
        }
    }
    return length;
}

[[nodiscard]] std::expected<ExDelmarksRequest, ExFailure> delmarks_of(std::string_view argument,
                                                                      bool bang)
{
    ExDelmarksRequest request;
    if (bang)
    {
        if (!argument.empty())
        {
            return std::unexpected(ExFailure::invalid_argument);
        }
        request.every = true;
        return request;
    }
    if (argument.empty())
    {
        return std::unexpected(ExFailure::argument_required);
    }
    if (std::ranges::contains(argument, '<') || std::ranges::contains(argument, '>'))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    std::size_t at = 0;
    while (at < argument.size())
    {
        const std::size_t length = letter_deleted(argument, at, request);
        if (length == 0)
        {
            request.refused = std::string(argument.substr(at));
            return request;
        }
        at += length;
    }
    return request;
}
} // namespace

std::optional<std::expected<ExResult, ExEvaluationFailure>> delmarks_command(std::string_view text)
{
    const std::size_t length = letters_of(text);
    const std::string_view name = text.substr(0, length);
    if (name.size() < delmarks_shortest || !delmarks_name.starts_with(name))
    {
        return std::nullopt;
    }
    std::string_view rest = text.substr(length);
    const bool bang = rest.starts_with('!');
    rest.remove_prefix(bang ? 1 : 0);
    if (!rest.empty() && rest.front() != ' ')
    {
        return std::unexpected(ExFailure::unknown_command);
    }
    while (rest.starts_with(' '))
    {
        rest.remove_prefix(1);
    }
    auto request = delmarks_of(rest, bang);
    if (!request)
    {
        return std::unexpected(request.error());
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse(delmarks_name).value()};
    result.delmarks = std::move(request).value();
    return result;
}
} // namespace nenenib::core
