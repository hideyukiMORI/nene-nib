// scope `--lsp-answers` の契約のうち、スニペットの文法と場所の写し（#2258・ADR 0200 の 2026-12-11
// の
// 追補）。文法は表の形、落ちない事と平文が今の形と一致する事は固定の種の擬似乱数の列で縛る。場所の
// ずれは core の snippet_fields_edited の表。
#include "LspSnippet.hpp"
#include "LspSnippetStop.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "Scopes.hpp"
#include "SnippetField.hpp"
#include "SnippetFields.hpp"
#include "SnippetPlacement.hpp"
#include "SnippetVariable.hpp"
#include "TestSupport.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace nenenib::tests
{
namespace
{
using Stop = std::tuple<std::uint32_t, std::size_t, std::size_t>;

[[nodiscard]] std::vector<Stop> stops_of(const core::LspSnippet &snippet)
{
    std::vector<Stop> stops;
    for (const core::LspSnippetStop &stop : snippet.stops)
    {
        stops.emplace_back(stop.number, stop.begin, stop.end);
    }
    return stops;
}

void verify_grammar_rows()
{
    using Row = std::tuple<std::string_view, std::string_view, std::vector<Stop>>;
    const std::vector<Row> rows{
        {"foo(${1:a}, ${2:b})$0", "foo(a, b)", {{1, 4, 5}, {2, 7, 8}, {0, 9, 9}}},
        {"$1abc", "abc", {{1, 0, 0}, {0, 3, 3}}},
        {"${1}x${2}", "x", {{1, 0, 0}, {2, 1, 1}, {0, 1, 1}}},
        {"${1:a${2:b}c}d", "abcd", {{1, 0, 3}, {2, 1, 2}, {0, 4, 4}}},
        {"${1|x,y|}z", "xz", {{1, 0, 1}, {0, 2, 2}}},
        {"$2 $1 $1", "  ", {{1, 1, 1}, {2, 0, 0}, {0, 2, 2}}},
        {"${1:int a} ${1}", "int a ", {{1, 0, 5}, {0, 6, 6}}},
        {"${0:end}x$1", "endx", {{1, 4, 4}, {0, 0, 3}}},
        {"${1:a}${1/(.*)/${1:/upcase}/g}b", "ab", {{1, 0, 1}, {0, 2, 2}}},
        {"${TM_FILENAME/(.*)/x/}q", "q", {{0, 1, 1}}},
        {"${NAME:dflt}$NAME.", "dflt.", {{0, 5, 5}}},
        {R"(\$1 \} \\)", R"($1 } \)", {{0, 6, 6}}},
        {"cost $ and ${ and ${1", "cost $ and ${ and ${1", {{0, 21, 21}}},
        {"${1:abc", "abc", {}},
        {"${1/a/b", "${1/a/b", {{0, 7, 7}}},
        {"$12$3", "", {{3, 0, 0}, {12, 0, 0}, {0, 0, 0}}},
    };
    for (const auto &[snippet, text, stops] : rows)
    {
        const core::LspSnippet read = core::lsp_snippet(snippet);
        expect(read.text == text && stops_of(read) == stops,
               "one snippet row reads its text and its stops in the tab order");
        expect(core::lsp_snippet_text(snippet) == text, "the plain text is the text of the read");
    }
}

[[nodiscard]] std::string nested(std::size_t depth)
{
    std::string snippet;
    for (std::size_t level = 0; level < depth; ++level)
    {
        snippet += "${" + std::to_string(level + 1U) + ":x";
    }
    return snippet + std::string(depth, '}');
}

[[nodiscard]] std::string numbered(std::size_t count)
{
    std::string snippet;
    for (std::size_t number = 1; number <= count; ++number)
    {
        snippet += "$" + std::to_string(number) + ".";
    }
    return snippet;
}

void verify_grammar_limits()
{
    const auto deep = core::lsp_snippet(nested(core::lsp_snippet_depth_limit));
    const auto deeper = core::lsp_snippet(nested(core::lsp_snippet_depth_limit + 1U));
    expect(deep.stops.size() == core::lsp_snippet_depth_limit + 1U && deeper.stops.empty() &&
               deeper.text == std::string(core::lsp_snippet_depth_limit + 1U, 'x'),
           "nesting up to the limit keeps its stops and one more level inserts plain text");
    const auto many = core::lsp_snippet(numbered(core::lsp_snippet_stop_limit - 1U));
    const auto more = core::lsp_snippet(numbered(core::lsp_snippet_stop_limit));
    expect(many.stops.size() == core::lsp_snippet_stop_limit && more.stops.empty() &&
               more.text == std::string(core::lsp_snippet_stop_limit, '.'),
           "stops up to the limit (with the final stop) are kept and one more inserts plain text");
}

// ------------------------------------------------- 今の形（#2258 の前の lsp_snippet_text）の写し

[[nodiscard]] bool old_name_character(char value) noexcept
{
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
           (value >= '0' && value <= '9') || value == '_';
}

[[nodiscard]] bool old_digit(char value) noexcept
{
    return value >= '0' && value <= '9';
}

[[nodiscard]] std::size_t old_name_end(std::string_view text, std::size_t from) noexcept
{
    if (from >= text.size() || (!old_digit(text[from]) && !old_name_character(text[from])))
    {
        return from;
    }
    const bool tab_stop = old_digit(text[from]);
    while (from < text.size() &&
           (tab_stop ? old_digit(text[from]) : old_name_character(text[from])))
    {
        ++from;
    }
    return from;
}

[[nodiscard]] std::size_t old_choice(std::string_view text, std::size_t at, std::string &out)
{
    const std::size_t close = text.find("|}", at);
    if (close == std::string_view::npos)
    {
        return 0;
    }
    const std::size_t comma = text.substr(at, close - at).find(',');
    out.append(text.substr(at, comma == std::string_view::npos ? close - at : comma));
    return close + 2U;
}

[[nodiscard]] std::size_t old_braced(std::string_view text, std::size_t at, std::string &out,
                                     std::size_t &open)
{
    const std::size_t end = old_name_end(text, at);
    if (end == at || end == text.size())
    {
        return 0;
    }
    if (text[end] == ':')
    {
        ++open;
        return end + 1U;
    }
    if (text[end] == '}')
    {
        return end + 1U;
    }
    return text[end] == '|' ? old_choice(text, end + 1U, out) : 0;
}

// 旧い読みの `\` の写し（`\$` `\}` `\\` だけ）。
[[nodiscard]] bool old_escape(std::string_view snippet, std::size_t index) noexcept
{
    if (snippet[index] != '\\' || index + 1U >= snippet.size())
    {
        return false;
    }
    const char next = snippet[index + 1U];
    return next == '$' || next == '}' || next == '\\';
}

// 旧い読みの 1 歩（次に読む位置を返す）。
[[nodiscard]] std::size_t old_step(std::string_view snippet, std::size_t index, std::string &out,
                                   std::size_t &open)
{
    if (old_escape(snippet, index))
    {
        out.push_back(snippet[index + 1U]);
        return index + 2U;
    }
    const char character = snippet[index];
    if (character == '$' && index + 1U < snippet.size())
    {
        const std::size_t mark = snippet[index + 1U] == '{'
                                     ? old_braced(snippet, index + 2U, out, open)
                                     : old_name_end(snippet, index + 1U);
        if (mark > index + 1U)
        {
            return mark;
        }
    }
    if (character == '}' && open > 0)
    {
        --open;
    }
    else
    {
        out.push_back(character);
    }
    return index + 1U;
}

// #2258 の前の lsp_snippet_text と同じ振る舞い（試験の写し・`/` の無い列で比べる）。
[[nodiscard]] std::string old_snippet_text(std::string_view snippet)
{
    std::string out;
    std::size_t open = 0;
    std::size_t index = 0;
    while (index < snippet.size())
    {
        index = old_step(snippet, index, out, open);
    }
    return out;
}

// 固定の種の擬似乱数（線形合同法・時刻を読まない）。
[[nodiscard]] std::uint32_t next_random(std::uint64_t &seed) noexcept
{
    seed = (seed * 6364136223846793005ULL) + 1442695040888963407ULL;
    return static_cast<std::uint32_t>(seed >> 33U);
}

[[nodiscard]] bool stops_sound(const core::LspSnippet &read)
{
    for (std::size_t index = 0; index < read.stops.size(); ++index)
    {
        const core::LspSnippetStop &stop = read.stops[index];
        const bool last = index + 1U == read.stops.size();
        if (stop.begin > stop.end || stop.end > read.text.size() || (stop.number == 0) != last ||
            (index > 0 && !last && read.stops[index - 1U].number >= stop.number))
        {
            return false;
        }
    }
    return true;
}

void verify_grammar_never_breaks()
{
    // `$` と数字を厚くして、場所を持つ列が十分に出るようにする（固定の種なので列は毎回同じ）。`/`
    // は変換の読み（transform_end）を通す。前の読みとの平文の一致は `/` の無い列だけで比べる
    // （変換は #2258 で落とすようにした）。落ちない事と場所の健全さは全部の列で見る。
    constexpr std::string_view alphabet = "$$${}:|,\\01122a_ \n/";
    constexpr std::size_t trials = 20'000;
    std::uint64_t seed = 2258;
    std::size_t differing = 0;
    std::size_t unsound = 0;
    std::size_t with_stops = 0;
    for (std::size_t trial = 0; trial < trials; ++trial)
    {
        std::string snippet(next_random(seed) % 24U, ' ');
        for (char &character : snippet)
        {
            character = alphabet[next_random(seed) % alphabet.size()];
        }
        const core::LspSnippet read = core::lsp_snippet(snippet);
        const bool transformable = snippet.find('/') != std::string::npos;
        differing += transformable || read.text == old_snippet_text(snippet) ? 0U : 1U;
        unsound += stops_sound(read) ? 0U : 1U;
        with_stops += read.stops.size() > 1U ? 1U : 0U;
    }
    expect(differing == 0, "the plain text of every random snippet is the text before #2258");
    expect(unsound == 0, "every random snippet has its stops inside the text in the tab order");
    expect(with_stops > trials / 50U, "the random snippets reach the stops");
}

// 場所 first の頭が、前に後ろだった場所より後ろへ出ていない。
[[nodiscard]] bool order_kept(const std::vector<core::SnippetField> &before,
                              const std::vector<core::SnippetField> &after, std::size_t first)
{
    for (std::size_t second = 0; second < after.size(); ++second)
    {
        if (before.at(first).range.begin.value < before.at(second).range.begin.value &&
            after.at(first).range.begin.value > after.at(second).range.begin.value)
        {
            return false;
        }
    }
    return true;
}

// 今の場所の中の乱数の編集を続けても、場所は本文の中にあり、頭の前後の順は崩れない。
[[nodiscard]] bool fields_sound(const std::vector<core::SnippetField> &before,
                                const std::vector<core::SnippetField> &after, std::size_t length)
{
    for (std::size_t first = 0; first < after.size(); ++first)
    {
        const core::OffsetRange range = after.at(first).range;
        if (range.begin.value > range.end.value || range.end.value > length ||
            !order_kept(before, after, first))
        {
            return false;
        }
    }
    return true;
}

void verify_fields_never_break()
{
    const core::LspSnippet read = core::lsp_snippet("f(${1:a${2:bc}d}, $3${4:e})$0");
    std::uint64_t seed = 2258;
    std::size_t unsound = 0;
    for (std::size_t trial = 0; trial < 2'000; ++trial)
    {
        std::vector<core::SnippetField> fields =
            core::snippet_fields_at(read.stops, core::Offset{0});
        std::size_t length = read.text.size();
        for (std::size_t step = 0; step < 8; ++step)
        {
            const std::size_t current = next_random(seed) % fields.size();
            const core::OffsetRange range = fields.at(current).range;
            const std::size_t width = range.end.value - range.begin.value;
            const std::size_t begin = range.begin.value + (next_random(seed) % (width + 1U));
            const std::size_t end = begin + (next_random(seed) % (range.end.value - begin + 1U));
            const std::size_t inserted = next_random(seed) % 4U;
            auto moved = core::snippet_fields_edited(
                fields, current, core::OffsetRange{core::Offset{begin}, core::Offset{end}},
                inserted);
            length = length - (end - begin) + inserted;
            unsound += moved.has_value() && fields_sound(fields, moved.value(), length) ? 0U : 1U;
            fields = moved.value_or(fields);
        }
    }
    expect(unsound == 0, "random edits inside the current stop keep every stop inside the text "
                         "and in its place");
}

void verify_placed()
{
    const core::LspSnippet read = core::lsp_snippet("a\n${1:b}\r\nc$0");
    const core::LspSnippet placed =
        core::lsp_snippet_placed(read.text, read.stops, {"\t", "\r\n", "\t"});
    expect(placed.text == "a\r\n\tb\r\n\tc" &&
               stops_of(placed) == std::vector<Stop>{{1, 4, 5}, {0, 9, 9}},
           "the second and later lines take the indent and the document newline, and so do the "
           "stops");
    const core::LspSnippet flat = core::lsp_snippet_placed(read.text, read.stops, {"", "\n", "\t"});
    expect(flat.text == "a\nb\nc", "no indent and a line feed only drops the carriage return");
    // 行頭の Tab は字下げの 1 段に写し、1 行目と行の途中の Tab は残す（#2264 のレビュー n1）。
    const core::LspSnippet tabbed = core::lsp_snippet("\tx\n\t\t${1:y}\ta\n \tz");
    const core::LspSnippet spaced =
        core::lsp_snippet_placed(tabbed.text, tabbed.stops, {"  ", "\n", "    "});
    expect(spaced.text == "\tx\n          y\ta\n   \tz" &&
               stops_of(spaced).front() == Stop{1, 13, 14},
           "leading tabs of the later lines become the indent step and the stops move with them");
    expect(core::lsp_snippet_placed(tabbed.text, tabbed.stops, {"", "\n", "\t"}).text ==
               tabbed.text,
           "with tab indentation the text stays as it was");
}

// ------------------------------------------------------------- 場所のずれ（snippet_fields_edited）

[[nodiscard]] core::SnippetField field(std::size_t begin, std::size_t end, std::size_t order)
{
    return core::SnippetField{core::OffsetRange{core::Offset{begin}, core::Offset{end}}, order};
}

[[nodiscard]] std::vector<std::pair<std::size_t, std::size_t>>
ranges_of(const std::optional<std::vector<core::SnippetField>> &fields)
{
    std::vector<std::pair<std::size_t, std::size_t>> ranges;
    for (const core::SnippetField &moved : fields.value_or(std::vector<core::SnippetField>{}))
    {
        ranges.emplace_back(moved.range.begin.value, moved.range.end.value);
    }
    return ranges;
}

[[nodiscard]] core::OffsetRange span(std::size_t begin, std::size_t end)
{
    return core::OffsetRange{core::Offset{begin}, core::Offset{end}};
}

void verify_fields_edited()
{
    using Ranges = std::vector<std::pair<std::size_t, std::size_t>>;
    // foo(a, b)$0: 1=[4,5) 2=[7,8) 0=[9,9)
    const std::vector<core::SnippetField> call{field(4, 5, 0), field(7, 8, 1), field(9, 9, 2)};
    expect(ranges_of(core::snippet_fields_edited(call, 0, span(4, 5), 3)) ==
               Ranges{{4, 7}, {9, 10}, {11, 11}},
           "typing over the current stop grows it and moves the later stops");
    expect(ranges_of(core::snippet_fields_edited(call, 0, span(5, 5), 2)) ==
               Ranges{{4, 7}, {9, 10}, {11, 11}},
           "typing at the end of the current stop grows it");
    expect(ranges_of(core::snippet_fields_edited(call, 1, span(7, 8), 0)) ==
               Ranges{{4, 5}, {7, 7}, {8, 8}},
           "deleting the current stop leaves an empty stop and moves the later stops back");
    expect(!core::snippet_fields_edited(call, 0, span(3, 5), 1).has_value() &&
               !core::snippet_fields_edited(call, 0, span(6, 6), 1).has_value(),
           "an edit outside the current stop ends the snippet");
    // $1$2 の隣り合う空の場所（1 を打つと 2 は後ろへ）と $2$1（2 は前に残る）。
    const std::vector<core::SnippetField> adjacent{field(3, 3, 0), field(3, 3, 1), field(3, 3, 2)};
    expect(ranges_of(core::snippet_fields_edited(adjacent, 0, span(3, 3), 2)) ==
               Ranges{{3, 5}, {5, 5}, {5, 5}},
           "an empty stop written after the current one moves with the typing");
    const std::vector<core::SnippetField> reversed{field(3, 3, 1), field(3, 3, 0), field(3, 3, 2)};
    expect(ranges_of(core::snippet_fields_edited(reversed, 0, span(3, 3), 2)) ==
               Ranges{{3, 5}, {3, 3}, {5, 5}},
           "an empty stop written before the current one stays");
    // ${1:a${2:b}c}d: 1=[0,3) 2=[1,2) 0=[4,4)。1 を打ち替えると子の 2 は消えた所の終わりへ寄る。
    const std::vector<core::SnippetField> nest{field(0, 3, 0), field(1, 2, 1), field(4, 4, 2)};
    expect(ranges_of(core::snippet_fields_edited(nest, 0, span(0, 3), 1)) ==
               Ranges{{0, 1}, {1, 1}, {2, 2}},
           "replacing a parent stop folds its child to the end of the typing");
    expect(ranges_of(core::snippet_fields_edited(nest, 1, span(1, 2), 3)) ==
               Ranges{{0, 5}, {1, 4}, {6, 6}},
           "typing in a child stop grows its parent");
    expect(core::snippet_field_holding(call, 1, core::Offset{8}) == std::optional<std::size_t>{1} &&
               core::snippet_field_holding(call, 0, core::Offset{9}) ==
                   std::optional<std::size_t>{2} &&
               !core::snippet_field_holding(call, 0, core::Offset{6}).has_value(),
           "the caret is held by the current stop first, then by any stop, or by none");
    // どの場所にも掛からない編集（補完の追加の編集・#2266 の再レビュー n3）。
    expect(ranges_of(core::snippet_fields_aside(call, span(0, 0), 3)) ==
               Ranges{{7, 8}, {10, 11}, {12, 12}},
           "an insert before every stop moves them all");
    expect(ranges_of(core::snippet_fields_aside(call, span(5, 5), 2)) ==
               Ranges{{4, 5}, {9, 10}, {11, 11}},
           "an empty insert at the end of a stop does not grow it");
    expect(ranges_of(core::snippet_fields_aside(call, span(4, 4), 2)) ==
               Ranges{{6, 7}, {9, 10}, {11, 11}},
           "an empty insert at the start of a stop moves it back");
    expect(ranges_of(core::snippet_fields_aside(call, span(6, 6), 2)) ==
               Ranges{{4, 5}, {9, 10}, {11, 11}},
           "an insert between stops moves the later ones only");
    expect(!core::snippet_fields_aside(call, span(4, 5), 1).has_value() &&
               !core::snippet_fields_aside(nest, span(2, 2), 1).has_value(),
           "an edit inside a stop or inside a parent stop gives no value");
}

// 端の形: 今の場所の番号が列の外・今の場所の終わりに在る空の場所（order が前でも後でも打った字と
// 一緒にずれる）。
void verify_fields_edges()
{
    using Ranges = std::vector<std::pair<std::size_t, std::size_t>>;
    const std::vector<core::SnippetField> call{field(4, 5, 0), field(7, 8, 1), field(9, 9, 2)};
    expect(!core::snippet_fields_edited(call, 3, span(4, 5), 1).has_value(),
           "a current index past the stops gives no value");
    expect(core::snippet_field_holding(call, 3, core::Offset{7}) == std::optional<std::size_t>{1},
           "a current index past the stops falls back to any stop holding the caret");
    const std::vector<core::SnippetField> earlier{field(2, 5, 1), field(5, 5, 0)};
    const std::vector<core::SnippetField> later{field(2, 5, 1), field(5, 5, 2)};
    expect(ranges_of(core::snippet_fields_edited(earlier, 0, span(3, 4), 2)) ==
                   Ranges{{2, 6}, {6, 6}} &&
               ranges_of(core::snippet_fields_edited(later, 0, span(3, 4), 2)) ==
                   Ranges{{2, 6}, {6, 6}},
           "an empty stop at the end of the current one moves with typing inside it");
}

// 変数の値と写しの大きさの上限（#2264 の 2 回目のレビュー M2）。値で越えるなら変数を埋めずに
// 読み、写しで越えるなら字下げを足さない。どちらも確保は上限か本文の大きさに比例する所で止まる。
void verify_text_limit()
{
    std::string body;
    for (std::size_t index = 0; index < 4000; ++index)
    {
        body += "$TM_CURRENT_LINE";
    }
    body += "${1:x}";
    const std::vector<core::SnippetVariable> line{
        core::SnippetVariable{"TM_CURRENT_LINE", std::string(65000, 'a')}};
    const core::LspSnippet read = core::lsp_snippet(body, std::span{line});
    expect(read.text == "x" && read.text == core::lsp_snippet(body).text && read.stops.size() == 2,
           "variables past the text limit are left unfilled, as without values");
    const std::vector<core::SnippetVariable> short_line{
        core::SnippetVariable{"TM_CURRENT_LINE", std::string(200, 'a')}};
    const core::LspSnippet fitting = core::lsp_snippet(body, std::span{short_line});
    expect(fitting.text.size() == (4000U * 200U) + 1U &&
               fitting.text.size() <= core::lsp_snippet_text_limit,
           "values that stay inside the limit are filled");
    std::string lines;
    for (std::size_t index = 0; index < 40000; ++index)
    {
        lines += "a\n\t";
    }
    const std::string wide(64000, ' ');
    const core::LspSnippet placed =
        core::lsp_snippet_placed(lines, {}, core::SnippetPlacement{wide, "\r\n", "    "});
    expect(placed.text.size() <= 2U * lines.size(),
           "a placement past the limit adds no indent and stays within twice the text");
    const core::LspSnippet small =
        core::lsp_snippet_placed("a\n\tb", {}, core::SnippetPlacement{"  ", "\n", "    "});
    expect(small.text == "a\n      b", "a placement inside the limit keeps the indent");
}
} // namespace

void verify_lsp_snippets()
{
    verify_grammar_rows();
    verify_grammar_limits();
    verify_grammar_never_breaks();
    verify_placed();
    verify_text_limit();
    verify_fields_edited();
    verify_fields_edges();
    verify_fields_never_break();
}
} // namespace nenenib::tests
