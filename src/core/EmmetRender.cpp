#include "EmmetRender.hpp"

#include "EmmetAttribute.hpp"
#include "EmmetEscape.hpp"
#include "EmmetOutput.hpp"
#include "EmmetSyntax.hpp"
#include "EmmetTags.hpp"
#include "LspSnippet.hpp"
#include "LspSnippetStop.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
using Siblings = std::span<const EmmetNode>;
// 跳び先の印（`${N}` `${N:仮の値}`）の番号と、閉じる `}` の位置。
using FieldMark = std::pair<std::size_t, std::size_t>;

// 跳び先の番号の桁の上限（それより長い列は印として読まず、文字のまま書く）。
constexpr std::size_t field_digit_limit = 6;

// 名前も属性も無い節（文字だけの節・上流の isSnippet）。
[[nodiscard]] bool is_snippet(const EmmetNode *node) noexcept
{
    return node != nullptr && node->name.empty() && node->attributes.empty();
}

// 行内の節（行内の要素か、属性の無い文字だけの節・上流の isInline）。
[[nodiscard]] bool is_inline(const EmmetNode &node) noexcept
{
    return node.name.empty() ? node.text.has_value() && node.attributes.empty()
                             : emmet_inline_element(node.name);
}

[[nodiscard]] const EmmetNode *sibling_at(Siblings items, std::size_t index, std::ptrdiff_t step)
{
    const auto at = static_cast<std::ptrdiff_t>(index) + step;
    return at >= 0 && std::cmp_less(at, items.size()) ? &items[static_cast<std::size_t>(at)]
                                                      : nullptr;
}

[[nodiscard]] bool has_newline(std::string_view text) noexcept
{
    return text.find_first_of("\r\n") != std::string_view::npos;
}

[[nodiscard]] bool has_field(std::string_view text);

// 文字だけの節を行に分けるか（隣も文字だけの節・改行を含む・跳び先の印と子を持つ）。
[[nodiscard]] bool snippet_breaks(const EmmetNode &node, Siblings items, std::size_t index)
{
    const std::string_view text = node.text.has_value() ? node.text.value() : std::string_view{};
    return is_snippet(sibling_at(items, index, -1)) || is_snippet(sibling_at(items, index, 1)) ||
           has_newline(text) || (has_field(text) && !node.children.empty());
}

// 前後に続く行内の節の数（自分を含む）。比べるのは inline_break_count 以上かだけなので、そこで数え
// るのを打ち切る（`span*10000` の各節が並びの全部を歩かない）。複数行を包むときは VS Code の
// wrapWithAbbreviation と同じく 1（行内の節もいつも行を分ける・#2473）。
constexpr std::size_t inline_break_count = 3;

[[nodiscard]] std::size_t inline_limit(const EmmetRequest &request) noexcept
{
    return request.wrapped.size() > 1 ? 1U : inline_break_count;
}

[[nodiscard]] std::size_t adjacent_inline(Siblings items, std::size_t index,
                                          std::size_t limit) noexcept
{
    std::size_t count = 1;
    for (std::size_t before = index; count < limit && before > 0 && is_inline(items[before - 1]);
         --before)
    {
        ++count;
    }
    for (std::size_t after = index + 1;
         count < limit && after < items.size() && is_inline(items[after]); ++after)
    {
        ++count;
    }
    return count;
}

[[nodiscard]] bool should_format(Siblings items, std::size_t index, const EmmetNode *parent,
                                 std::size_t limit);

// 行内の節を行に分けるか（上流の shouldFormat の行内の枝）。並びの最初なら塊の要素が並びにある
// とき、ほかは直前が塊の要素のとき。行内の節が 3
// つ以上続くとき（output.inlineBreak・limit）。子に行を
// 分ける節があるとき（上流と同じく子も同じ親の下として問う）。
[[nodiscard]] bool inline_breaks(Siblings items, std::size_t index, const EmmetNode *parent,
                                 std::size_t limit)
{
    const bool after_block = index == 0 ? !std::ranges::all_of(items, [](const EmmetNode &item)
                                                               { return is_inline(item); })
                                        : !is_inline(items[index - 1]);
    if (after_block || adjacent_inline(items, index, limit) >= limit)
    {
        return true;
    }
    const Siblings children{items[index].children};
    for (std::size_t child = 0; child < children.size(); ++child)
    {
        if (should_format(children, child, parent, limit))
        {
            return true;
        }
    }
    return false;
}

