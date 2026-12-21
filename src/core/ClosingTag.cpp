#include "ClosingTag.hpp"

#include "AsciiCase.hpp"
#include "LexState.hpp"
#include "MarkupOpenTag.hpp"
#include "MarkupPlace.hpp"
#include "MarkupTagScan.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
using namespace std::string_view_literals;

constexpr std::size_t npos = std::string_view::npos;

using TagLanguage = std::pair<Language, EmmetSyntax>;

constexpr std::array tag_languages{TagLanguage{Language::html, EmmetSyntax::html},
                                   TagLanguage{Language::php, EmmetSyntax::html},
                                   TagLanguage{Language::xml, EmmetSyntax::xml}};

// 中身を HTML として読まない要素（HTML だけ・大小を問わない・構文の色の字句器と同じ 2 つ）。
constexpr std::array raw_elements{"script"sv, "style"sv};

// 数えない区切り: 頭・閉じを探し始める頭からの字数・閉じ・XML だけか。コメント（`<!-->` は空の
// コメント）・CDATA・宣言（HTML の `<![CDATA[` も `>` まで）・処理命令と PHP のコード。
using Skip = std::tuple<std::string_view, std::size_t, std::string_view, bool>;

constexpr std::array skips{Skip{"<!--"sv, 2U, "-->"sv, false},
                           Skip{"<![CDATA["sv, 9U, "]]>"sv, true}, Skip{"<!"sv, 0U, ">"sv, false},
                           Skip{"<?"sv, 0U, "?>"sv, false}};

// 閉じていないタグの名前の列（窓の中の字を指す）。
using TagStack = std::vector<std::string_view>;

[[nodiscard]] constexpr bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

// from から close を探し、その直後。無ければ text の終わり。
[[nodiscard]] std::size_t past(std::string_view text, std::size_t from,
                               std::string_view close) noexcept
{
    const std::size_t found = text.find(close, from);
    return found == npos ? text.size() : found + close.size();
}

// from から中身の終わり（`</name`・大小を問わず・後ろが名前の字でない）の `<`。無ければ終わり。
[[nodiscard]] std::size_t raw_end(std::string_view text, std::size_t from,
                                  std::string_view name) noexcept
{
    for (std::size_t at = text.find("</", from); at != npos; at = text.find("</", at + 1U))
    {
        const std::size_t end = at + 2U + name.size();
        if (end <= text.size() &&
            ascii_equal_ignoring_case(text.substr(at + 2U, name.size()), name) &&
            markup_name_end(text, end, EmmetSyntax::html) == end)
        {
            return at;
        }
    }
    return text.size();
}

// 窓の頭が数えない区切りの中なら、その終わり（窓の頭の字句の状態から）。
[[nodiscard]] std::size_t resumed(std::string_view text, Language language,
                                  const LexState &begin) noexcept
{
    const std::string_view delimiter = lex_delimiter(begin);
    switch (markup_place_of(language, begin))
    {
    case MarkupPlace::text:
        return 0U;
    case MarkupPlace::comment:
        return past(text, 0U, "-->");
    case MarkupPlace::code:
        return past(text, 0U, "?>");
    case MarkupPlace::embedded:
        return delimiter.starts_with("</") ? raw_end(text, 0U, delimiter.substr(2U))
                                           : past(text, 0U, delimiter);
    }
    std::unreachable();
}

// angle の `<` が数えない区切りの頭なら、その終わり。
[[nodiscard]] std::optional<std::size_t> skipped(std::string_view text, std::size_t angle,
                                                 EmmetSyntax syntax) noexcept
{
    const std::string_view rest = text.substr(angle);
    for (const auto &[head, from, close, xml_only] : skips)
    {
        if (rest.starts_with(head) && (!xml_only || syntax == EmmetSyntax::xml))
        {
            return past(text, angle + from, close);
        }
    }
    return std::nullopt;
}

// angle の `<name` の開きタグを読む。空要素（HTML）と自己終了は積まない。`<script>` `<style>` は
// 中身を飛ばす。閉じの `>` が無ければ窓の終わり（積まない）。
std::size_t opened(std::string_view text, std::size_t angle, EmmetSyntax syntax, TagStack &open)
{
    const std::size_t name_end = markup_name_end(text, angle + 1U, syntax);
    char quote = '\0';
    const std::size_t end = markup_tag_end(text, name_end, quote);
    const std::string_view name = text.substr(angle + 1U, name_end - angle - 1U);
    const bool html = syntax == EmmetSyntax::html;
    if (end == text.size() || text[end - 1U] == '/' || (html && markup_void_element(name)))
    {
        return std::min(end + 1U, text.size());
    }
    open.push_back(name);
    const bool raw =
        html && std::ranges::any_of(raw_elements, [name](std::string_view element)
                                    { return ascii_equal_ignoring_case(name, element); });
    return raw ? raw_end(text, end + 1U, name) : end + 1U;
}

// angle の `</name` の閉じタグで、同じ名前のいちばん内側のタグとその内側を降ろす（書いた閉じタグ
// だけで数える・暗黙の閉じは数えない）。
std::size_t closed(std::string_view text, std::size_t angle, EmmetSyntax syntax, TagStack &open)
{
    const std::size_t name_end = markup_name_end(text, angle + 2U, syntax);
    const std::string_view name = text.substr(angle + 2U, name_end - angle - 2U);
    const auto held = std::find_if(open.rbegin(), open.rend(), [name, syntax](std::string_view tag)
                                   { return markup_same_name(tag, name, syntax); });
    if (held != open.rend())
    {
        open.erase(std::prev(held.base()), open.end());
    }
    return past(text, name_end, ">");
}

