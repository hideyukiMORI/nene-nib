#include "EmmetParse.hpp"

#include "EmmetSyntax.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
using Parsed = std::expected<EmmetNode, EmmetFailure>;
using Step = std::expected<void, EmmetFailure>;
using Text = std::expected<std::string, EmmetFailure>;

// 要素の名前・`#id`・`.class` の値に使える文字（ASCII の英数字と `- _ : $ !`）。`$` は番号、`!` は
// 雛形の名前（`!` `!!!`）、`:` は別名の名前（`link:css`）。
[[nodiscard]] constexpr bool is_name_character(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
           (letter >= '0' && letter <= '9') || letter == '-' || letter == '_' || letter == ':' ||
           letter == '$' || letter == '!';
}

[[nodiscard]] constexpr bool is_digit(char letter) noexcept
{
    return letter >= '0' && letter <= '9';
}

[[nodiscard]] constexpr bool is_upper(char letter) noexcept
{
    return letter >= 'A' && letter <= 'Z';
}

[[nodiscard]] bool consumed(std::string_view &rest, char letter) noexcept
{
    if (!rest.empty() && rest.front() == letter)
    {
        rest.remove_prefix(1);
        return true;
    }
    return false;
}

// 列の終わりか、閉じる組の `)` の前か。
[[nodiscard]] bool at_end(std::string_view rest) noexcept
{
    return rest.empty() || rest.front() == ')';
}

// at からの 1 字の長さ。逃がし `\x` は 2 字（列の終わりの `\` は 1 字）で、ほかは 1 字。
[[nodiscard]] std::size_t letter_size(std::string_view text, std::size_t at) noexcept
{
    return text[at] == '\\' && at + 1 < text.size() ? 2U : 1U;
}

// 番号の修飾の頭（上流の repeaterNumber）: 逃がしていない `$` の直後の `@` と、続く `^` の並びの長
// さ。`-` と数字は名前の文字なので、ここでは数えない。修飾の無い所は 0。
[[nodiscard]] std::size_t modifier_size(std::string_view rest, std::size_t at) noexcept
{
    if (at >= rest.size() || rest[at] != '@')
    {
        return 0;
    }
    std::size_t size = 1;
    while (at + size < rest.size() && rest[at + size] == '^')
    {
        ++size;
    }
    return size;
}

// `$` から始まる番号の長さ。1 つだけの `$` の直後の `#` は包む文字の印 `$#`（上流の
// repeaterPlaceholder・#2473）で 2 字、ほかは `$` の並びと後ろの修飾。
[[nodiscard]] std::size_t number_size(std::string_view rest, std::size_t at) noexcept
{
    const std::size_t end = std::min(rest.find_first_not_of('$', at), rest.size());
    if (end == at + 1 && end < rest.size() && rest[end] == '#')
    {
        return 2;
    }
    return end - at + modifier_size(rest, end);
}

// 名前の文字の並び。逃がし `\x` は `x` が何でも名前に含め、`\x` のまま残す（emmet_unescaped が
// 後で外す・`div\.x` → `div.x`）。番号 `$` の後の修飾 `@^-N`
// も名前に含める（`li.a$@-3`）。包む文字の印
// `$#` も名前に含める。
[[nodiscard]] std::string read_name(std::string_view &rest)
{
    std::size_t size = 0;
    while (size < rest.size() && (rest[size] == '\\' || is_name_character(rest[size])))
    {
        size += rest[size] == '$' ? number_size(rest, size) : letter_size(rest, size);
    }
    std::string name(rest.substr(0, size));
    rest.remove_prefix(size);
    return name;
}

// `#` `.` の後の値。何も書いていなければ値なし（出力では跳び先）。
[[nodiscard]] std::optional<std::string> optional_name(std::string_view &rest)
{
    std::string name = read_name(rest);
    return name.empty() ? std::nullopt : std::optional{std::move(name)};
}

// 名前の頭の字の並び（上流の Literal・番号 `$` と逃がし `\` の手前まで）。
[[nodiscard]] std::string read_literal(std::string_view &rest)
{
    std::size_t size = 0;
    while (size < rest.size() && rest[size] != '$' && is_name_character(rest[size]))
    {
        ++size;
    }
    std::string literal(rest.substr(0, size));
    rest.remove_prefix(size);
    return literal;
}