// 節の前で行を分けるか（上流の shouldFormat）。最初の一番上の節と、文字だけの節のただ 1 つの子は
// 分けない。塊の要素は分ける。
bool should_format(Siblings items, std::size_t index, const EmmetNode *parent, std::size_t limit)
{
    const EmmetNode &node = items[index];
    if (index == 0 && parent == nullptr)
    {
        return false;
    }
    if (is_snippet(parent) && items.size() == 1)
    {
        return false;
    }
    if (is_snippet(&node) && snippet_breaks(node, items, index))
    {
        return true;
    }
    return !is_inline(node) || inline_breaks(items, index, parent, limit);
}

// 親の下の字下げの段（一番上・文字だけの節の子・`html` の子は字下げしない・output.formatSkip）。
[[nodiscard]] std::ptrdiff_t indent_step(const EmmetNode *parent) noexcept
{
    return parent == nullptr || is_snippet(parent) || parent->name == "html" ? 0 : 1;
}

void newline(EmmetOutput &out, std::ptrdiff_t level)
{
    out.text += out.request.newline;
    out.text += out.request.base_indent;
    for (std::ptrdiff_t step = 0; step < level; ++step)
    {
        out.text += out.request.indent;
    }
}

[[nodiscard]] constexpr bool is_digit(char letter) noexcept
{
    return letter >= '0' && letter <= '9';
}

// at からの 1 字の長さ（逃がし `\x` は 2 字）。
[[nodiscard]] std::size_t letter_size(std::string_view text, std::size_t at) noexcept
{
    return text[at] == '\\' && at + 1 < text.size() ? 2U : 1U;
}

// from から数えて、入れ子の `{ }` を数えた閉じる `}` の位置。逃がした `\{` `\}` は数えない。
[[nodiscard]] std::size_t closing_brace(std::string_view text, std::size_t from) noexcept
{
    std::size_t depth = 1;
    for (std::size_t at = from; at < text.size(); at += letter_size(text, at))
    {
        depth += text[at] == '{' ? 1U : 0U;
        depth -= text[at] == '}' ? 1U : 0U;
        if (depth == 0)
        {
            return at;
        }
    }
    return std::string_view::npos;
}

// mark（`$` の位置）からの跳び先の印（`${N}` `${N:仮の値}`）。印でなければ値なし。
[[nodiscard]] std::optional<FieldMark> field_at(std::string_view text, std::size_t mark)
{
    if (mark + 1 >= text.size() || text[mark + 1] != '{')
    {
        return std::nullopt;
    }
    std::size_t at = mark + 2;
    std::size_t index = 0;
    while (at < text.size() && is_digit(text[at]) && at - mark - 2 < field_digit_limit)
    {
        index = index * 10U + static_cast<std::size_t>(text[at] - '0');
        ++at;
    }
    if (at == mark + 2 || at >= text.size() || (text[at] != '}' && text[at] != ':'))
    {
        return std::nullopt;
    }
    const std::size_t close = text[at] == '}' ? at : closing_brace(text, at + 1);
    if (close == std::string_view::npos)
    {
        return std::nullopt;
    }
    return FieldMark{index, close};
}

// 逃がしていない跳び先の印を含むか。
bool has_field(std::string_view text)
{
    for (std::size_t at = text.find_first_of("\\$"); at != std::string_view::npos;
         at = text.find_first_of("\\$", at + letter_size(text, at)))
    {
        if (text[at] == '$' && field_at(text, at).has_value())
        {
            return true;
        }
    }
    return false;
}

// 書いた跳び先を列に足す（ADR 0201 の 2026-12-17 の追補）。同じ番号は最初の 1 つだけ。上限
// lsp_snippet_stop_limit を越える数になったら、列を空にして足すのをやめる。
void note_stop(EmmetOutput &out, std::size_t index, std::size_t begin)
{
    if (out.stops_overflowed ||
        std::ranges::find_if(out.stops, [index](const LspSnippetStop &stop)
                             { return stop.number == index; }) != out.stops.end())
    {
        return;
    }
    if (index > std::numeric_limits<std::uint32_t>::max() ||
        out.stops.size() >= lsp_snippet_stop_limit)
    {
        out.stops_overflowed = true;
        out.stops.clear();
        return;
    }
    out.stops.push_back(LspSnippetStop{static_cast<std::uint32_t>(index), begin, out.text.size(),
                                       out.stops.size()});
}

// 跳び先を 1 つ書く。仮の値（`:` の後）を書き、番号が今までより小さければ跳び先に残す。
void write_field(EmmetOutput &out, std::string_view text, std::size_t mark, const FieldMark &field)
{
    const std::size_t colon = text.find(':', mark);
    const std::size_t begin = out.text.size();
    if (colon != std::string_view::npos && colon < field.second)
    {
        out.text.append(emmet_unescaped(text.substr(colon + 1, field.second - colon - 1)));
    }
    const std::size_t index = out.field + field.first;
    if (index < out.jump_index)
    {
        out.jump_index = index;
        out.jump_begin = begin;
        out.jump_end = out.text.size();
    }
    note_stop(out, index, begin);
}

