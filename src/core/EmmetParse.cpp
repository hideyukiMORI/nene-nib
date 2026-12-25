#include "EmmetParse.hpp"

#include "EmmetSyntax.hpp"

#include <algorithm>
#include <array>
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

// at からの名前の 1 字の長さ（名前に使えない字なら 0）。逃がし `\x` は `x` が何でも含める。
// 番号 `$` は後の修飾 `@^-N`（`li.a$@-3`）と、包む文字の印 `$#` も含める。
// 数字に挟まれた `/`（`.w-1/2`）と、上流が名前に使う 6 つの字（Ä Ö Ü ä ö ü）も名前の字。
[[nodiscard]] std::size_t name_letter_size(std::string_view rest, std::size_t at) noexcept
{
    constexpr std::array<std::string_view, 6> umlauts{"\u00c4", "\u00d6", "\u00dc",
                                                      "\u00e4", "\u00f6", "\u00fc"};
    if (rest[at] == '\\')
    {
        return letter_size(rest, at);
    }
    if (rest[at] == '$')
    {
        return number_size(rest, at);
    }
    if (rest[at] == '/')
    {
        return at > 0 && at + 1 < rest.size() && is_digit(rest[at - 1]) && is_digit(rest[at + 1])
                   ? 1U
                   : 0U;
    }
    return is_name_character(rest[at])                          ? 1U
           : std::ranges::contains(umlauts, rest.substr(at, 2)) ? 2U
                                                                : 0U;
}

