#include "ExTableOption.hpp"

#include "DisplayText.hpp"
#include "ExNumberValue.hpp"
#include "ExOptionLetter.hpp"
#include "VimOptions.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <ranges>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::core::detail
{
namespace
{
// 引数の行・名前の前の印（' ' は無し・'n' は `no`・'i' は `inv`）・名前の後ろの字。
using Parsed = std::tuple<VimOptionRow, char, std::string_view>;
// 置く値（値なしは問い）か、書き方・値の誤り。
using Placed = std::expected<std::optional<std::string>, ExFailure>;

constexpr std::array<std::string_view, 3> default_suffixes{"&", "&vim", "&vi"};

[[nodiscard]] std::optional<Parsed> parsed(std::string_view argument) noexcept
{
    const auto stop = std::ranges::find_if_not(argument, ex_option_letter);
    const std::string_view name =
        argument.substr(0, static_cast<std::size_t>(stop - argument.begin()));
    const std::string_view rest = argument.substr(name.size());
    std::optional<Parsed> found;
    if (const auto row = vim_option_named(name))
    {
        found = Parsed{row.value(), ' ', rest};
    }
    else if (const auto negated =
                 name.starts_with("no") ? vim_option_named(name.substr(2)) : std::nullopt)
    {
        found = Parsed{negated.value(), 'n', rest};
    }
    else if (const auto inverted =
                 name.starts_with("inv") ? vim_option_named(name.substr(3)) : std::nullopt)
    {
        found = Parsed{inverted.value(), 'i', rest};
    }
    if (!found.has_value() || std::get<0>(found.value()).treatment == VimOptionTreatment::active)
    {
        return std::nullopt;
    }
    return found;
}

// 値の 1 つ目の書き方（`|` の前）。
[[nodiscard]] std::string_view first_spelling(std::string_view value) noexcept
{
    return value.substr(0, value.find('|'));
}

// 今の値（Nib の値があればそれ、無ければ Vim の既定）。
[[nodiscard]] std::string current_of(const VimOptionRow &row)
{
    return std::string(row.nib_value_known ? first_spelling(row.nib_value) : row.vim_default);
}

[[nodiscard]] bool resets(std::string_view rest) noexcept
{
    return std::ranges::find(default_suffixes, rest) != default_suffixes.end();
}

[[nodiscard]] Placed flag_placed(const VimOptionRow &row, char prefix, std::string_view rest)
{
    const bool on = current_of(row) == "on";
    if (rest == "?")
    {
        return std::optional<std::string>{};
    }
    if (resets(rest))
    {
        return std::optional<std::string>{std::string(row.vim_default)};
    }
    if (rest == "<")
    {
        return std::optional<std::string>{current_of(row)};
    }
    const bool flipped = prefix == 'i' || rest == "!";
    if (!rest.empty() && rest != "!")
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    const bool wanted = flipped ? !on : prefix != 'n';
    return std::optional<std::string>{wanted ? "on" : "off"};
}

// 符号つきの数（Vim の数の option は負も持つ・'ttimeoutlen' の -1）。
[[nodiscard]] std::optional<std::int64_t> signed_number(std::string_view text) noexcept
{
    const bool negative = text.starts_with('-');
    const auto magnitude = number_value(negative ? text.substr(1) : text);
    if (!magnitude.has_value())
    {
        return std::nullopt;
    }
    const auto value = static_cast<std::int64_t>(magnitude.value());
    return negative ? -value : value;
}

[[nodiscard]] Placed number_placed(char operation, std::string_view current, std::string_view text)
{
    const auto now = signed_number(current).value_or(0);
    const auto value = signed_number(text);
    if (!value.has_value())
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    std::int64_t result = value.value();
    if (operation == '+')
    {
        result = now + value.value();
    }
    if (operation == '-')
    {
        result = now - value.value();
    }
    if (operation == '^')
    {
        result = now * value.value();
    }
    const bool fits = result >= std::numeric_limits<std::int32_t>::min() &&
                      result <= std::numeric_limits<std::int32_t>::max();
    if (!fits)
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    return std::optional<std::string>{std::to_string(result)};
}

[[nodiscard]] std::vector<std::string_view> items_of(std::string_view text)
{
    std::vector<std::string_view> items;
    while (!text.empty())
    {
        const std::size_t comma = text.find(',');
        items.push_back(text.substr(0, comma));
        text = comma == std::string_view::npos ? std::string_view{} : text.substr(comma + 1);
    }
    return items;
}

[[nodiscard]] std::string joined(const std::vector<std::string_view> &items)
{
    std::string text;
    for (const std::string_view item : items)
    {
        text += (text.empty() ? "" : ",") + std::string(item);
    }
    return text;
}

// 並びの `+=` `-=` `^=`（Vim の do_set_option_string）。`,` で区切った項目で足して除き、同じ項目は
// 2 度足さない。
[[nodiscard]] std::string list_operated(char operation, const std::string &current,
                                        std::string_view value)
{
    auto items = items_of(current);
    const auto held = std::ranges::find(items, value);
    if (operation == '-' && held != items.end())
    {
        items.erase(held);
    }
    if (operation != '-' && held == items.end())
    {
        items.insert(operation == '^' ? items.begin() : items.end(), value);
    }
    return joined(items);
}

// 字の並びと文字列の `+=` `-=` `^=` は字のまま足して除く。
[[nodiscard]] std::string text_operated(char operation, const std::string &current,
                                        std::string_view value)
{
    if (operation != '-')
    {
        return operation == '^' ? std::string(value) + current : current + std::string(value);
    }
    std::string kept = current;
    const std::size_t at = value.empty() ? std::string::npos : kept.find(value);
    if (at != std::string::npos)
    {
        kept.erase(at, value.size());
    }
    return kept;
}

// 値だけの書き方（値なし・`?`・`!`・`&`・`<`）。ほかの書き方なら値なし。
[[nodiscard]] std::optional<Placed> bare_placed(const VimOptionRow &row, std::string_view rest)
{
    if (rest.empty() || rest == "?")
    {
        return Placed{std::optional<std::string>{}};
    }
    if (rest == "!")
    {
        return Placed{std::unexpected(ExFailure::trailing_characters)};
    }
    if (resets(rest) || rest == "<")
    {
        return Placed{std::optional<std::string>{rest == "<" ? current_of(row)
                                                             : std::string(row.vim_default)}};
    }
    return std::nullopt;
}

// `=v` `:v` `+=v` `-=v` `^=v`。
[[nodiscard]] Placed operated_placed(const VimOptionRow &row, std::string_view rest)
{
    const bool assigned = rest.starts_with('=') || rest.starts_with(':');
    const bool operating =
        rest.size() >= 2 && rest[1] == '=' && (rest[0] == '+' || rest[0] == '-' || rest[0] == '^');
    if (!assigned && !operating)
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    const char operation = assigned ? '=' : rest[0];
    const std::string_view value = rest.substr(assigned ? 1 : 2);
    if (row.type == VimOptionType::number)
    {
        return number_placed(operation, current_of(row), value);
    }
    if (operation == '=')
    {
        return std::optional<std::string>{std::string(value)};
    }
    return std::optional<std::string>{row.type == VimOptionType::list
                                          ? list_operated(operation, current_of(row), value)
                                          : text_operated(operation, current_of(row), value)};
}

[[nodiscard]] Placed value_placed(const VimOptionRow &row, char prefix, std::string_view rest)
{
    if (prefix != ' ')
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    auto bare = bare_placed(row, rest);
    return bare.has_value() ? std::move(bare).value() : operated_placed(row, rest);
}

[[nodiscard]] bool listed_value(std::string_view values, std::string_view item) noexcept
{
    // 閉じた値そのものか、閉じた値で始まる項目（`longest:full` `kspell`）。
    return std::ranges::any_of(items_of(values),
                               [item](std::string_view value) { return item.starts_with(value); });
}

[[nodiscard]] std::optional<ExFailure> unless(bool accepted, ExFailure failure) noexcept
{
    return accepted ? std::nullopt : std::optional{failure};
}

[[nodiscard]] bool closed_value(const VimOptionRow &row, std::string_view value)
{
    switch (row.type)
    {
    case VimOptionType::flag:
    case VimOptionType::number:
    case VimOptionType::text:
    case VimOptionType::letters:
        return true;
    case VimOptionType::choice:
        return std::ranges::contains(items_of(row.values), value);
    case VimOptionType::list:
        return std::ranges::all_of(items_of(value), [&row](std::string_view item)
                                   { return !item.empty() && listed_value(row.values, item); });
    }
    std::unreachable();
}

// 閉じた値の検査（Vim の E474・字の並びは E539）。通れば値なし。空は Vim が空を受ける物だけ。
[[nodiscard]] std::optional<ExFailure> refusal_of_value(const VimOptionRow &row,
                                                        std::string_view value)
{
    if (value.empty())
    {
        return unless(row.empty || row.type == VimOptionType::number ||
                          row.type == VimOptionType::flag,
                      ExFailure::invalid_argument);
    }
    if (row.type == VimOptionType::letters)
    {
        return unless(std::ranges::all_of(value, [&row](char letter)
                                          { return letter == ',' || row.values.contains(letter); }),
                      ExFailure::illegal_character);
    }
    return unless(closed_value(row, value), ExFailure::invalid_argument);
}

// 並びと字の並びは順を問わずに比べる。
[[nodiscard]] std::vector<std::string> sorted_parts(VimOptionType type, std::string_view value)
{
    std::vector<std::string> parts;
    if (type == VimOptionType::letters)
    {
        for (const char letter : value | std::views::filter([](char c) { return c != ','; }))
        {
            parts.emplace_back(1, letter);
        }
    }
    else
    {
        for (const std::string_view item : items_of(value))
        {
            parts.emplace_back(item);
        }
    }
    std::ranges::sort(parts);
    return parts;
}

[[nodiscard]] bool same_spelling(VimOptionType type, std::string_view left, std::string_view right)
{
    switch (type)
    {
    case VimOptionType::flag:
    case VimOptionType::text:
    case VimOptionType::choice:
        return left == right;
    case VimOptionType::number:
        return signed_number(left).has_value() && signed_number(left) == signed_number(right);
    case VimOptionType::list:
    case VimOptionType::letters:
        return sorted_parts(type, left) == sorted_parts(type, right);
    }
    std::unreachable();
}

// Nib の値（`|` で並べた書き方のどれか）と同じか。Nib の値が無ければ偽。
[[nodiscard]] bool nib_value_of(const VimOptionRow &row, std::string_view value)
{
    if (!row.nib_value_known)
    {
        return false;
    }
    std::string_view spellings = row.nib_value;
    while (true)
    {
        const std::size_t bar = spellings.find('|');
        if (same_spelling(row.type, spellings.substr(0, bar), value))
        {
            return true;
        }
        if (bar == std::string_view::npos)
        {
            return false;
        }
        spellings.remove_prefix(bar + 1);
    }
}

// 制御文字は Vim の `:set` の答えと同じ `^I` `^?` の形で見せる（`breakat` の既定は Tab を持つ・
// 1 行の文は制御文字を持てない）。
[[nodiscard]] std::string shown(std::string_view text)
{
    constexpr char delete_letter = 0x7f;
    constexpr char control_offset = 0x40;
    std::string visible;
    for (const char letter : text)
    {
        const bool control = (letter >= 0 && letter < ' ') || letter == delete_letter;
        visible += control ? std::string{'^', letter == delete_letter
                                                  ? '?'
                                                  : static_cast<char>(letter + control_offset)}
                           : std::string{letter};
    }
    return visible;
}

[[nodiscard]] ExResult answered(std::string_view text)
{
    return ExResult{std::nullopt, std::nullopt, std::nullopt,
                    clipped_display_text(shown(text)).value()};
}

[[nodiscard]] std::string value_text(const VimOptionRow &row, std::string_view value)
{
    return std::string(row.name) + "=" + std::string(value);
}

[[nodiscard]] std::expected<ExResult, ExEvaluationFailure> question(const VimOptionRow &row)
{
    switch (row.treatment)
    {
    case VimOptionTreatment::active:
        return answered(value_text(row, current_of(row)));
    case VimOptionTreatment::fixed:
        // Nib の値を持たない fixed（`number`・別の採用案 #2164 で決める）は問いも断る（#1561
        // の形）。
        if (!row.nib_value_known)
        {
            return std::unexpected(ExFailure::unsupported_argument);
        }
        return answered(value_text(row, current_of(row)));
    case VimOptionTreatment::refused:
        if (!row.nib_value_known)
        {
            return std::unexpected(ExFailure::refused_option);
        }
        return answered(value_text(row, current_of(row)));
    case VimOptionTreatment::inert:
        return answered(
            (row.vim_default_known ? value_text(row, row.vim_default) : std::string(row.name)) +
            " (no effect in Nib)");
    case VimOptionTreatment::reserved:
        return answered(value_text(row, current_of(row)) + " (not supported yet)");
    }
    std::unreachable();
}

[[nodiscard]] ExResult unapplied(const VimOptionRow &row, std::string_view notice)
{
    ExResult result = answered(std::string(notice) + std::string(row.name));
    result.unapplied.push_back(ExUnapplied{0, std::string(row.name), row.treatment});
    return result;
}

[[nodiscard]] std::expected<ExResult, ExEvaluationFailure> placed(const VimOptionRow &row,
                                                                  const std::string &value)
{
    if (nib_value_of(row, value))
    {
        return answered(value_text(row, value));
    }
    if (const auto refusal = refusal_of_value(row, value); refusal.has_value())
    {
        return std::unexpected(refusal.value());
    }
    switch (row.treatment)
    {
    case VimOptionTreatment::active:
    case VimOptionTreatment::fixed:
        return std::unexpected(ExFailure::unsupported_argument);
    case VimOptionTreatment::refused:
        return std::unexpected(ExFailure::refused_option);
    case VimOptionTreatment::inert:
        return unapplied(row, "No effect in Nib: ");
    case VimOptionTreatment::reserved:
        return unapplied(row, "Not supported yet: ");
    }
    std::unreachable();
}
} // namespace

std::optional<std::expected<ExResult, ExEvaluationFailure>>
ex_table_option(std::string_view argument)
{
    const auto found = parsed(argument);
    if (!found.has_value())
    {
        return std::nullopt;
    }
    const auto &[row, prefix, rest] = found.value();
    const Placed value = row.type == VimOptionType::flag ? flag_placed(row, prefix, rest)
                                                         : value_placed(row, prefix, rest);
    if (!value.has_value())
    {
        return std::unexpected(value.error());
    }
    const std::optional<std::string> &text = value.value();
    if (!text.has_value())
    {
        return question(row);
    }
    return placed(row, text.value());
}
} // namespace nenenib::core::detail