// mark の印でない 1 字（逃がし `\x` の `x`・印でない `$`）を書き、次に読む位置を返す。列の終わりの
// `\` は捨てる。
[[nodiscard]] std::size_t plain_letter_written(EmmetOutput &out, std::string_view text,
                                               std::size_t mark)
{
    const std::size_t letter = text[mark] == '\\' ? mark + 1 : mark;
    out.text.append(text.substr(letter, letter < text.size() ? 1U : 0U));
    return letter + 1;
}

// 印の無い字の並びと、要素と属性の名前を書く。包んだ本文の改行（#2473）は文書の改行と今の字下げにする（上流の
// pushString）。本文が emmet_output_limit を越えたら残りを書かない。
void write_lines(EmmetOutput &out, std::string_view text)
{
    std::size_t at = 0;
    for (std::size_t end = text.find('\n'); end != std::string_view::npos;
         end = text.find('\n', at))
    {
        out.text.append(text.substr(at, end - at));
        newline(out, out.level);
        at = end + 1;
        if (out.text.size() > emmet_output_limit)
        {
            return;
        }
    }
    out.text.append(text.substr(at));
}

// 値（属性の値・文字）を書く。跳び先の印は仮の値にし、番号は今の起点に足す。書いた後は起点を
// 一番大きな番号の次へ進める（上流の pushTokens）。逃がし `\x` は `x` の字（`\${` は印にしない）。
void write_value(EmmetOutput &out, std::string_view text)
{
    std::optional<std::size_t> largest;
    std::size_t at = 0;
    while (at < text.size())
    {
        const std::size_t mark = text.find_first_of("\\$", at);
        write_lines(out, text.substr(at, mark - at));
        if (mark == std::string_view::npos)
        {
            break;
        }
        const auto field = text[mark] == '$' ? field_at(text, mark) : std::nullopt;
        if (!field.has_value())
        {
            at = plain_letter_written(out, text, mark);
            continue;
        }
        write_field(out, text, mark, field.value());
        largest = std::max(largest.value_or(0), field.value().first);
        at = field.value().second + 1;
    }
    out.field += largest.transform([](std::size_t index) { return index + 1; }).value_or(0);
}

// JavaScript の予約語（上流の reservedKeywords・`styles.for` と書かず `styles['for']` にする）。
constexpr std::array<std::string_view, 27> reserved_keywords{
    "for",    "while",    "of",    "async",  "await",  "const",  "let",        "var",  "continue",
    "break",  "debugger", "do",    "export", "import", "in",     "instanceof", "new",  "return",
    "switch", "this",     "throw", "try",    "catch",  "typeof", "void",       "with", "yield"};

[[nodiscard]] constexpr bool is_key_start(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || letter == '_' ||
           letter == '$';
}

// `styles.name` と書ける名前か（上流の isPropKey: 予約語でなく `/^[a-zA-Z_$][\w_$]*$/`）。
[[nodiscard]] bool is_property_key(std::string_view name) noexcept
{
    return !name.empty() && is_key_start(name.front()) &&
           std::ranges::all_of(name, [](char letter)
                               { return is_key_start(letter) || is_digit(letter); }) &&
           !std::ranges::contains(reserved_keywords, name);
}

// jsx の属性の名前（上流の syntax `jsx` の markup.attributes: `class` → `className`・続けた印の
// `class` → `styleName`・`for` → `htmlFor`）。
[[nodiscard]] std::string_view jsx_name(const EmmetAttribute &attribute) noexcept
{
    if (attribute.name == "class")
    {
        return attribute.multiple ? "styleName" : "className";
    }
    return attribute.name == "for" ? std::string_view{"htmlFor"} : attribute.name;
}

// jsx の続けた印の class の値（上流の markup.valuePrefix `class*` → `styles`）。跳び先を含まない
// 値だけを `styles.a` か `styles['a b']` にする。
[[nodiscard]] std::optional<std::string> styled_value(const EmmetAttribute &attribute)
{
    if (!attribute.multiple || attribute.name != "class" || !attribute.value.has_value() ||
        attribute.value.value().empty() || has_field(attribute.value.value()))
    {
        return std::nullopt;
    }
    const std::string &value = attribute.value.value();
    return is_property_key(value) ? "styles." + value : "styles['" + value + "']";
}