// 要素の名前。jsx は大文字で始まる字の並びの後ろの `.` と大文字で始まる字の並びを続けて名前にする
// （上流の elementName の jsx の枝・`Foo.Bar.Baz` は部品の名前・`Foo.bar` の `bar` はクラス）。
[[nodiscard]] std::string element_name(std::string_view &rest, bool jsx)
{
    if (!jsx || rest.empty() || !is_upper(rest.front()))
    {
        return read_name(rest);
    }
    std::string name = read_literal(rest);
    while (rest.size() > 1 && rest.front() == '.' && is_upper(rest[1]))
    {
        rest.remove_prefix(1);
        name += '.';
        name += read_literal(rest);
    }
    return name + read_name(rest);
}

// `{` の後から対応する `}` までの文字。入れ子の `{ }`（跳び先の印 `${1:Document}`）を数え、逃がし
// `\{` `\}` は数えない（`\x` のまま残す）。
[[nodiscard]] Text braced_text(std::string_view &rest)
{
    std::size_t depth = 1;
    for (std::size_t at = 0; at < rest.size(); at += letter_size(rest, at))
    {
        depth += rest[at] == '{' ? 1U : 0U;
        depth -= rest[at] == '}' ? 1U : 0U;
        if (depth == 0)
        {
            std::string text(rest.substr(0, at));
            rest.remove_prefix(at + 1);
            return text;
        }
    }
    return std::unexpected(EmmetFailure::unreadable);
}

// 引用符で囲んだ値（`'a b'` `"a b"`）。逃がした引用符 `\"` は閉じない。閉じなければ読めない。
[[nodiscard]] Text quoted_value(std::string_view &rest)
{
    const char quote = rest.front();
    for (std::size_t at = 1; at < rest.size(); at += letter_size(rest, at))
    {
        if (rest[at] == quote)
        {
            std::string value(rest.substr(1, at - 1));
            rest.remove_prefix(at + 1);
            return value;
        }
    }
    return std::unexpected(EmmetFailure::unreadable);
}

// 引用符の無い値。空白か `]` で終わる。跳び先の印の `{ }` の中の文字と逃がし `\x` は値に含める。
[[nodiscard]] std::string bare_value(std::string_view &rest)
{
    std::size_t depth = 0;
    std::size_t at = 0;
    for (; at < rest.size(); at += letter_size(rest, at))
    {
        const char letter = rest[at];
        if (depth == 0 && (letter == ' ' || letter == '\t' || letter == ']'))
        {
            break;
        }
        depth += letter == '{' ? 1U : 0U;
        depth -= letter == '}' && depth > 0 ? 1U : 0U;
    }
    std::string value(rest.substr(0, at));
    rest.remove_prefix(at);
    return value;
}

[[nodiscard]] Text attribute_value(std::string_view &rest)
{
    if (!rest.empty() && (rest.front() == '"' || rest.front() == '\''))
    {
        return quoted_value(rest);
    }
    return bare_value(rest);
}

// `{` で始まる値（上流の valueType `expression`・どの出力の形でも `{ }` で書く）。頭の `{` と、終
// わりが `}` ならそれを外す（上流は字句の頭と終わりの括弧を外す・`{a}x` は `a}x`）。
void read_expression(std::string_view &rest, EmmetAttribute &read)
{
    std::string value = bare_value(rest);
    value.erase(0, 1);
    if (value.ends_with('}'))
    {
        value.pop_back();
    }
    read.value = std::move(value);
    read.expression = true;
}

// 属性の名前の長さと、最後の字の位置。空白・`=`・`]` で終わり、逃がし `\x` は名前に含める。
using NameExtent = std::pair<std::size_t, std::size_t>;

[[nodiscard]] NameExtent attribute_name_extent(std::string_view rest) noexcept
{
    constexpr std::string_view stops = " \t=]";
    std::size_t size = 0;
    std::size_t last = 0;
    while (size < rest.size() && stops.find(rest[size]) == std::string_view::npos)
    {
        last = size;
        size += letter_size(rest, size);
    }
    return NameExtent{size, last};
}

