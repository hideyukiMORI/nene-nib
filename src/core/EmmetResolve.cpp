#include "EmmetResolve.hpp"

#include "EmmetEscape.hpp"
#include "EmmetParse.hpp"
#include "EmmetSnippets.hpp"
#include "EmmetSyntax.hpp"
#include "EmmetTags.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
using Nodes = std::vector<EmmetNode>;
using Step = std::expected<void, EmmetFailure>;
using Unrolled = std::expected<Nodes, EmmetFailure>;
// 解いている途中の別名の省略記法（上流と同じく、同じ別名の中でもう一度同じ別名に当たったら、
// その要素はそのまま残す・`img` → `img[src alt]/` の `img`）。
using SnippetStack = std::vector<std::string_view>;
// 回数を書いた祖先の並び（外から内へ）。1 つは今の番号（0 から）と回数の数（上流の repeater の
// value と count）。
using Repeaters = std::vector<std::pair<std::size_t, std::size_t>>;
using Text = std::expected<std::string, EmmetFailure>;

// index を width 桁に 0 で埋めた数（`$$` → 01）。width が 0 なら空。
[[nodiscard]] std::string padded(std::size_t index, std::size_t width)
{
    if (width == 0)
    {
        return {};
    }
    std::array<char, 24> digits{};
    const auto written = std::to_chars(digits.data(), digits.data() + digits.size(), index);
    const auto size = static_cast<std::size_t>(written.ptr - digits.data());
    std::string text(width > size ? width - size : 0U, '0');
    text.append(digits.data(), size);
    return text;
}

// 番号の修飾 `@` の後（上流の repeaterNumber）: 上る段の数 `^`・逆順 `-`・始まり N（書かなければ
// 1）と、読んだ字の数。N が emmet_number_limit を越えれば too_large（上流は JavaScript の数なので、
// 大きな N では桁が丸まる）。
using Modifier = std::tuple<std::size_t, bool, std::size_t, std::size_t>;

[[nodiscard]] std::expected<Modifier, EmmetFailure> modifier_at(std::string_view text,
                                                                std::size_t at)
{
    const std::size_t begin = at;
    std::size_t parent = 0;
    for (; at < text.size() && text[at] == '^'; ++at)
    {
        ++parent;
    }
    const bool reverse = at < text.size() && text[at] == '-';
    at += reverse ? 1U : 0U;
    const std::size_t digits = std::min(text.find_first_not_of("0123456789", at), text.size());
    std::size_t base = digits > at ? 0U : 1U;
    for (; at < digits; ++at)
    {
        base = base * 10U + static_cast<std::size_t>(text[at] - '0');
        if (base > emmet_number_limit)
        {
            return std::unexpected(EmmetFailure::too_large);
        }
    }
    return Modifier{parent, reverse, base, at - begin};
}

// 修飾を当てた番号（上流の RepeaterNumber）。回数の無い所は修飾によらず 1。逆順は最も近い回数の
// 数から数え、`^` は上った祖先の番号（0 から）× 最も近い回数の数を足す。
[[nodiscard]] std::size_t number_of(const Repeaters &repeaters, const Modifier &modifier)
{
    if (repeaters.empty())
    {
        return 1;
    }
    const auto &[parent, reverse, base, size] = modifier;
    const auto [round, count] = repeaters.back();
    std::size_t number = reverse ? base + count - round - 1U : base + round;
    const std::size_t last = repeaters.size() - 1U;
    const std::size_t outer = parent > last ? 0U : last - parent;
    number += outer != last ? count * repeaters.at(outer).first : 0U;
    return number;
}

