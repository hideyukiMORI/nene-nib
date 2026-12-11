#include "LspSnippet.hpp"

#include "LspSnippetReading.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
[[nodiscard]] bool name_character(char value) noexcept
{
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
           (value >= '0' && value <= '9') || value == '_';
}

[[nodiscard]] bool escaped(char value) noexcept
{
    return value == '$' || value == '}' || value == '\\';
}

[[nodiscard]] bool digit(char value) noexcept
{
    return value >= '0' && value <= '9';
}

// from から続く印の名前の終わり（#1825 のレビュー
// R3）。数字で始まればタブストップで数字だけ、英字か
// `_` で始まれば変数で英数字と `_`。どちらでもなければ from。
[[nodiscard]] std::size_t name_end(std::string_view text, std::size_t from) noexcept
{
    if (from >= text.size() || (!digit(text[from]) && !name_character(text[from])))
    {
        return from;
    }
    const bool tab_stop = digit(text[from]);
    while (from < text.size() && (tab_stop ? digit(text[from]) : name_character(text[from])))
    {
        ++from;
    }
    return from;
}

// [from, end) の数字の値（大きすぎれば上限で止める）。
[[nodiscard]] std::uint32_t number_of(std::string_view text, std::size_t from,
                                      std::size_t end) noexcept
{
    constexpr std::uint64_t most = std::numeric_limits<std::uint32_t>::max();
    std::uint64_t value = 0;
    for (; from < end; ++from)
    {
        value = std::min(most, (value * 10U) + static_cast<std::uint64_t>(text[from] - '0'));
    }
    return static_cast<std::uint32_t>(value);
}

// at から最初に現れる needle の位置（無ければ text の大きさ）。
[[nodiscard]] std::size_t found_at(std::string_view text, std::size_t at,
                                   std::string_view needle) noexcept
{
    for (; at + needle.size() <= text.size(); ++at)
    {
        if (text.substr(at, needle.size()) == needle)
        {
            return at;
        }
    }
    return text.size();
}

// 選択 `|a,b|}` の `|` の次の at から、最初の選択肢を out に足して `|}` の次を返す。閉じていな
// ければ 0（印は残す）。
[[nodiscard]] std::size_t first_choice(std::string_view text, std::size_t at, std::string &out)
{
    const std::size_t close = found_at(text, at, "|}");
    if (close == text.size())
    {
        return 0;
    }
    std::size_t end = at;
    while (end < close && text[end] != ',')
    {
        ++end;
    }
    out.append(text.substr(at, end - at));
    return close + 2U;
}

// 変換の中の 1 文字 character（slashes は読んだ `/` の数・depth は fmt の中の `{` の深さ）。閉じる
// `}` なら真。
[[nodiscard]] bool transform_closes(char character, std::size_t &slashes,
                                    std::size_t &depth) noexcept
{
    if (slashes == 3U)
    {
        return character == '}';
    }
    if (slashes == 2U && character == '{')
    {
        ++depth;
    }
    else if (slashes == 2U && character == '}' && depth > 0)
    {
        --depth;
    }
    else if (character == '/' && depth == 0)
    {
        ++slashes;
    }
    return false;
}

// 変換 `/re/fmt/opts}` の最初の `/` の位置 at から、閉じる `}` の次を返す（閉じていなければ 0）。
// fmt の中の `${1:/upcase}` の `{ }` と `/` は数えない。`\` は次の 1 文字を飛ばす。
[[nodiscard]] std::size_t transform_end(std::string_view text, std::size_t at) noexcept
{
    std::size_t slashes = 1;
    std::size_t depth = 0;
    for (std::size_t index = at + 1U; index < text.size(); ++index)
    {
        if (text[index] == '\\')
        {
            ++index;
            continue;
        }
        if (transform_closes(text[index], slashes, depth))
        {
            return index + 1U;
        }
    }
    return 0;
}

// 番号 number の場所を begin から今の平文の終わりまでに置き、印の順を 1 つ進める。
void record(LspSnippetReading &reading, std::uint32_t number, std::size_t begin)
{
    reading.out.stops.push_back(
        LspSnippetStop{number, begin, reading.out.text.size(), reading.order});
    ++reading.order;
}

// `${N|a,b|}` の選択（end は名前の後ろの `|`）。
[[nodiscard]] std::size_t chosen(std::string_view text, std::size_t end,
                                 std::optional<std::uint32_t> number, LspSnippetReading &reading)
{
    const std::size_t begin = reading.out.text.size();
    const std::size_t next = first_choice(text, end + 1U, reading.out.text);
    if (next != 0 && number.has_value())
    {
        record(reading, number.value(), begin);
    }
    return next;
}