// `[` の中の 1 つの属性（`name` か `name=value`）。名前の終わりの逃がしていない `.`（上流の真偽の属
// 性の印 `[disabled.]`）は段 1 に無い記法なので読めない（別名の表の `select:d` なども同じく断る）。
[[nodiscard]] std::expected<EmmetAttribute, EmmetFailure> attribute(std::string_view &rest)
{
    const auto [size, last] = attribute_name_extent(rest);
    if (size == 0 || (size == last + 1 && rest[last] == '.'))
    {
        return std::unexpected(EmmetFailure::unreadable);
    }
    EmmetAttribute read{std::string(rest.substr(0, size)), std::nullopt, false, false};
    rest.remove_prefix(size);
    if (!consumed(rest, '='))
    {
        return read;
    }
    if (rest.starts_with('{'))
    {
        read_expression(rest, read);
        return read;
    }
    auto value = attribute_value(rest);
    if (!value.has_value())
    {
        return std::unexpected(value.error());
    }
    read.value = std::move(value).value();
    return read;
}

// `[` の後から `]` までの属性の並び。空白で区切る。閉じなければ読めない。
[[nodiscard]] Step attribute_list(std::string_view &rest, std::vector<EmmetAttribute> &into)
{
    while (true)
    {
        while (consumed(rest, ' ') || consumed(rest, '\t'))
        {
        }
        if (rest.empty())
        {
            return std::unexpected(EmmetFailure::unreadable);
        }
        if (consumed(rest, ']'))
        {
            return {};
        }
        auto read = attribute(rest);
        if (!read.has_value())
        {
            return std::unexpected(read.error());
        }
        into.push_back(std::move(read).value());
    }
}

[[nodiscard]] Step text_part(std::string_view &rest, EmmetNode &node)
{
    auto text = braced_text(rest);
    if (!text.has_value())
    {
        return std::unexpected(text.error());
    }
    node.text = std::move(text).value();
    return {};
}

// `#` `.`（mark）の後の値。jsx は続けて書いた印（`..a` `##a`・上流の multiple）と、印の直後の
// `{式}`（上流の expression・`.{a}`）も読む。
[[nodiscard]] Step short_attribute(std::string_view &rest, EmmetNode &node, char mark, bool jsx)
{
    const std::string_view name = mark == '#' ? "id" : "class";
    bool multiple = false;
    while (jsx && consumed(rest, mark))
    {
        multiple = true;
    }
    if (!jsx || !consumed(rest, '{'))
    {
        node.attributes.push_back(
            EmmetAttribute{std::string(name), optional_name(rest), false, multiple});
        return {};
    }
    auto text = braced_text(rest);
    if (!text.has_value())
    {
        return std::unexpected(text.error());
    }
    node.attributes.push_back(
        EmmetAttribute{std::string(name), std::move(text).value(), true, multiple});
    return {};
}

// 名前の後の 1 つの部分（`#id` `.class` `[...]` `{...}`）。読んだら true、部分でなければ false。
[[nodiscard]] std::expected<bool, EmmetFailure> item_part(std::string_view &rest, EmmetNode &node,
                                                          bool jsx)
{
    if (consumed(rest, '#'))
    {
        return short_attribute(rest, node, '#', jsx).transform([] { return true; });
    }
    if (consumed(rest, '.'))
    {
        return short_attribute(rest, node, '.', jsx).transform([] { return true; });
    }
    if (consumed(rest, '['))
    {
        return attribute_list(rest, node.attributes).transform([] { return true; });
    }
    if (consumed(rest, '{'))
    {
        return text_part(rest, node).transform([] { return true; });
    }
    return false;
}

// `*` の後の数。数の無い `*` と `*0` は 1 回（上流と同じ）。上限を越えれば too_large。
[[nodiscard]] std::expected<std::size_t, EmmetFailure> repeat_count(std::string_view &rest)
{
    std::size_t count = 0;
    while (!rest.empty() && is_digit(rest.front()))
    {
        count = count * 10U + static_cast<std::size_t>(rest.front() - '0');
        rest.remove_prefix(1);
        if (count > emmet_node_limit)
        {
            return std::unexpected(EmmetFailure::too_large);
        }
    }
    return std::max<std::size_t>(count, 1U);
}

