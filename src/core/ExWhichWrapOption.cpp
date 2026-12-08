#include "ExWhichWrapOption.hpp"

#include "DisplayText.hpp"
#include "ExFailure.hpp"
#include "ExOptionLetter.hpp"
#include "VimWhichWrap.hpp"
#include "WhichWrapOperation.hpp"

#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::core::detail
{
namespace
{
constexpr std::string_view which_wrap_name = "whichwrap";
// 真偽の option の形の頭（'whichwrap' は文字列なので Vim は E474 で断る）。
constexpr std::array<std::string_view, 2> which_wrap_negations{"no", "inv"};

// 値を変える書き方の接尾辞。
constexpr std::array<std::pair<std::string_view, WhichWrapOperation>, 4> which_wrap_operations{{
    {"=", WhichWrapOperation::assign},
    {"+=", WhichWrapOperation::add},
    {"-=", WhichWrapOperation::remove},
    {"^=", WhichWrapOperation::prepend},
}};

// `-=` の値と同じ項目の位置（Vim の find_dup_item・P_COMMA）。項目は値の頭かコンマの直後に始まり、
// コンマか値の終わりで終わる。値の字は検査済みで `\` を含まないので、`\` の数は数えない。
[[nodiscard]] std::optional<std::size_t> listed_item(std::string_view current,
                                                     std::string_view value) noexcept
{
    for (std::size_t at = 0; at < current.size(); ++at)
    {
        const bool starts = at == 0 || current[at - 1] == ',';
        const std::size_t after = at + value.size();
        if (starts && current.substr(at).starts_with(value) &&
            (after == current.size() || current[after] == ','))
        {
            return at;
        }
    }
    return std::nullopt;
}

// 重なった旗を消す（Vim の stropt_remove_dupflags の P_ONECOMMA の形）。コンマの前の旗が後ろにも
// あれば、その旗と直後のコンマを消す。
void remove_duplicate_flags(std::string &text)
{
    std::size_t at = 0;
    while (at < text.size())
    {
        if (text[at] != ',' && at + 1 < text.size() && text[at + 1] == ',' &&
            text.find(text[at], at + 2) != std::string::npos)
        {
            text.erase(at, 2);
            continue;
        }
        ++at;
    }
}

// `\` を外した値（Vim の stropt_copy_value・'whichwrap' は P_EXPAND を持たない）。末尾の 1 つだけの
// `\` は残る。
[[nodiscard]] std::string unescaped(std::string_view value)
{
    std::string text;
    for (std::size_t at = 0; at < value.size(); ++at)
    {
        if (value[at] == '\\' && at + 1 < value.size())
        {
            ++at;
        }
        text += value[at];
    }
    return text;
}

[[nodiscard]] DisplayText which_wrap_message(std::string_view text)
{
    return DisplayText::parse(std::string(which_wrap_name) + "=" + std::string(text)).value();
}

[[nodiscard]] ExResult which_wrap_asked(const ExWindowState &window)
{
    return ExResult{std::nullopt, std::nullopt, std::nullopt, which_wrap_message(window.whichwrap)};
}

// 値を置く答え。置けない字があれば Vim の E539。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure> which_wrap_placed(std::string text)
{
    if (vim_which_wrap_illegal(text).has_value())
    {
        return std::unexpected(ExFailure::illegal_character);
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt, which_wrap_message(text)};
    result.whichwrap = std::move(text);
    return result;
}

// `+=`（Vim の OP_ADDING）。前の値の末尾のコンマは 1 つ畳む（2 つ並ばないように）。
[[nodiscard]] std::string added_text(std::string_view current, std::string_view value)
{
    const bool comma = !current.empty() && !value.empty();
    std::size_t kept = current.size();
    if (comma && kept > 1 && current[kept - 1] == ',' && current[kept - 2] != '\\')
    {
        --kept;
    }
    return std::string(current.substr(0, kept)) + (comma ? "," : "") + std::string(value);
}

// `-=`（Vim の OP_REMOVING）。一致した項目を 1 つと、その後ろ（値の頭のとき）か前のコンマを消す。
// 一致しなければ前の値のまま。
[[nodiscard]] std::string removed_text(std::string_view current, std::string_view value)
{
    std::string text(current);
    const auto found = listed_item(current, value);
    if (!found.has_value())
    {
        return text;
    }
    std::size_t at = found.value();
    std::size_t length = value.size();
    if (at > 0)
    {
        --at;
        ++length;
    }
    else if (length < current.size() && current[length] == ',')
    {
        ++length;
    }
    text.erase(at, length);
    return text;
}

// 'whichwrap' の値の書き方（Vim の stropt_get_newval）。value は `\` を外した後の値。`+=` `^=` は
// コンマで足し（`+=` は前の値の末尾のコンマを 1 つ畳む）、`-=` はコンマで区切った項目として一致した
// 所を 1 つ消し、最後に重なった旗を消す（Vim の stropt_remove_dupflags・P_ONECOMMA
// の形）。字の検査は しない（呼び手が vim_which_wrap_illegal）。
[[nodiscard]] std::string which_wrap_text(std::string_view current, WhichWrapOperation operation,
                                          std::string_view value)
{
    std::string text;
    switch (operation)
    {
    case WhichWrapOperation::assign:
        text = value;
        break;
    case WhichWrapOperation::add:
        text = added_text(current, value);
        break;
    case WhichWrapOperation::remove:
        text = removed_text(current, value);
        break;
    case WhichWrapOperation::prepend:
        text = std::string(value) + (!current.empty() && !value.empty() ? "," : "") +
               std::string(current);
        break;
    }
    remove_duplicate_flags(text);
    return text;
}

// `whichwrap` の後ろ（suffix）の形の答え。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
which_wrap_suffixed(std::string_view suffix, const ExWindowState &window)
{
    if (suffix.empty() || suffix == "?")
    {
        return which_wrap_asked(window);
    }
    if (suffix == "&" || suffix == "&vim")
    {
        return which_wrap_placed(std::string(vim_default_which_wrap_text));
    }
    if (suffix == "&vi")
    {
        return which_wrap_placed(std::string(vi_default_which_wrap_text));
    }
    if (suffix == "<")
    {
        return which_wrap_placed(window.whichwrap);
    }
    for (const auto &[written, operation] : which_wrap_operations)
    {
        if (suffix.starts_with(written))
        {
            return which_wrap_placed(which_wrap_text(window.whichwrap, operation,
                                                     unescaped(suffix.substr(written.size()))));
        }
    }
    // `whichwrap!` `whichwrap?x` `whichwrap&x` は Vim の E488。
    return std::unexpected(ExFailure::trailing_characters);
}

// `no` `inv` の形は Vim の E474（問いの `?` だけは今の値を答える・実測）。当たらなければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
which_wrap_negated(std::string_view option, const ExWindowState &window)
{
    for (const std::string_view negation : which_wrap_negations)
    {
        if (option != std::string(negation) + std::string(which_wrap_name) &&
            option != std::string(negation) + std::string(which_wrap_name) + "?")
        {
            continue;
        }
        if (option.ends_with('?'))
        {
            return which_wrap_asked(window);
        }
        return std::unexpected(ExFailure::invalid_argument);
    }
    return std::nullopt;
}
} // namespace

std::optional<std::expected<ExResult, ExEvaluationFailure>>
which_wrap_option(std::string_view option, const ExWindowState &window)
{
    auto negated = which_wrap_negated(option, window);
    if (negated.has_value())
    {
        return negated;
    }
    if (!option.starts_with(which_wrap_name))
    {
        return std::nullopt;
    }
    const std::string_view suffix = option.substr(which_wrap_name.size());
    if (!suffix.empty() && ex_option_letter(suffix.front()))
    {
        return std::nullopt;
    }
    return which_wrap_suffixed(suffix, window);
}
} // namespace nenenib::core::detail