// 変数の値を平文に足す 1 か所。足すと lsp_snippet_text_limit を越えるなら足さずに印を立てる
// （#2264 の 2 回目のレビュー M2）。
void append_value(LspSnippetReading &reading, std::string_view value)
{
    if (value.size() >
        lsp_snippet_text_limit - std::min(lsp_snippet_text_limit, reading.out.text.size()))
    {
        reading.overflowed = true;
        return;
    }
    reading.out.text.append(value);
}

// 変数 name の値（ADR 0205 の決定 6）。表に無い変数と値が空の変数は値なし。
[[nodiscard]] std::optional<std::string_view> variable_value(const LspSnippetReading &reading,
                                                             std::string_view name) noexcept
{
    const auto found = std::ranges::find(reading.variables, name, &SnippetVariable::name);
    if (found == reading.variables.end() || found->value.empty())
    {
        return std::nullopt;
    }
    return std::string_view{found->value};
}

// `${N:` / `${NAME:` を開く（end は名前の後ろの `:`・value は値のある変数の値）。
[[nodiscard]] std::size_t opened(std::size_t end, std::optional<std::uint32_t> number,
                                 std::optional<std::string_view> value, LspSnippetReading &reading)
{
    reading.opens.emplace_back(number, reading.out.text.size(), reading.order, value);
    ++reading.order;
    reading.deepest = std::max(reading.deepest, reading.opens.size());
    return end + 1U;
}

// `${` の後ろ at（名前の始まり）からの印 1 つ。読んだ後の位置を返し、印でなければ 0。
[[nodiscard]] std::size_t braced(std::string_view text, std::size_t at, LspSnippetReading &reading)
{
    const std::size_t end = name_end(text, at);
    if (end == at || end == text.size())
    {
        return 0;
    }
    const std::optional<std::uint32_t> number =
        digit(text[at]) ? std::optional{number_of(text, at, end)} : std::nullopt;
    const std::optional<std::string_view> value =
        number.has_value() ? std::nullopt : variable_value(reading, text.substr(at, end - at));
    switch (text[end])
    {
    case ':':
        return opened(end, number, value, reading);
    case '}':
        if (number.has_value())
        {
            record(reading, number.value(), reading.out.text.size());
        }
        append_value(reading, value.value_or(std::string_view{}));
        return end + 1U;
    case '|':
        return chosen(text, end, number, reading);
    case '/':
        return transform_end(text, end);
    default:
        return 0;
    }
}

// `$` の印（at は `$` の位置で、後ろに 1 文字ある）。読んだ後の位置を返し、印でなければ at + 1
// 以下。
[[nodiscard]] std::size_t dollar_mark(std::string_view text, std::size_t at,
                                      LspSnippetReading &reading)
{
    if (text[at + 1U] == '{')
    {
        return braced(text, at + 2U, reading);
    }
    const std::size_t end = name_end(text, at + 1U);
    if (end > at + 1U && digit(text[at + 1U]))
    {
        record(reading, number_of(text, at + 1U, end), reading.out.text.size());
    }
    else if (end > at + 1U)
    {
        append_value(reading,
                     variable_value(reading, text.substr(at + 1U, end - at - 1U)).value_or(""));
    }
    return end;
}

// 値のある変数の既定の字（begin から後ろ）とその中の場所（order より後に開いた物）を捨てて値を
// 入れる（ADR 0205 の決定 6）。
void replaced_default(LspSnippetReading &reading, std::size_t begin, std::size_t order,
                      std::string_view value)
{
    reading.out.text.resize(begin);
    std::vector<LspSnippetStop> kept;
    for (const LspSnippetStop &stop : reading.out.stops)
    {
        if (stop.order < order)
        {
            kept.push_back(stop);
        }
    }
    reading.out.stops = std::move(kept);
    append_value(reading, value);
}

// 閉じる `}`。開いた印が番号つきなら場所を 1 つ置く（印の順は開いたときの順）。値のある変数なら
// 既定の字を値で置き換える。
void closed(LspSnippetReading &reading)
{
    const auto [number, begin, order, value] = reading.opens.back();
    reading.opens.pop_back();
    if (value.has_value())
    {
        replaced_default(reading, begin, order, value.value());
        return;
    }
    if (number.has_value())
    {
        reading.out.stops.push_back(
            LspSnippetStop{number.value(), begin, reading.out.text.size(), order});
    }
}

// index の 1 文字か印 1 つを読んで平文に足し、次の位置を返す。
[[nodiscard]] std::size_t snippet_step(std::string_view snippet, std::size_t index,
                                       LspSnippetReading &reading)
{
    const char character = snippet[index];
    const bool has_next = index + 1U < snippet.size();
    if (character == '\\' && has_next && escaped(snippet[index + 1U]))
    {
        reading.out.text.push_back(snippet[index + 1U]);
        return index + 2U;
    }
    const std::size_t mark =
        character == '$' && has_next ? dollar_mark(snippet, index, reading) : 0;
    if (mark > index + 1U)
    {
        return mark;
    }
    if (character == '}' && !reading.opens.empty())
    {
        closed(reading);
        return index + 1U;
    }
    reading.out.text.push_back(character);
    return index + 1U;
}

