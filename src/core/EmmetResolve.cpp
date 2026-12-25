#include "EmmetResolve.hpp"

#include "EmmetEscape.hpp"
#include "EmmetField.hpp"
#include "EmmetHref.hpp"
#include "EmmetParse.hpp"
#include "EmmetRender.hpp"
#include "EmmetSnippets.hpp"
#include "EmmetSyntax.hpp"
#include "EmmetTags.hpp"
#include "EmmetUnrolling.hpp"
#include "EmmetWrap.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <iterator>
#include <optional>
#include <span>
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
[[nodiscard]] std::size_t number_of(const std::vector<EmmetRound> &rounds, const Modifier &modifier)
{
    if (rounds.empty())
    {
        return 1;
    }
    const auto &[parent, reverse, base, size] = modifier;
    const auto [round, count, implicit] = rounds.back();
    std::size_t number = reverse ? base + count - round - 1U : base + round;
    const std::size_t last = rounds.size() - 1U;
    const std::size_t outer = parent > last ? 0U : last - parent;
    number += outer != last ? count * std::get<0>(rounds.at(outer)) : 0U;
    return number;
}

// 字のまま木に置く文字（印に読まれる字を逃がす）。
[[nodiscard]] std::string escaped_text(std::string_view plain)
{
    std::string text;
    for (const char letter : plain)
    {
        text.append(std::string_view{"\\${}"}.contains(letter) ? "\\" : "");
        text += letter;
    }
    return text;
}

// 包む 1 行を、印に読まれる字を逃がして text に足す（外すのは値なら書く段、名前なら
// numbered_copy）。包んだ文字の合計が emmet_output_limit を越えれば偽。
[[nodiscard]] bool append_wrapped(EmmetUnrolling &unrolling, std::string_view line,
                                  std::string &text)
{
    unrolling.inserted_bytes += line.size() + 1U;
    if (unrolling.inserted_bytes > emmet_output_limit)
    {
        return false;
    }
    text += escaped_text(line);
    return true;
}

// 包む文字（上流の getText）。position は暗黙の回数の番号で、その番号の空白でない行を、値なしなら
// 全部の行を改行でつないだ物を返す。包まない展開では空（上流も `$#` を空にする）。合計が上限を
// 越えれば too_large（`p{$#}*9999` の写しを作り続けない）。
[[nodiscard]] Text wrapped_text(EmmetUnrolling &unrolling, std::optional<std::size_t> position)
{
    unrolling.used = true;
    std::string text;
    bool fits = true;
    if (position.has_value())
    {
        fits = position.value() >= unrolling.filled.size() ||
               append_wrapped(unrolling, unrolling.filled.at(position.value()), text);
    }
    else
    {
        for (std::size_t index = 0; fits && index < unrolling.lines.size(); ++index)
        {
            text.append(index == 0 ? "" : "\n");
            fits = append_wrapped(unrolling, unrolling.lines[index], text);
        }
    }
    return fits ? Text{std::move(text)} : std::unexpected(EmmetFailure::too_large);
}

// `$#` の文字（上流の RepeaterPlaceholder）。一番内側の暗黙の回数の行、暗黙の回数の外なら全部の行。
[[nodiscard]] Text placeholder_text(EmmetUnrolling &unrolling)
{
    unrolling.inserted = true;
    std::optional<std::size_t> position;
    for (const auto &[round, count, implicit] : unrolling.rounds)
    {
        position = implicit ? std::optional{round} : position;
    }
    return wrapped_text(unrolling, position);
}

// 変数 `${名前}` の値（上流の既定の variables）。表に無い名前は名前のまま、`${}` は空。
[[nodiscard]] std::string_view variable_value(std::string_view name) noexcept
{
    constexpr std::array<std::pair<std::string_view, std::string_view>, 5> variables{{
        {"lang", "en"},
        {"locale", "en-US"},
        {"charset", "UTF-8"},
        {"indentation", "\t"},
        {"newline", "\n"},
    }};
    const auto found = std::ranges::find_if(variables, [name](const auto &variable)
                                            { return variable.first == name; });
    return found == variables.end() ? name : found->second;
}