// 属性を書く。値の無い真偽の属性は名前を値にし、ほかの値の無い属性は跳び先にする。式の値（と jsx の
// 続けた印）は引用符の代わりに `{ }` で囲む（上流の attrQuote と jsx.enabled）。
void write_attribute(EmmetOutput &out, const EmmetAttribute &attribute)
{
    const bool jsx = out.request.syntax == EmmetSyntax::jsx;
    const bool braced = attribute.expression || (jsx && attribute.multiple);
    const std::optional<std::string> styled = jsx ? styled_value(attribute) : std::nullopt;
    out.text += ' ';
    write_lines(out, jsx ? jsx_name(attribute) : std::string_view{attribute.name});
    out.text += braced ? "={" : "=\"";
    const std::string_view empty =
        emmet_boolean_attribute(attribute.name) ? std::string_view{attribute.name} : "${0}";
    const std::string_view value =
        attribute.value.has_value() ? std::string_view{attribute.value.value()} : empty;
    write_value(out, styled.has_value() ? std::string_view{styled.value()} : value);
    out.text += braced ? '}' : '"';
}

// 空要素の閉じ方（上流の selfClose: html は `>`・xml は `/>`・jsx は VS Code が渡す xhtml の `
// />`）。
[[nodiscard]] std::string_view self_closing_end(EmmetSyntax syntax) noexcept
{
    switch (syntax)
    {
    case EmmetSyntax::html:
        return ">";
    case EmmetSyntax::xml:
        return "/>";
    case EmmetSyntax::jsx:
        return " />";
    }
    std::unreachable();
}

// タグの名前の字（上流の htmlTagRegex の `[\w\-:]`）。
[[nodiscard]] constexpr bool is_tag_letter(char letter) noexcept
{
    return (is_key_start(letter) && letter != '$') || is_digit(letter) || letter == '-' ||
           letter == ':';
}