// 回数 `*N` と閉じる印 `/`。
[[nodiscard]] Step repeat_and_close(std::string_view &rest, EmmetNode &node)
{
    if (consumed(rest, '*'))
    {
        const bool digits = !rest.empty() && is_digit(rest.front());
        const auto count = repeat_count(rest);
        if (!count.has_value())
        {
            return std::unexpected(count.error());
        }
        node.repeat = count.value();
        node.implicit = !digits;
        node.counted = true;
    }
    node.self_closing = consumed(rest, '/');
    return {};
}

[[nodiscard]] Parsed item(std::string_view &rest, bool jsx)
{
    EmmetNode node;
    node.name = element_name(rest, jsx);
    bool any = !node.name.empty();
    while (true)
    {
        const auto part = item_part(rest, node, jsx);
        if (!part.has_value())
        {
            return std::unexpected(part.error());
        }
        if (!part.value())
        {
            break;
        }
        any = true;
    }
    if (!any)
    {
        return std::unexpected(EmmetFailure::unreadable);
    }
    return repeat_and_close(rest, node).transform([&node] { return std::move(node); });
}

[[nodiscard]] Step sequence(std::string_view &rest, EmmetNode &root, std::size_t depth, bool jsx);

// 1 つの要素か組。組の `)` は列の終わりなら省ける（上流と同じ）。
[[nodiscard]] Parsed element(std::string_view &rest, std::size_t depth, bool jsx)
{
    if (!consumed(rest, '('))
    {
        return item(rest, jsx);
    }
    EmmetNode group;
    group.group = true;
    const auto inner = sequence(rest, group, depth, jsx);
    if (!inner.has_value())
    {
        return std::unexpected(inner.error());
    }
    static_cast<void>(consumed(rest, ')'));
    return repeat_and_close(rest, group).transform([&group] { return std::move(group); });
}

// 要素の後の演算子。続きを読むなら true、列の終わりなら false。`>` は今の要素を親にし、`^` は 1 つ
// につき 1 段上る（根より上へは上らない）。
[[nodiscard]] std::expected<bool, EmmetFailure>
operator_step(std::string_view &rest, std::vector<EmmetNode *> &contexts, EmmetNode *last)
{
    if (at_end(rest))
    {
        return false;
    }
    if (consumed(rest, '>'))
    {
        contexts.push_back(last);
        return !at_end(rest);
    }
    if (consumed(rest, '+'))
    {
        return !at_end(rest);
    }
    if (rest.front() != '^')
    {
        return std::unexpected(EmmetFailure::unreadable);
    }
    while (consumed(rest, '^'))
    {
        if (contexts.size() > 1)
        {
            contexts.pop_back();
        }
    }
    return !at_end(rest);
}

// 要素と演算子の並びを root の子に読む。親の列（contexts）の要素は、深い側の子を足している間は
// 足さないので、指す先は動かない。
Step sequence(std::string_view &rest, EmmetNode &root, std::size_t depth, bool jsx)
{
    std::vector<EmmetNode *> contexts{&root};
    while (true)
    {
        if (depth + contexts.size() > emmet_depth_limit)
        {
            return std::unexpected(EmmetFailure::too_large);
        }
        auto read = element(rest, depth + contexts.size(), jsx);
        if (!read.has_value())
        {
            return std::unexpected(read.error());
        }
        EmmetNode &parent = *contexts.back();
        parent.children.push_back(std::move(read).value());
        const auto more = operator_step(rest, contexts, &parent.children.back());
        if (!more.has_value())
        {
            return std::unexpected(more.error());
        }
        if (!more.value())
        {
            return {};
        }
    }
}
} // namespace

std::expected<EmmetNode, EmmetFailure> emmet_parsed(std::string_view abbreviation,
                                                    EmmetSyntax syntax)
{
    EmmetNode root;
    root.group = true;
    const auto read = sequence(abbreviation, root, 0, syntax == EmmetSyntax::jsx);
    if (!read.has_value())
    {
        return std::unexpected(read.error());
    }
    if (!abbreviation.empty())
    {
        return std::unexpected(EmmetFailure::unreadable);
    }
    return root;
}
} // namespace nenenib::core