// mark の `${` を out に足し、次の位置を返す。跳び先は仮の値ごと字のまま写し（中の `$` `$#`
// `${lang}` は印でない・`p{${1:$#}}` は包む文字を置いたと数えない・上流の
// Field）、変数は値に替え、閉じない印は
// `${` のまま残す。
[[nodiscard]] std::size_t marked_copy(std::string_view text, std::size_t mark, std::string &out)
{
    if (const auto field = emmet_field_at(text, mark); field.has_value())
    {
        const std::size_t end = std::get<2>(field.value()) + 1;
        out += text.substr(mark, end - mark);
        return end;
    }
    const std::size_t begin = mark + 2;
    const std::size_t close = emmet_closing_brace(text, begin);
    if (close == std::string_view::npos || (text[begin] >= '0' && text[begin] <= '9'))
    {
        out += "${";
        return begin;
    }
    out += escaped_text(variable_value(text.substr(begin, close - begin)));
    return close + 1;
}

// run_begin からの `$` の並び（と直後の修飾 `@`）を番号にして out に足し、次の位置を返す。続く `$`
// の数が桁の数。1 つだけの `$` の直後の `#` は包む文字の印 `$#`（#2473）、`{` は跳び先か変数の印。
[[nodiscard]] std::expected<std::size_t, EmmetFailure> number_run(std::string_view text,
                                                                  std::size_t run_begin,
                                                                  EmmetUnrolling &unrolling,
                                                                  std::string &out)
{
    const std::size_t run_end = std::min(text.find_first_not_of('$', run_begin), text.size());
    const char next = run_end < text.size() ? text[run_end] : '\0';
    if (next == '#' && run_end == run_begin + 1U)
    {
        return placeholder_text(unrolling).transform(
            [&out, run_end](const std::string &wrapped)
            {
                out += wrapped;
                return run_end + 1U;
            });
    }
    if (next == '{' && run_end == run_begin + 1U)
    {
        return marked_copy(text, run_begin, out);
    }
    const auto modifier =
        next == '@' ? modifier_at(text, run_end + 1U) : Modifier{0U, false, 1U, 0U};
    if (!modifier.has_value())
    {
        return std::unexpected(modifier.error());
    }
    out += padded(number_of(unrolling.rounds, modifier.value()), run_end - run_begin);
    return run_end + (next == '@' ? 1U + std::get<3>(modifier.value()) : 0U);
}

// 番号の印 `$` を置いた文字（`$@-` `$$@3` の修飾も）。逃がし `\x`（`\$`）は番号にせず `\x` のまま
// 写す（外すのは名前なら numbered_copy、値なら書く段）。
[[nodiscard]] Text numbered(std::string_view text, EmmetUnrolling &unrolling)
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
        const auto next = number_run(text, run_begin, unrolling, out);
        if (!next.has_value())
        {
            return std::unexpected(next.error());
        }
        at = next.value();
    }
    return out;
}

[[nodiscard]] std::expected<std::optional<std::string>, EmmetFailure>
numbered_value(const std::optional<std::string> &value, EmmetUnrolling &unrolling)
{
    if (!value.has_value())
    {
        return std::nullopt;
    }
    return numbered(value.value(), unrolling)
        .transform([](std::string text) { return std::optional{std::move(text)}; });
}

// 属性の名前（逃がしを外す）と値（逃がしを残す）に番号を置いた物。
[[nodiscard]] std::expected<EmmetAttribute, EmmetFailure>
numbered_attribute(const EmmetAttribute &attribute, EmmetUnrolling &unrolling)
{
    auto name = numbered(attribute.name, unrolling);
    auto value = numbered_value(attribute.value, unrolling);
    if (!name.has_value() || !value.has_value())
    {
        return std::unexpected(name.has_value() ? value.error() : name.error());
    }
    EmmetAttribute copy = attribute;
    copy.name = emmet_unescaped(name.value());
    copy.value = std::move(value).value();
    // 名前の頭の `!` と終わりの `.` は印で、出力の名前には残らない（上流の convertAttribute）。
    copy.implied = copy.name.starts_with('!');
    copy.boolean = copy.name.ends_with('.');
    copy.name.erase(0, copy.implied ? 1U : 0U);
    copy.name.resize(copy.name.size() - (copy.boolean && !copy.name.empty() ? 1U : 0U));
    return copy;
}