// run_begin からの `$` の並び（と直後の修飾 `@`）を番号にして out に足し、次の位置を返す。続く `$`
// の数が桁の数。`${` の最後の `$` は跳び先の印なので残す。
[[nodiscard]] std::expected<std::size_t, EmmetFailure> number_run(std::string_view text,
                                                                  std::size_t run_begin,
                                                                  const Repeaters &repeaters,
                                                                  std::string &out)
{
    const std::size_t run_end = std::min(text.find_first_not_of('$', run_begin), text.size());
    const char next = run_end < text.size() ? text[run_end] : '\0';
    const auto modifier =
        next == '@' ? modifier_at(text, run_end + 1U) : Modifier{0U, false, 1U, 0U};
    if (!modifier.has_value())
    {
        return std::unexpected(modifier.error());
    }
    out += padded(number_of(repeaters, modifier.value()),
                  run_end - run_begin - (next == '{' ? 1U : 0U));
    out.append(next == '{' ? "$" : "");
    return run_end + (next == '@' ? 1U + std::get<3>(modifier.value()) : 0U);
}

// 番号の印 `$` を置いた文字（`$@-` `$$@3` の修飾も）。逃がし `\x`（`\$`）は番号にせず `\x` のまま
// 写す（外すのは名前なら numbered_copy、値なら書く段）。
[[nodiscard]] Text numbered(std::string_view text, const Repeaters &repeaters)
{
    std::string out;
    std::size_t at = 0;
    while (at < text.size())
    {
        const std::size_t run_begin = text.find_first_of("$\\", at);
        out.append(text.substr(at, run_begin - at));
        if (run_begin == std::string_view::npos)
        {
            break;
        }
        if (text[run_begin] == '\\')
        {
            out.append(text.substr(run_begin, 2));
            at = run_begin + 2;
            continue;
        }
        const auto next = number_run(text, run_begin, repeaters, out);
        if (!next.has_value())
        {
            return std::unexpected(next.error());
        }
        at = next.value();
    }
    return out;
}

[[nodiscard]] std::expected<std::optional<std::string>, EmmetFailure>
numbered_value(const std::optional<std::string> &value, const Repeaters &repeaters)
{
    if (!value.has_value())
    {
        return std::nullopt;
    }
    return numbered(value.value(), repeaters)
        .transform([](std::string text) { return std::optional{std::move(text)}; });
}

// 属性の名前（逃がしを外す）と値（逃がしを残す）に番号を置いた物。
[[nodiscard]] std::expected<EmmetAttribute, EmmetFailure>
numbered_attribute(const EmmetAttribute &attribute, const Repeaters &repeaters)
{
    auto name = numbered(attribute.name, repeaters);
    auto value = numbered_value(attribute.value, repeaters);
    if (!name.has_value() || !value.has_value())
    {
        return std::unexpected(name.has_value() ? value.error() : name.error());
    }
    return EmmetAttribute{emmet_unescaped(name.value()), std::move(value).value(),
                          attribute.expression, attribute.multiple};
}

// 子を除いた節の写しに番号を置いた物。要素と属性の名前はここで逃がしを外す（別名の表を引くのも
// 書くのも外した名前）。値と文字は書く段まで逃がしを残す（`\${` を跳び先にしない）。
[[nodiscard]] std::expected<EmmetNode, EmmetFailure> numbered_copy(const EmmetNode &node,
                                                                   const Repeaters &repeaters)
{
    EmmetNode copy;
    auto name = numbered(node.name, repeaters);
    auto text = numbered_value(node.text, repeaters);
    if (!name.has_value() || !text.has_value())
    {
        return std::unexpected(name.has_value() ? text.error() : name.error());
    }
    copy.name = emmet_unescaped(name.value());
    copy.text = std::move(text).value();
    for (const EmmetAttribute &attribute : node.attributes)
    {
        auto numbered_one = numbered_attribute(attribute, repeaters);
        if (!numbered_one.has_value())
        {
            return std::unexpected(numbered_one.error());
        }
        copy.attributes.push_back(std::move(numbered_one).value());
    }
    copy.self_closing = node.self_closing;
    copy.group = node.group;
    return copy;
}

// 広げた節を並びに置く。組は子を親の並びへ開く。
[[nodiscard]] Step placed_into(EmmetNode node, Nodes &out, std::size_t &count)
{
    if (node.group)
    {
        std::ranges::move(node.children, std::back_inserter(out));
        return {};
    }
    if (++count > emmet_node_limit)
    {
        return std::unexpected(EmmetFailure::too_large);
    }
    out.push_back(std::move(node));
    return {};
}

