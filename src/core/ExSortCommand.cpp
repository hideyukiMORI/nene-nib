// `:[range]sor[t][!] [b][f][i][n][o][r][u][x] [/{pattern}/]` の字面（#2435・Vim の ex_sort の
// 引数の読み）。並べるのは engine の ex_sorted（VimStepSort.cpp）。
#include "ExSortCommand.hpp"

#include "ExLineVerb.hpp"
#include "ExSortKey.hpp"
#include "ExSortOptions.hpp"
#include "ExSubstituteCommand.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace nenenib::core
{
namespace
{
constexpr std::string_view sort_name = "sort";
// `:sor` の最短の名前の長さ（`:so` は source）。
constexpr std::size_t three_letters = 3;

[[nodiscard]] bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

// 数の旗（`n` `x` `o` `b` `f`）の鍵。ほかの字は値なし。
[[nodiscard]] std::optional<ExSortKey> number_flag(char letter) noexcept
{
    switch (letter)
    {
    case 'n':
        return ExSortKey::decimal;
    case 'x':
        return ExSortKey::hexadecimal;
    case 'o':
        return ExSortKey::octal;
    case 'b':
        return ExSortKey::binary;
    case 'f':
        return ExSortKey::floating;
    default:
        return std::nullopt;
    }
}

// 数の外の旗（`i` `u` `r`）を options に立てる。旗でなければ false。
[[nodiscard]] bool plain_flag(ExSortOptions &options, char letter) noexcept
{
    switch (letter)
    {
    case 'i':
        options.ignore_case = true;
        return true;
    case 'u':
        options.unique = true;
        return true;
    case 'r':
        options.on_match = true;
        return true;
    default:
        return false;
    }
}

// パターンの区切りにできない字（Nib の `:g` と同じ: `\` と ASCII の外）。
[[nodiscard]] bool unread_delimiter(char delimiter) noexcept
{
    constexpr unsigned char ascii_limit = 0x80;
    return delimiter == '\\' || static_cast<unsigned char>(delimiter) >= ascii_limit;
}

// text[at] から始まるパターンを options に置き、区切りの後ろの位置を返す。
[[nodiscard]] std::expected<std::size_t, ExFailure>
pattern_read(ExSortOptions &options, std::string_view text, std::size_t at)
{
    const char delimiter = text[at];
    if (unread_delimiter(delimiter))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    const std::string_view body = text.substr(at + 1);
    const std::size_t end = ex_pattern_end(body, delimiter);
    // 閉じないパターンは Vim の E654（skip_regexp_err）。
    if (end == body.size())
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    options.pattern = std::string{body.substr(0, end)};
    options.delimiter = delimiter;
    return at + 1 + end + 1;
}

// text[at] の 1 字を読み、次の位置を返す（Vim の ex_sort の for の 1 回）。formats は数の旗の数。
[[nodiscard]] std::expected<std::size_t, ExFailure>
option_read(ExSortOptions &options, std::size_t &formats, std::string_view text, std::size_t at)
{
    const char letter = text[at];
    if (letter == ' ' || letter == '\t' || plain_flag(options, letter))
    {
        return at + 1;
    }
    if (const auto key = number_flag(letter))
    {
        options.key = key.value();
        ++formats;
        return at + 1;
    }
    // `l` は strcoll（既定ロケール）、`|` は次の命令で、どちらも Nib は受けない。
    if (letter == 'l' || letter == '|')
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    if (is_letter(letter) || options.pattern.has_value())
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    return pattern_read(options, text, at);
}

// 旗とパターンの並び（`"` から後ろは注釈）。答えは数の旗の数。
[[nodiscard]] std::expected<std::size_t, ExFailure> options_read(ExSortOptions &options,
                                                                 std::string_view text)
{
    std::size_t formats = 0;
    std::size_t at = 0;
    while (at < text.size() && text[at] != '"')
    {
        const auto next = option_read(options, formats, text, at);
        // 字面の誤りは engine が断る（範囲が 1 行なら Vim は読まずに返る）。
        if (!next && next.error() == ExFailure::invalid_argument)
        {
            options.invalid = true;
            return formats;
        }
        if (!next)
        {
            return std::unexpected(next.error());
        }
        at = next.value();
    }
    return formats;
}
} // namespace

bool is_sort_command(std::string_view text) noexcept
{
    std::size_t length = 0;
    while (length < text.size() && is_letter(text[length]))
    {
        ++length;
    }
    return length >= three_letters && sort_name.starts_with(text.substr(0, length));
}

std::expected<ExLinesRequest, ExFailure> sort_argument(std::string_view text)
{
    ExLinesRequest request{std::nullopt, ExLineVerb::sort_lines, std::nullopt, std::nullopt};
    request.bang = text.starts_with('!');
    ExSortOptions options;
    const auto formats = options_read(options, text.substr(request.bang ? 1 : 0));
    if (!formats)
    {
        return std::unexpected(formats.error());
    }
    // 数の種類は 1 つだけ（Vim の E474）。
    if (formats.value() > 1)
    {
        options.invalid = true;
    }
    request.sort = std::move(options);
    return request;
}
} // namespace nenenib::core