// 子と属性を除いた節の写しに番号を置いた物。要素の名前はここで逃がしを外す（別名の表を引くのも
// 書くのも外した名前）。値と文字は書く段まで逃がしを残す（`\${` を跳び先にしない）。
[[nodiscard]] std::expected<EmmetNode, EmmetFailure> numbered_copy(const EmmetNode &node,
                                                                   EmmetUnrolling &unrolling)
{
    EmmetNode copy;
    auto name = numbered(node.name, unrolling);
    auto text = numbered_value(node.text, unrolling);
    if (!name.has_value() || !text.has_value())
    {
        return std::unexpected(name.has_value() ? text.error() : name.error());
    }
    copy.name = emmet_unescaped(name.value());
    copy.text = std::move(text).value();
    copy.self_closing = node.self_closing;
    copy.group = node.group;
    return copy;
}

// 属性に番号を置いて写す。上流と同じく子を広げた後に呼ぶ（親の属性の `$#` は、子の暗黙の回数が包む
// 文字を置いた後に数える・`a[title=$#]>b*`）。
[[nodiscard]] Step numbered_attributes(const EmmetNode &node, EmmetUnrolling &unrolling,
                                       EmmetNode &copy)
{
    for (const EmmetAttribute &attribute : node.attributes)
    {
        auto numbered_one = numbered_attribute(attribute, unrolling);
        if (!numbered_one.has_value())
        {
            return std::unexpected(numbered_one.error());
        }
        copy.attributes.push_back(std::move(numbered_one).value());
    }
    return {};
}

// 子を隣へ上げる節か（文字だけで跳び先の無い節・`{a}>p`・上流の convertElement）。
[[nodiscard]] bool lifts_children(const EmmetNode &node)
{
    return node.name.empty() && node.attributes.empty() && node.text.has_value() &&
           !emmet_first_field(node.text.value()).has_value();
}

// 広げた節を並びに置く。組は子を親の並びへ開き、跳び先の無い文字だけの節は子を後ろに並べる。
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
    Nodes lifted = lifts_children(node) ? std::exchange(node.children, {}) : Nodes{};
    out.push_back(std::move(node));
    std::ranges::move(lifted, std::back_inserter(out));
    return {};
}

[[nodiscard]] Unrolled unrolled_children(const Nodes &nodes, EmmetUnrolling &unrolling);

// 1 回ぶんの写し（番号を置いた節と、広げた子）を並びに置く。
[[nodiscard]] Step unrolled_round(const EmmetNode &node, EmmetUnrolling &unrolling, Nodes &out)
{
    auto copy = numbered_copy(node, unrolling);
    if (!copy.has_value())
    {
        return std::unexpected(copy.error());
    }
    auto children = unrolled_children(node.children, unrolling);
    if (!children.has_value())
    {
        return std::unexpected(children.error());
    }
    copy.value().children = std::move(children).value();
    const auto attributes = numbered_attributes(node, unrolling, copy.value());
    if (!attributes.has_value())
    {
        return attributes;
    }
    return placed_into(std::move(copy).value(), out, unrolling.count);
}

// 最後の子を辿った一番深い節（書いた要素の子を入れる所・`!>p` の `p` は `body` の中・包む文字を置く
// 所）。
[[nodiscard]] EmmetNode &deepest_of(EmmetNode &node) noexcept
{
    EmmetNode *deepest = &node;
    while (!deepest->children.empty())
    {
        deepest = &deepest->children.back();
    }
    return *deepest;
}