[[nodiscard]] Unrolled unrolled_children(const Nodes &nodes, Repeaters &repeaters,
                                         std::size_t &count);

// 1 回ぶんの写し（番号を置いた節と、広げた子）を並びに置く。
[[nodiscard]] Step unrolled_round(const EmmetNode &node, Repeaters &repeaters, Nodes &out,
                                  std::size_t &count)
{
    auto copy = numbered_copy(node, repeaters);
    if (!copy.has_value())
    {
        return std::unexpected(copy.error());
    }
    auto children = unrolled_children(node.children, repeaters, count);
    if (!children.has_value())
    {
        return std::unexpected(children.error());
    }
    copy.value().children = std::move(children).value();
    return placed_into(std::move(copy).value(), out, count);
}

// 回数を広げる。回数 `*` を書いた節は自分の番号（0 から・回数の数と組で積む）、書いていない節は
// 最も近い回数を書いた祖先の番号を使う（上流の state.repeaters）。
[[nodiscard]] Step unrolled_into(const EmmetNode &node, Repeaters &repeaters, Nodes &out,
                                 std::size_t &count)
{
    if (!node.counted)
    {
        return unrolled_round(node, repeaters, out, count);
    }
    for (std::size_t round = 0; round < node.repeat; ++round)
    {
        repeaters.emplace_back(round, node.repeat);
        const auto step = unrolled_round(node, repeaters, out, count);
        repeaters.pop_back();
        if (!step.has_value())
        {
            return step;
        }
    }
    return {};
}

Unrolled unrolled_children(const Nodes &nodes, Repeaters &repeaters, std::size_t &count)
{
    Nodes out;
    for (const EmmetNode &node : nodes)
    {
        const auto step = unrolled_into(node, repeaters, out, count);
        if (!step.has_value())
        {
            return std::unexpected(step.error());
        }
    }
    return out;
}

[[nodiscard]] Unrolled resolved_nodes(Nodes nodes, SnippetStack &stack);

// 別名が広がる節の並び。値が段 1 に無い記法を使う行（`select:d` の `[disabled.]`）は読めないので、
// 展開の全体を unreadable で断る（黙って別のタグにしない・ADR 0201 の結果の限界）。
[[nodiscard]] Unrolled snippet_nodes(std::string_view abbreviation, SnippetStack &stack)
{
    std::size_t count = 0;
    Repeaters repeaters;
    auto unrolled = emmet_parsed(abbreviation, EmmetSyntax::html)
                        .and_then([&count, &repeaters](const EmmetNode &parsed)
                                  { return unrolled_children(parsed.children, repeaters, count); });
    if (!unrolled.has_value())
    {
        return unrolled;
    }
    stack.push_back(abbreviation);
    auto tops = resolved_nodes(std::move(unrolled).value(), stack);
    stack.pop_back();
    return tops;
}

// 書いた要素の属性・閉じる印・文字を、別名が広がった一番上の節へ写す（属性は別名の後ろに足す）。
void merged_into(const EmmetNode &from, EmmetNode &top)
{
    top.attributes.insert(top.attributes.end(), from.attributes.begin(), from.attributes.end());
    top.self_closing = top.self_closing || from.self_closing;
    if (from.text.has_value())
    {
        top.text = from.text;
    }
}

// 最後の子を辿った一番深い節（書いた要素の子を入れる所・`!>p` の `p` は `body` の中）。
[[nodiscard]] EmmetNode &deepest_of(EmmetNode &node) noexcept
{
    EmmetNode *deepest = &node;
    while (!deepest->children.empty())
    {
        deepest = &deepest->children.back();
    }
    return *deepest;
}

[[nodiscard]] std::optional<std::string_view> unresolved_snippet(const EmmetNode &node,
                                                                 const SnippetStack &stack)
{
    if (node.name.empty())
    {
        return std::nullopt;
    }
    const auto snippet = emmet_snippet(node.name);
    if (!snippet.has_value() || std::ranges::contains(stack, snippet.value()))
    {
        return std::nullopt;
    }
    return snippet;
}