// 番号ごとに本文の最初の 1 か所だけを残す。
[[nodiscard]] std::vector<LspSnippetStop> first_of_each(std::span<const LspSnippetStop> stops)
{
    std::vector<LspSnippetStop> kept;
    for (const LspSnippetStop &stop : stops)
    {
        const auto same = std::ranges::find(kept, stop.number, &LspSnippetStop::number);
        if (same == kept.end())
        {
            kept.push_back(stop);
        }
        else if (stop.order < same->order)
        {
            *same = stop;
        }
    }
    return kept;
}

// 回る順（1, 2, … の後に 0）に並べる。0 が無ければ本文の終わりに足す。
void ordered_stops(LspSnippetReading &reading)
{
    LspSnippet &out = reading.out;
    std::vector<LspSnippetStop> kept = first_of_each(out.stops);
    if (std::ranges::find(kept, 0U, &LspSnippetStop::number) == kept.end())
    {
        kept.push_back(LspSnippetStop{0, out.text.size(), out.text.size(), reading.order});
    }
    std::ranges::sort(kept,
                      [](const LspSnippetStop &left, const LspSnippetStop &right)
                      {
                          const bool left_last = left.number == 0;
                          const bool right_last = right.number == 0;
                          return left_last != right_last ? right_last : left.number < right.number;
                      });
    out.stops = std::move(kept);
}
} // namespace

LspSnippet lsp_snippet(std::string_view snippet)
{
    return lsp_snippet(snippet, {});
}

LspSnippet lsp_snippet(std::string_view snippet, std::span<const SnippetVariable> variables)
{
    LspSnippetReading reading{};
    reading.variables = variables;
    reading.out.text.reserve(snippet.size());
    std::size_t index = 0;
    while (index < snippet.size())
    {
        index = snippet_step(snippet, index, reading);
    }
    if (reading.overflowed)
    {
        // 値で上限を越えたら変数を埋めずに読む（平文は本文より長くならない）。
        return lsp_snippet(snippet);
    }
    ordered_stops(reading);
    // 閉じていない印・深すぎる入れ子・多すぎる場所は平文（場所なし）。
    if (!reading.opens.empty() || reading.deepest > lsp_snippet_depth_limit ||
        reading.out.stops.size() > lsp_snippet_stop_limit)
    {
        reading.out.stops.clear();
    }
    return std::move(reading.out);
}

std::string lsp_snippet_text(std::string_view snippet)
{
    return lsp_snippet(snippet).text;
}

namespace
{
// 写した字の大きさ（字を作らずに数える）。
[[nodiscard]] std::size_t placed_size(std::string_view text, const SnippetPlacement &placement)
{
    std::size_t size = 0;
    bool line_head = false;
    for (const char byte : text)
    {
        if (byte == '\n')
        {
            size += placement.newline.size() + placement.indent.size();
        }
        else if (byte == '\t' && line_head)
        {
            size += placement.tab_step.size();
        }
        else if (byte != '\r')
        {
            ++size;
        }
        line_head = byte == '\n' || (line_head && (byte == '\t' || byte == '\r'));
    }
    return size;
}

// 写しが上限を越えるなら字下げを足さない形（字は本文の大きさの 2 倍まで・M2）。
[[nodiscard]] SnippetPlacement bounded_placement(std::string_view text,
                                                 const SnippetPlacement &placement)
{
    if (placed_size(text, placement) <= lsp_snippet_text_limit)
    {
        return placement;
    }
    return SnippetPlacement{std::string_view{}, placement.newline, std::string_view{"\t"}};
}
} // namespace

LspSnippet lsp_snippet_placed(std::string_view text, std::span<const LspSnippetStop> stops,
                              const SnippetPlacement &placement)
{
    const SnippetPlacement used = bounded_placement(text, placement);
    LspSnippet out;
    std::vector<std::size_t> moved(text.size() + 1U);
    bool line_head = false;
    for (std::size_t index = 0; index < text.size(); ++index)
    {
        moved[index] = out.text.size();
        const char byte = text[index];
        if (byte == '\n')
        {
            out.text.append(used.newline);
            out.text.append(used.indent);
        }
        else if (byte == '\t' && line_head)
        {
            out.text.append(used.tab_step);
        }
        else if (byte != '\r')
        {
            out.text.push_back(byte);
        }
        line_head = byte == '\n' || (line_head && (byte == '\t' || byte == '\r'));
    }
    moved[text.size()] = out.text.size();
    out.stops.reserve(stops.size());
    for (const LspSnippetStop &stop : stops)
    {
        out.stops.push_back(
            LspSnippetStop{stop.number, moved.at(stop.begin), moved.at(stop.end), stop.order});
    }
    return out;
}
} // namespace nenenib::core