// 包む文字を節の文字の終わりに足す（上流の insertText）。position は wrapped_text と同じ。
[[nodiscard]] Text inserted_text(EmmetNode &node, EmmetUnrolling &unrolling,
                                 std::optional<std::size_t> position)
{
    auto text = wrapped_text(unrolling, position);
    if (text.has_value())
    {
        node.text = node.text.value_or("") + text.value();
    }
    return text;
}

// 1 回ぶんを広げた後、暗黙の回数で `$#` がまだ無ければ、その回の行を一番深い節に置く。
[[nodiscard]] Step implicit_text(Nodes &out, std::size_t before, EmmetUnrolling &unrolling)
{
    const auto [round, count, implicit] = unrolling.rounds.back();
    if (!implicit || unrolling.lines.empty() || unrolling.inserted || out.size() == before)
    {
        return {};
    }
    return inserted_text(deepest_of(out.back()), unrolling, round).transform([](const auto &) {});
}

// 回数を広げる。回数 `*` を書いた節は自分の番号（0 から・回数の数と組で積む）、書いていない節は
// 最も近い回数を書いた祖先の番号を使う（上流の state.repeaters）。包むときの暗黙の回数 `*` は空白で
// ない行の数だけ回し、終わったら次の暗黙の回数には置かない（上流の state.inserted）。
[[nodiscard]] Step unrolled_into(const EmmetNode &node, EmmetUnrolling &unrolling, Nodes &out)
{
    if (!node.counted)
    {
        return unrolled_round(node, unrolling, out);
    }
    const bool by_lines = node.implicit && !unrolling.lines.empty();
    const std::size_t repeat = by_lines ? unrolling.filled.size() : node.repeat;
    for (std::size_t round = 0; round < repeat; ++round)
    {
        const std::size_t before = out.size();
        unrolling.rounds.emplace_back(round, repeat, node.implicit);
        const auto step = unrolled_round(node, unrolling, out)
                              .and_then([&out, before, &unrolling]
                                        { return implicit_text(out, before, unrolling); });
        unrolling.rounds.pop_back();
        if (!step.has_value())
        {
            return step;
        }
    }
    unrolling.inserted = unrolling.inserted || node.implicit;
    return {};
}

Unrolled unrolled_children(const Nodes &nodes, EmmetUnrolling &unrolling)
{
    Nodes out;
    for (const EmmetNode &node : nodes)
    {
        const auto step = unrolled_into(node, unrolling, out);
        if (!step.has_value())
        {
            return std::unexpected(step.error());
        }
    }
    return out;
}

[[nodiscard]] Unrolled resolved_nodes(Nodes nodes, SnippetStack &stack);

