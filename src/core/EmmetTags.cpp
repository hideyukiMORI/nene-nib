#include "EmmetTags.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace nenenib::core
{
namespace
{
using std::string_view_literals::operator""sv;

constexpr std::array inline_elements{
    "a"sv,     "abbr"sv,     "acronym"sv, "applet"sv, "b"sv,      "basefont"sv, "bdo"sv,
    "big"sv,   "br"sv,       "button"sv,  "cite"sv,   "code"sv,   "del"sv,      "dfn"sv,
    "em"sv,    "font"sv,     "i"sv,       "iframe"sv, "img"sv,    "input"sv,    "ins"sv,
    "kbd"sv,   "label"sv,    "map"sv,     "object"sv, "q"sv,      "s"sv,        "samp"sv,
    "select"sv, "small"sv,   "span"sv,    "strike"sv, "strong"sv, "sub"sv,      "sup"sv,
    "textarea"sv, "tt"sv,    "u"sv,       "var"sv};

constexpr std::array boolean_attributes{
    "contenteditable"sv, "seamless"sv, "async"sv,    "autofocus"sv,      "autoplay"sv,
    "checked"sv,         "controls"sv, "defer"sv,    "disabled"sv,       "formnovalidate"sv,
    "hidden"sv,          "ismap"sv,    "loop"sv,     "multiple"sv,       "muted"sv,
    "novalidate"sv,      "readonly"sv, "required"sv, "reversed"sv,       "selected"sv,
    "typemustmatch"sv};

using ImplicitName = std::pair<std::string_view, std::string_view>;

constexpr std::array implicit_names{
    ImplicitName{"p", "span"},       ImplicitName{"ul", "li"},       ImplicitName{"ol", "li"},
    ImplicitName{"table", "tr"},     ImplicitName{"tr", "td"},       ImplicitName{"tbody", "tr"},
    ImplicitName{"thead", "tr"},     ImplicitName{"tfoot", "tr"},    ImplicitName{"colgroup", "col"},
    ImplicitName{"select", "option"}, ImplicitName{"optgroup", "option"},
    ImplicitName{"audio", "source"}, ImplicitName{"video", "source"},
    ImplicitName{"object", "param"}, ImplicitName{"map", "area"}};

[[nodiscard]] constexpr char lowered(char letter) noexcept
{
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

// ASCII の大小を畳んで等しいか（表の値は小文字だけ）。
[[nodiscard]] bool same_folded(std::string_view name, std::string_view lower) noexcept
{
    return name.size() == lower.size() &&
           std::ranges::equal(name, lower, {}, [](char letter) { return lowered(letter); });
}

template <std::size_t Size>
[[nodiscard]] bool listed(const std::array<std::string_view, Size> &table,
                          std::string_view name) noexcept
{
    return std::ranges::any_of(table, [name](std::string_view entry)
                               { return same_folded(name, entry); });
}
} // namespace

bool emmet_inline_element(std::string_view name) noexcept
{
    return listed(inline_elements, name);
}

bool emmet_boolean_attribute(std::string_view name) noexcept
{
    return listed(boolean_attributes, name);
}

std::string_view emmet_implicit_name(std::string_view parent) noexcept
{
    const auto found = std::ranges::find_if(implicit_names, [parent](const ImplicitName &entry)
                                             { return same_folded(parent, entry.first); });
    if (found != implicit_names.end())
    {
        return found->second;
    }
    return emmet_inline_element(parent) ? "span" : "div";
}
} // namespace nenenib::core
