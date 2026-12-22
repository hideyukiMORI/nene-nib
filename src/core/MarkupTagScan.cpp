#include "MarkupTagScan.hpp"

#include "AsciiCase.hpp"
#include "LexKind.hpp"
#include "Lexer.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace nenenib::core
{
namespace
{
using namespace std::string_view_literals;

// HTML Living Standard の 13.1.2 Void elements（名前順・小文字）。
constexpr std::array void_elements{"area"sv,   "base"sv,  "br"sv,    "col"sv,  "embed"sv,
                                   "hr"sv,     "img"sv,   "input"sv, "link"sv, "meta"sv,
                                   "source"sv, "track"sv, "wbr"sv};
static_assert(void_elements.size() == 13U);
static_assert(std::ranges::is_sorted(void_elements));

[[nodiscard]] constexpr bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

// HTML の字句の決まりの空白（タブ・改行・改頁・復帰・空白）。
[[nodiscard]] constexpr bool is_blank(char letter) noexcept
{
    return letter == ' ' || letter == '\t' || letter == '\n' || letter == '\r' || letter == '\f';
}

[[nodiscard]] constexpr bool html_name(char letter) noexcept
{
    return !is_blank(letter) && letter != '/' && letter != '>';
}

[[nodiscard]] constexpr bool xml_name(char letter) noexcept
{
    return is_letter(letter) || (letter >= '0' && letter <= '9') || letter == '_' ||
           letter == ':' || letter == '-' || letter == '.' ||
           static_cast<unsigned char>(letter) >= 0x80U;
}
} // namespace

std::optional<std::size_t> markup_last_tag_head(std::string_view text) noexcept
{
    for (std::size_t at = text.size(); at > 1; --at)
    {
        if (text[at - 2] == '<' && (is_letter(text[at - 1]) || text[at - 1] == '/') &&
            (at < 3 || text[at - 3] != '\\'))
        {
            return at - 2;
        }
    }
    return std::nullopt;
}

std::size_t markup_tag_end(std::string_view text, std::size_t from, char &quote) noexcept
{
    quote = '\0';
    for (std::size_t at = from; at < text.size(); ++at)
    {
        const char letter = text[at];
        if (quote != '\0')
        {
            quote = letter == quote ? '\0' : quote;
        }
        else if (letter == '"' || letter == '\'')
        {
            quote = letter;
        }
        else if (letter == '>')
        {
            return at;
        }
    }
    return text.size();
}

std::optional<MarkupOpenTag> markup_open_tag(std::string_view text) noexcept
{
    const auto head = markup_last_tag_head(text);
    if (!head.has_value())
    {
        return std::nullopt;
    }
    char quote = '\0';
    if (markup_tag_end(text, head.value(), quote) < text.size())
    {
        return std::nullopt;
    }
    return MarkupOpenTag{head.value(), quote != '\0'};
}

std::size_t markup_name_end(std::string_view text, std::size_t from, EmmetSyntax syntax) noexcept
{
    std::size_t at = std::min(from, text.size());
    switch (syntax)
    {
    case EmmetSyntax::html:
    case EmmetSyntax::jsx:
        while (at < text.size() && html_name(text[at]))
        {
            ++at;
        }
        return at;
    case EmmetSyntax::xml:
        while (at < text.size() && xml_name(text[at]))
        {
            ++at;
        }
        return at;
    }
    std::unreachable();
}

bool markup_same_name(std::string_view left, std::string_view right, EmmetSyntax syntax) noexcept
{
    switch (syntax)
    {
    case EmmetSyntax::html:
        return ascii_equal_ignoring_case(left, right);
    case EmmetSyntax::xml:
    case EmmetSyntax::jsx:
        return left == right;
    }
    std::unreachable();
}

bool markup_void_element(std::string_view name) noexcept
{
    return std::ranges::any_of(void_elements, [name](std::string_view element)
                               { return ascii_equal_ignoring_case(name, element); });
}

std::optional<MarkupPlace> markup_section_mark(std::string_view line) noexcept
{
    std::optional<MarkupPlace> mark;
    for (std::size_t angle = line.find('<'); angle != std::string_view::npos;
         angle = line.find('<', angle + 1))
    {
        const bool closing = line.substr(angle + 1).starts_with('/');
        const std::size_t from = std::min(angle + (closing ? 2U : 1U), line.size());
        const std::string_view name =
            line.substr(from, markup_name_end(line, from, EmmetSyntax::html) - from);
        if (ascii_equal_ignoring_case(name, "script") || ascii_equal_ignoring_case(name, "style"))
        {
            mark = closing ? MarkupPlace::text : MarkupPlace::embedded;
        }
    }
    return mark;
}

MarkupPlace markup_place_of(Language language, const LexState &state) noexcept
{
    const bool php = language == Language::php;
    switch (state.kind)
    {
    case LexKind::plain:
        return php && lex_delimiter(state) == "php" ? MarkupPlace::code : MarkupPlace::text;
    case LexKind::block_comment:
        return php ? MarkupPlace::code : MarkupPlace::comment;
    case LexKind::raw_string:
        return php ? MarkupPlace::code : MarkupPlace::embedded;
    }
    std::unreachable();
}

MarkupPlace markup_place(Language language, const LexState &begin, std::string_view text) noexcept
{
    LexState state = begin;
    for (std::size_t newline = text.find('\n'); newline != std::string_view::npos;
         newline = text.find('\n'))
    {
        std::string_view line = text.substr(0, newline);
        line.remove_suffix(line.ends_with('\r') ? 1U : 0U);
        state = lex_state(language, state, line);
        text.remove_prefix(newline + 1U);
    }
    return markup_place_of(language, lex_state(language, state, text));
}
} // namespace nenenib::core