// from から次の `<` を 1 つ読み、読み終えた位置を返す（必ず進む）。
std::size_t scanned(std::string_view text, std::size_t from, EmmetSyntax syntax, TagStack &open)
{
    const std::size_t angle = text.find('<', from);
    if (angle == npos)
    {
        return text.size();
    }
    const auto skip = skipped(text, angle, syntax);
    if (skip.has_value())
    {
        return skip.value();
    }
    const bool closing = text.substr(angle).starts_with("</");
    const std::size_t name = angle + (closing ? 2U : 1U);
    if (name >= text.size() || !is_letter(text[name]))
    {
        return angle + 1U;
    }
    return closing ? closed(text, angle, syntax, open) : opened(text, angle, syntax, open);
}

// 窓の終わりで閉じていないいちばん内側のタグの名前。
[[nodiscard]] std::optional<std::string_view> unclosed_tag(std::string_view text, std::size_t from,
                                                           EmmetSyntax syntax)
{
    TagStack open;
    for (std::size_t at = from; at < text.size();)
    {
        at = scanned(text, at, syntax, open);
    }
    if (open.empty())
    {
        return std::nullopt;
    }
    return open.back();
}

// キャレットの直後に同じ名前の閉じタグが既に在るか。
[[nodiscard]] bool closed_after(std::string_view after, std::string_view name,
                                EmmetSyntax syntax) noexcept
{
    if (!after.starts_with("</"))
    {
        return false;
    }
    const std::size_t end = markup_name_end(after, 2U, syntax);
    return markup_same_name(after.substr(2U, end - 2U), name, syntax);
}

// `>` の手前（head）で閉じる開きタグ。値なしは開きタグの外・引用符の中・`</` の頭・`/>`。字句器
// の前の安い断りで、after_open と closing_tag_possible の共用（開きタグの読みは Emmet の Tab
// と共用の markup_open_tag）。
[[nodiscard]] std::optional<MarkupOpenTag> closable_open_tag(std::string_view head) noexcept
{
    const auto tag = markup_open_tag(head);
    if (!tag.has_value() || tag.value().quoted || head[tag.value().head + 1U] == '/' ||
        head.ends_with('/'))
    {
        return std::nullopt;
    }
    return tag;
}

// `>` で開きタグを打ち終えたとき（採用案 §2 の 1〜13・18〜28）。字句器は安い断りの後に通す。
std::optional<ClosingTagInsert> after_open(const ClosingTagRequest &request, EmmetSyntax syntax,
                                           const LexState &begin)
{
    const std::string_view head = request.before.substr(0, request.before.size() - 1U);
    const auto tag = closable_open_tag(head);
    if (!tag.has_value())
    {
        return std::nullopt;
    }
    const std::size_t from = tag.value().head + 1U;
    const std::string_view name = head.substr(from, markup_name_end(head, from, syntax) - from);
    if ((syntax == EmmetSyntax::html && markup_void_element(name)) ||
        closed_after(request.after, name, syntax) ||
        markup_place(request.language, begin, head) != MarkupPlace::text)
    {
        return std::nullopt;
    }
    return ClosingTagClose{"</" + std::string{name} + ">"};
}

// `</` で補えるのはテキストと、HTML の `<script>` `<style>` の中身（その名前だけが積まれている）。
[[nodiscard]] bool completes_in(MarkupPlace place, EmmetSyntax syntax) noexcept
{
    switch (place)
    {
    case MarkupPlace::text:
        return true;
    case MarkupPlace::embedded:
        return syntax == EmmetSyntax::html;
    case MarkupPlace::comment:
    case MarkupPlace::code:
        return false;
    }
    std::unreachable();
}

// `</` を打ったとき（採用案 §2 の 14〜17）。窓の頭から開きタグを積み、閉じタグで降ろす。
std::optional<ClosingTagInsert> after_slash(const ClosingTagRequest &request, EmmetSyntax syntax,
                                            const LexState &begin)
{
    if (!request.before.ends_with("</"))
    {
        return std::nullopt;
    }
    const std::string_view text = request.before.substr(0, request.before.size() - 2U);
    if (!completes_in(markup_place(request.language, begin, text), syntax))
    {
        return std::nullopt;
    }
    const auto name = unclosed_tag(text, resumed(text, request.language, begin), syntax);
    if (!name.has_value())
    {
        return std::nullopt;
    }
    std::string inserted{name.value()};
    if (!request.after.starts_with('>'))
    {
        inserted.push_back('>');
    }
    return ClosingTagName{std::move(inserted)};
}
} // namespace

std::optional<EmmetSyntax> closing_tag_syntax(Language language) noexcept
{
    const auto found = std::ranges::find(tag_languages, language, &TagLanguage::first);
    if (found == tag_languages.end())
    {
        return std::nullopt;
    }
    return found->second;
}

std::optional<std::size_t> closing_tag_window_head(std::string_view read, bool line_head) noexcept
{
    if (line_head)
    {
        return 0U;
    }
    const std::size_t newline = read.find('\n');
    if (newline == npos)
    {
        return std::nullopt;
    }
    return newline + 1U;
}

bool closing_tag_possible(std::string_view before) noexcept
{
    return before.ends_with("</") ||
           (before.ends_with('>') &&
            closable_open_tag(before.substr(0, before.size() - 1U)).has_value());
}

std::optional<ClosingTagInsert> closing_tag_for(const ClosingTagRequest &request)
{
    const auto syntax = closing_tag_syntax(request.language);
    if (!syntax.has_value() || !request.begin.has_value() || request.before.empty())
    {
        return std::nullopt;
    }
    if (request.before.back() == '>')
    {
        return after_open(request, syntax.value(), request.begin.value());
    }
    if (request.before.back() == '/')
    {
        return after_slash(request, syntax.value(), request.begin.value());
    }
    return std::nullopt;
}
} // namespace nenenib::core