[[nodiscard]] Step resolve_into(EmmetNode node, SnippetStack &stack, Nodes &out)
{
    const auto snippet = unresolved_snippet(node, stack);
    auto tops = snippet.has_value() ? snippet_nodes(snippet.value(), stack) : Unrolled{Nodes{}};
    auto children = resolved_nodes(std::move(node.children), stack);
    if (!tops.has_value() || !children.has_value())
    {
        return std::unexpected(tops.has_value() ? children.error() : tops.error());
    }
    if (tops.value().empty())
    {
        node.children = std::move(children).value();
        out.push_back(std::move(node));
        return {};
    }
    for (EmmetNode &top : tops.value())
    {
        merged_into(node, top);
    }
    std::ranges::move(children.value(),
                      std::back_inserter(deepest_of(tops.value().back()).children));
    std::ranges::move(tops.value(), std::back_inserter(out));
    return {};
}

Unrolled resolved_nodes(Nodes nodes, SnippetStack &stack)
{
    Nodes out;
    for (EmmetNode &node : nodes)
    {
        const auto step = resolve_into(std::move(node), stack, out);
        if (!step.has_value())
        {
            return std::unexpected(step.error());
        }
    }
    return out;
}

[[nodiscard]] std::optional<std::string> joined_classes(const std::optional<std::string> &first,
                                                        const std::optional<std::string> &next)
{
    if (!first.has_value() || !next.has_value())
    {
        return first.has_value() ? first : next;
    }
    return first.value() + (first.value().empty() ? "" : " ") + next.value();
}

// 同じ名前の属性を最初の位置に 1 つにまとめる。class は空白でつなぎ、ほかは後の値で置き換える。
// 印（multiple）は最初の物のまま、式（expression）は class なら最初の物のまま、ほかはどちらかが式
// なら式（上流の mergeAttributes と mergeDeclarations）。
void merge_attributes(std::vector<EmmetAttribute> &attributes)
{
    std::vector<EmmetAttribute> merged;
    for (EmmetAttribute &attribute : attributes)
    {
        auto found = std::ranges::find(merged, attribute.name, &EmmetAttribute::name);
        if (found == merged.end())
        {
            merged.push_back(std::move(attribute));
            continue;
        }
        const bool joined = attribute.name == "class";
        found->value = joined ? joined_classes(found->value, attribute.value) : attribute.value;
        found->expression = found->expression || (!joined && attribute.expression);
    }
    attributes = std::move(merged);
}

// 名前を省いた要素に名前を付け、属性をまとめる。parent は親の節の名前（文字だけの節なら空）。
void transform(Nodes &nodes, std::string_view parent)
{
    for (EmmetNode &node : nodes)
    {
        if (node.name.empty() && !node.attributes.empty())
        {
            node.name = std::string(emmet_implicit_name(parent));
        }
        merge_attributes(node.attributes);
        transform(node.children, node.name);
    }
}

[[nodiscard]] std::size_t node_count(const Nodes &nodes) noexcept
{
    std::size_t count = nodes.size();
    for (const EmmetNode &node : nodes)
    {
        count += node_count(node.children);
    }
    return count;
}
} // namespace

std::expected<EmmetNode, EmmetFailure> emmet_resolved(const EmmetNode &root)
{
    std::size_t count = 0;
    Repeaters repeaters;
    auto unrolled = unrolled_children(root.children, repeaters, count);
    if (!unrolled.has_value())
    {
        return std::unexpected(unrolled.error());
    }
    SnippetStack stack;
    auto children = resolved_nodes(std::move(unrolled).value(), stack);
    if (!children.has_value())
    {
        return std::unexpected(children.error());
    }
    EmmetNode resolved;
    resolved.group = true;
    resolved.children = std::move(children).value();
    transform(resolved.children, "");
    if (node_count(resolved.children) > emmet_node_limit)
    {
        return std::unexpected(EmmetFailure::too_large);
    }
    return resolved;
}
} // namespace nenenib::core