// 名前の文字の並び。逃がし `\x` は `\x` のまま残す（emmet_unescaped が後で外す・`div\.x` →
// `div.x`）。
[[nodiscard]] std::string read_name(std::string_view &rest)
{
    std::size_t size = 0;
    std::size_t letter = 1;
    while (letter > 0 && size < rest.size())
    {
        letter = name_letter_size(rest, size);
        size += letter;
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

// at の `{` から対応する `}` までの長さ。閉じなければ終わりまで。
[[nodiscard]] std::size_t braced_size(std::string_view rest, std::size_t at) noexcept
{
    std::size_t depth = 0;
    for (std::size_t end = at; end < rest.size(); end += letter_size(rest, end))
    {
        depth += rest[end] == '{' ? 1U : 0U;
        depth -= rest[end] == '}' ? 1U : 0U;
        if (depth == 0)
        {
            return end + 1 - at;
        }
    }
    return rest.size() - at;
}

// 引用符の無い属性の名前と値の長さ（上流の literal）。空白と、stops の字と、開いていない `]` で終わ
// る。`{ }` の中の字と、入れ子の `[ ]`（`[[a]=b]`）と、逃がし `\x` は含める。
[[nodiscard]] std::size_t literal_size(std::string_view rest, std::string_view stops) noexcept
{
    std::size_t brackets = 0;
    std::size_t at = 0;
    while (at < rest.size())
    {
        const char letter = rest[at];
        if (stops.contains(letter) || (letter == ']' && brackets == 0))
        {
            break;
        }
        brackets += static_cast<std::size_t>(letter == '[');
        brackets -= static_cast<std::size_t>(letter == ']');
        at += letter == '{' ? braced_size(rest, at) : letter_size(rest, at);
    }
    return at;
}

[[nodiscard]] std::string bare_value(std::string_view &rest)
{
    const std::size_t size = literal_size(rest, " \t");
    std::string value(rest.substr(0, size));
    rest.remove_prefix(size);
    return value;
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

// `=` の後の値。引用符か `{` か、そのままの字で、何も書いていなければ値なし（出力では跳び先）。
[[nodiscard]] Step attribute_value(std::string_view &rest, EmmetAttribute &read)
{
    if (rest.starts_with('{'))
    {
        read_expression(rest, read);
        return {};
    }
    if (rest.starts_with('"') || rest.starts_with('\''))
    {
        read.quoted = true;
        return quoted_value(rest).transform([&read](std::string value)
                                            { read.value = std::move(value); });
    }
    std::string value = bare_value(rest);
    read.value = value.empty() ? std::nullopt : std::optional{std::move(value)};
    return {};
}

// `[` の中の 1 つの属性（`name` か `name=value`）。引用符だけの値（`["a"]`）は名前の無い属性。
// 名前の印 `!` `.` は番号を置いた後に外す（emmet_resolved）。
[[nodiscard]] std::expected<EmmetAttribute, EmmetFailure> attribute(std::string_view &rest)
{
    EmmetAttribute read;
    if (rest.starts_with('"') || rest.starts_with('\''))
    {
        return attribute_value(rest, read).transform([&read] { return std::move(read); });
    }
    const std::size_t size = literal_size(rest, " \t=");
    if (size == 0)
    {
        return std::unexpected(EmmetFailure::unreadable);
    }
    read.name = rest.substr(0, size);
    rest.remove_prefix(size);
    if (!consumed(rest, '='))
    {
        return read;
    }
    return attribute_value(rest, read).transform([&read] { return std::move(read); });
}

void skip_blanks(std::string_view &rest) noexcept
{
    rest.remove_prefix(std::min(rest.find_first_not_of(" \t"), rest.size()));
}

// `[` の後から `]` までの属性の並び。空白で区切る。閉じなければ読めない。何も書いていない `[]` は
// 名前の無い属性を 1 つ置く（`[]` は `<div>`・上流は属性の空の列を持つ）。
[[nodiscard]] Step attribute_list(std::string_view &rest, std::vector<EmmetAttribute> &into)
{
    skip_blanks(rest);
    while (!rest.empty() && rest.front() != ']')
    {
        auto read = attribute(rest);
        if (!read.has_value())
        {
            return std::unexpected(read.error());
        }
        into.push_back(std::move(read).value());
        skip_blanks(rest);
    }
    if (!consumed(rest, ']'))
    {
        return std::unexpected(EmmetFailure::unreadable);
    }
    if (into.empty())
    {
        into.emplace_back();
    }
    return {};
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

// `*` の後の回数を節に書く。
[[nodiscard]] Step repeat_part(std::string_view &rest, EmmetNode &node)
{
    const bool digits = !rest.empty() && is_digit(rest.front());
    return repeat_count(rest).transform(
        [&node, digits](std::size_t count)
        {
            node.repeat = count;
            node.implicit = !digits;
            node.counted = true;
        });
}

// まだ何も書いていない要素か。
[[nodiscard]] bool unwritten(const EmmetNode &node) noexcept
{
    return node.name.empty() && node.attributes.empty() && !node.text.has_value();
}

// 名前の後の 1 つの部分（`#id` `.class` `[...]` `{...}` と、何かの後の回数 `*N`）。
// 読んだら true、部分でなければ false。
// 2 つ目の文字と回数は部分でない（文字は隣の節・上流の element）。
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
    if (!node.text.has_value() && consumed(rest, '{'))
    {
        return text_part(rest, node).transform([] { return true; });
    }
    if (!node.counted && !unwritten(node) && consumed(rest, '*'))
    {
        return repeat_part(rest, node).transform([] { return true; });
    }
    return false;
}

// 閉じる印 `/` と、その後の回数（`br/*3`）。
[[nodiscard]] Step close_part(std::string_view &rest, EmmetNode &node)
{
    node.self_closing = consumed(rest, '/');
    if (node.self_closing && !node.counted && consumed(rest, '*'))
    {
        return repeat_part(rest, node);
    }
    return {};
}

[[nodiscard]] Parsed item(std::string_view &rest, bool jsx)
{
    EmmetNode node;
    node.name = element_name(rest, jsx);
    auto part = item_part(rest, node, jsx);
    while (part.has_value() && part.value())
    {
        part = item_part(rest, node, jsx);
    }
    if (!part.has_value() || unwritten(node))
    {
        return std::unexpected(part.has_value() ? EmmetFailure::unreadable : part.error());
    }
    return close_part(rest, node).transform([&node] { return std::move(node); });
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
    if (!consumed(rest, ')') || !consumed(rest, '*'))
    {
        return group;
    }
    return repeat_part(rest, group).transform([&group] { return std::move(group); });
}

// 要素の後の演算子。続きを読むなら true、列の終わりなら false。`>` は今の要素を親にし、`^` は 1 つ
// につき 1 段上る（根より上へは上らない）。演算子が無ければ、次の要素は隣（`p{a}{b}` `br/p`・上流の
// statements）。
[[nodiscard]] bool operator_step(std::string_view &rest, std::vector<EmmetNode *> &contexts,
                                 EmmetNode *last)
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
        if (!operator_step(rest, contexts, &parent.children.back()))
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