// 別名が広がる節の並び。
[[nodiscard]] Unrolled snippet_nodes(std::string_view abbreviation, SnippetStack &stack)
{
    EmmetUnrolling unrolling{};
    auto unrolled = emmet_parsed(abbreviation, EmmetSyntax::html)
                        .and_then([&unrolling](const EmmetNode &parsed)
                                  { return unrolled_children(parsed.children, unrolling); });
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

// 後に書いた同じ名前の属性を最初の物に足す。class は空白でつなぎ、ほかは後の値で置き換える。印
// （multiple）は最初の物のまま、式（expression）は class なら最初の物のまま、ほかはどちらかが式なら
// 式（上流の mergeAttributes と mergeDeclarations）。
void merge_attribute(EmmetAttribute &kept, const EmmetAttribute &next)
{
    if (next.name == "class")
    {
        kept.value = joined_classes(kept.value, next.value);
        return;
    }
    kept.value = next.value;
    kept.quoted = kept.expression ? kept.quoted : next.quoted;
    kept.expression = kept.expression || next.expression;
    kept.boolean = kept.boolean || next.boolean;
    kept.implied = kept.implied || next.implied;
}

// 同じ名前の属性を最初の位置に 1 つにまとめる。名前の無い属性はまとめない。
void merge_attributes(std::vector<EmmetAttribute> &attributes)
{
    std::vector<EmmetAttribute> merged;
    for (EmmetAttribute &attribute : attributes)
    {
        auto found = std::ranges::find(merged, attribute.name, &EmmetAttribute::name);
        if (found == merged.end() || attribute.name.empty())
        {
            merged.push_back(std::move(attribute));
            continue;
        }
        merge_attribute(*found, attribute);
    }
    attributes = std::move(merged);
}

// 値の無い属性か、仮の値の無い跳び先だけの値か（上流の isEmptyAttribute）。
[[nodiscard]] bool empty_attribute(const EmmetAttribute &attribute)
{
    const std::string_view value =
        attribute.value.has_value() ? std::string_view{attribute.value.value()} : "${0}";
    const auto field = emmet_first_field(value);
    return field.has_value() && std::get<0>(field.value()) == 0 &&
           std::get<2>(field.value()) + 1 == value.size() && !value.contains(':');
}

void drop_empty_attribute(EmmetNode &node, std::string_view name)
{
    std::erase_if(node.attributes, [name](const EmmetAttribute &attribute)
                  { return attribute.name == name && empty_attribute(attribute); });
}

// 中の最初の入力欄（書いた順）。
[[nodiscard]] EmmetNode *first_input(EmmetNode &node) noexcept
{
    for (EmmetNode &child : node.children)
    {
        EmmetNode *found =
            child.name == "input" || child.name == "textarea" ? &child : first_input(child);
        if (found != nullptr)
        {
            return found;
        }
    }
    return nullptr;
}

// 入力欄を包む `label` は、空の `for` と入力欄の空の `id` を落とす（上流の label）。
void pair_label(EmmetNode &node)
{
    EmmetNode *input = node.name == "label" ? first_input(node) : nullptr;
    if (input != nullptr)
    {
        drop_empty_attribute(node, "for");
        drop_empty_attribute(*input, "id");
    }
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
        pair_label(node);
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

// `a` の href（上流の insertHref・markup.href）。href の無い `a` と値の無い `[href]` に置く。URL
// でも メールでもない文字なら空の値（跳び先にはならない）。
void place_href(EmmetNode &node, std::string_view escaped)
{
    std::string text = emmet_unescaped(escaped);
    std::string href = emmet_href(text);
    // 前に足した字（`http://` `mailto:`）に逃がす字は無いので、包んだ字の側だけ逃がした形で置く。
    std::string value = href.empty()
                            ? std::string{}
                            : href.substr(0, href.size() - text.size()) + std::string(escaped);
    const auto found = std::ranges::find(node.attributes, "href", &EmmetAttribute::name);
    if (found == node.attributes.end())
    {
        node.attributes.push_back(EmmetAttribute{"href", std::move(value), false, false, true});
    }
    else if (!found->value.has_value())
    {
        found->value = std::move(value);
    }
}

// 広げた後、包む文字をまだ 1 度も置いていなければ、最後の一番深い節に全部の行を置く。置く節が無い
// （空白だけの行を `li*` で包んだ）なら読めない。
[[nodiscard]] Unrolled with_wrapped_text(Nodes nodes, EmmetUnrolling &unrolling)
{
    if (unrolling.lines.empty() || (unrolling.used && !nodes.empty()))
    {
        return nodes;
    }
    if (nodes.empty())
    {
        return std::unexpected(EmmetFailure::unreadable);
    }
    EmmetNode &deepest = deepest_of(nodes.back());
    const auto text = inserted_text(deepest, unrolling, std::nullopt);
    if (!text.has_value())
    {
        return std::unexpected(text.error());
    }
    if (deepest.name == "a")
    {
        place_href(deepest, text.value());
    }
    return nodes;
}
} // namespace

std::expected<EmmetNode, EmmetFailure> emmet_resolved(const EmmetNode &root,
                                                      std::span<const std::string> wrapped)
{
    EmmetUnrolling unrolling{};
    unrolling.lines = wrapped;
    std::ranges::copy_if(wrapped, std::back_inserter(unrolling.filled),
                         [](const std::string &line) { return !emmet_blank_line(line); });
    auto unrolled = unrolled_children(root.children, unrolling)
                        .and_then([&unrolling](Nodes nodes)
                                  { return with_wrapped_text(std::move(nodes), unrolling); });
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