[[nodiscard]] constexpr char lowered(char letter) noexcept
{
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

// 要素の文字が塊の要素のタグで始まるか（`{<p>…}`・上流の startsWithBlockTag の htmlTagRegex
// `/^<([\w\-:]+)[\s>]/`・名前は小文字にして比べる）。注釈 `<!--` と閉じるタグ `</p>` は当たらない。
[[nodiscard]] bool starts_with_block_tag(std::string_view text) noexcept
{
    if (!text.starts_with('<'))
    {
        return false;
    }
    const std::size_t end = text.find_first_of(" \t\r\n>", 1);
    if (end == std::string_view::npos || end == 1)
    {
        return false;
    }
    std::string name(text.substr(1, end - 1));
    std::ranges::transform(name, name.begin(), lowered);
    return std::ranges::all_of(name, is_tag_letter) && !emmet_inline_element(name);
}

// 改行を挟んで 1 段深く書く（inner が真のとき）。
template <typename Write> void write_inner(EmmetOutput &out, bool inner, Write write)
{
    if (inner)
    {
        newline(out, ++out.level);
    }
    write();
    if (inner)
    {
        newline(out, --out.level);
    }
}

void render_node(EmmetOutput &out, Siblings items, std::size_t index, const EmmetNode *parent);

void write_children(EmmetOutput &out, const EmmetNode &node)
{
    const Siblings children{node.children};
    for (std::size_t child = 0; child < children.size(); ++child)
    {
        render_node(out, children, child, &node);
    }
}

void write_contents(EmmetOutput &out, const EmmetNode &node)
{
    if (node.text.has_value())
    {
        const std::string_view text = node.text.value();
        write_inner(out, has_newline(text) || starts_with_block_tag(text),
                    [&out, text] { write_value(out, text); });
    }
    write_children(out, node);
    if (!node.text.has_value() && node.children.empty())
    {
        // 空の要素の中は跳び先。`body` だけは中に空の行を置く（output.formatForce）。
        write_inner(out, node.name == "body", [&out] { write_value(out, "${0}"); });
    }
}

void write_element(EmmetOutput &out, const EmmetNode &node)
{
    out.text += '<';
    write_lines(out, node.name);
    for (const EmmetAttribute &attribute : node.attributes)
    {
        write_attribute(out, attribute);
    }
    if (node.self_closing && node.children.empty() && !node.text.has_value())
    {
        out.text += self_closing_end(out.request.syntax);
        return;
    }
    out.text += '>';
    write_contents(out, node);
    out.text += "</";
    write_lines(out, node.name);
    out.text += '>';
}

// 1 つの節を書く（上流の element）。行を分ける節は前で改行し、並びの最後なら親の閉じるタグの前でも
// 改行する。出力が emmet_output_limit を越えたら、残りの節は書かない（越えた分は節 1 つの大きさま
// で）。
void render_node(EmmetOutput &out, Siblings items, std::size_t index, const EmmetNode *parent)
{
    if (out.text.size() > emmet_output_limit)
    {
        return;
    }
    const EmmetNode &node = items[index];
    const bool format = should_format(items, index, parent, inline_limit(out.request));
    const std::ptrdiff_t step = indent_step(parent);
    out.level += step;
    if (format)
    {
        newline(out, out.level);
    }
    if (node.name.empty())
    {
        write_value(out, node.text.has_value() ? node.text.value() : std::string_view{});
        write_children(out, node);
    }
    else
    {
        write_element(out, node);
    }
    if (format && parent != nullptr && index + 1 == items.size())
    {
        newline(out, out.level - (is_snippet(parent) ? 0 : 1));
    }
    out.level -= step;
}
// emmet_output_floor の頭打ち。足す 2 つがどちらもこれ以下なので和は溢れない。
constexpr std::size_t floor_cap = emmet_output_limit + 1U;

// 書く段が必ず 1 字ずつ書く字か（write_value で消えたり変わったりし得る字を除く）。
[[nodiscard]] constexpr bool always_written(char letter) noexcept
{
    constexpr std::string_view changed = "\\${}:#@^-";
    return !is_digit(letter) && changed.find(letter) == std::string_view::npos;
}

[[nodiscard]] std::size_t floor_of(const EmmetNode &node) noexcept;

[[nodiscard]] std::size_t floor_of(Siblings nodes) noexcept
{
    std::size_t sum = 0;
    for (const EmmetNode &node : nodes)
    {
        sum = std::min(sum + floor_of(node), floor_cap);
    }
    return sum;
}

// 節 1 つの下限。組の文字は数えない（組を開くと組の文字は残らない）。
std::size_t floor_of(const EmmetNode &node) noexcept
{
    const std::size_t own =
        node.group || !node.text.has_value()
            ? 0U
            : static_cast<std::size_t>(std::ranges::count_if(node.text.value(), always_written));
    const std::size_t once =
        std::min(std::min(own, floor_cap) + floor_of(Siblings{node.children}), floor_cap);
    if (once == 0)
    {
        return 0;
    }
    return node.repeat > floor_cap / once ? floor_cap : std::min(once * node.repeat, floor_cap);
}

// 回る順の跳び先の列（番号の小さい順・最後は番号 0 の最後の場所）。最後の場所は上流の VS Code
// （vscode-emmet-helper の addFinalTabStop）と同じで、最大の番号の跳び先が仮の値を持たなければ
// それを最後の場所にし、持つなら本文の終わりに置く。上限を越えたなら空。
[[nodiscard]] std::vector<LspSnippetStop> cycled_stops(EmmetOutput &out)
{
    if (out.stops_overflowed)
    {
        return {};
    }
    std::vector<LspSnippetStop> stops = std::move(out.stops);
    std::ranges::sort(stops, {}, &LspSnippetStop::number);
    if (!stops.empty() && stops.back().begin == stops.back().end)
    {
        stops.back().number = 0;
    }
    else
    {
        stops.push_back(LspSnippetStop{0, out.text.size(), out.text.size(), stops.size()});
    }
    if (stops.size() > lsp_snippet_stop_limit)
    {
        return {};
    }
    return stops;
}
} // namespace

std::size_t emmet_output_floor(const EmmetNode &parsed) noexcept
{
    return floor_of(parsed);
}

std::expected<EmmetExpansion, EmmetFailure> emmet_rendered(const EmmetNode &root,
                                                           const EmmetRequest &request)
{
    EmmetOutput out{request,
                    std::string{},
                    0,
                    1,
                    std::numeric_limits<std::size_t>::max(),
                    0,
                    0,
                    std::vector<LspSnippetStop>{},
                    false};
    const Siblings items{root.children};
    for (std::size_t index = 0; index < items.size(); ++index)
    {
        render_node(out, items, index, nullptr);
    }
    if (out.text.size() > emmet_output_limit)
    {
        return std::unexpected(EmmetFailure::too_large);
    }
    std::vector<LspSnippetStop> stops = cycled_stops(out);
    if (out.jump_index == std::numeric_limits<std::size_t>::max())
    {
        return EmmetExpansion{out.text, out.text.size(), out.text.size(), std::move(stops)};
    }
    return EmmetExpansion{out.text, out.jump_begin, out.jump_end, std::move(stops)};
}
} // namespace nenenib::core
