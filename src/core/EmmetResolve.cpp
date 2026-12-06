#include "EmmetResolve.hpp"

#include "EmmetEscape.hpp"
#include "EmmetParse.hpp"
#include "EmmetSnippets.hpp"
#include "EmmetTags.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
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

// 番号の印 `$` を置いた文字。続く `$` の数が桁の数。`${` の `$` は跳び先の印なので残す。逃がし
// `\x`（`\$`）は番号にせず `\x` のまま写す（外すのは名前なら numbered_copy、値なら書く段）。
[[nodiscard]] std::string numbered(std::string_view text, std::size_t index)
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
        const std::size_t run_end = std::min(text.find_first_not_of('$', run_begin), text.size());
        const bool field = run_end < text.size() && text[run_end] == '{';
        out += padded(index, run_end - run_begin - (field ? 1U : 0U));
        out.append(field ? "$" : "");
        at = run_end;
    }
    return out;
}

[[nodiscard]] std::optional<std::string> numbered_value(const std::optional<std::string> &value,
                                                        std::size_t index)
{
    return value.transform([index](const std::string &text) { return numbered(text, index); });
}

// 子を除いた節の写しに番号を置いた物。要素と属性の名前はここで逃がしを外す（別名の表を引くのも
// 書くのも外した名前）。値と文字は書く段まで逃がしを残す（`\${` を跳び先にしない）。
[[nodiscard]] EmmetNode numbered_copy(const EmmetNode &node, std::size_t index)
{
    EmmetNode copy;
    copy.name = emmet_unescaped(numbered(node.name, index));
    for (const EmmetAttribute &attribute : node.attributes)
    {
        copy.attributes.push_back(EmmetAttribute{emmet_unescaped(numbered(attribute.name, index)),
                                                 numbered_value(attribute.value, index)});
    }
    copy.text = numbered_value(node.text, index);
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

[[nodiscard]] Unrolled unrolled_children(const Nodes &nodes, std::size_t index, std::size_t &count);

// 回数を広げる。回数を持つ節は自分の番号（1 から）、持たない節は最も近い回数を持つ祖先の番号を使
// う。
[[nodiscard]] Step unrolled_into(const EmmetNode &node, std::size_t inherited, Nodes &out,
                                 std::size_t &count)
{
    for (std::size_t round = 1; round <= node.repeat; ++round)
    {
        const std::size_t index = node.repeat > 1 ? round : inherited;
        EmmetNode copy = numbered_copy(node, index);
        auto children = unrolled_children(node.children, index, count);
        if (!children.has_value())
        {
            return std::unexpected(children.error());
        }
        copy.children = std::move(children).value();
        const auto placed = placed_into(std::move(copy), out, count);
        if (!placed.has_value())
        {
            return placed;
        }
    }
    return {};
}

Unrolled unrolled_children(const Nodes &nodes, std::size_t index, std::size_t &count)
{
    Nodes out;
    for (const EmmetNode &node : nodes)
    {
        const auto step = unrolled_into(node, index, out, count);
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
    auto unrolled = emmet_parsed(abbreviation)
                        .and_then([&count](const EmmetNode &parsed)
                                  { return unrolled_children(parsed.children, 1, count); });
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
        found->value = attribute.name == "class" ? joined_classes(found->value, attribute.value)
                                                 : attribute.value;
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
    auto unrolled = unrolled_children(root.children, 1, count);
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
