// scope `--emmet` の、選択を包む純関数の契約（#2473・#2321 の段 2d・ADR 0201 の 2026-12-25
// の追補）。 展開は emmet_expanded の 1 本に包む行を渡すだけで、期待値は上流の emmet 2.4.11
// の出力の写し （EmmetWrapCases.hpp）。包む区間と行の分け方は VS Code の wrapWithAbbreviation
// と同じ考え。
#include "EmmetExpand.hpp"
#include "EmmetFailure.hpp"
#include "EmmetRender.hpp"
#include "EmmetRequest.hpp"
#include "EmmetSyntax.hpp"
#include "EmmetWrap.hpp"
#include "EmmetWrapCases.hpp"
#include "LspSnippetStop.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;

[[nodiscard]] std::vector<std::string> lines_of(std::string_view text)
{
    std::vector<std::string> lines;
    for (std::size_t at = 0; at <= text.size();)
    {
        const std::size_t end = std::min(text.find('\n', at), text.size());
        lines.emplace_back(text.substr(at, end - at));
        at = end + 1;
    }
    return lines;
}

// 跳び先を ‹N›・‹N:仮の値› で印した本文（EmmetStopsTests.cpp と同じ印）。
[[nodiscard]] std::string marked(const core::EmmetExpansion &expansion)
{
    std::vector<core::LspSnippetStop> by_place = expansion.stops;
    std::ranges::sort(by_place,
                      [](const core::LspSnippetStop &left, const core::LspSnippetStop &right)
                      {
                          return left.begin != right.begin ? left.begin > right.begin
                                                           : left.order > right.order;
                      });
    std::string text = expansion.text;
    for (const core::LspSnippetStop &stop : by_place)
    {
        const std::string value = text.substr(stop.begin, stop.end - stop.begin);
        text.replace(stop.begin, stop.end - stop.begin,
                     "\u2039" + std::to_string(stop.number) +
                         (value.empty() ? std::string{} : ":" + value) + "\u203a");
    }
    return text;
}

void verify_upstream_wraps()
{
    for (const auto &[abbreviation, syntax, base, wrapped, expected] : emmet_wrap_cases)
    {
        const std::vector<std::string> lines = lines_of(wrapped);
        const auto expansion =
            core::emmet_expanded(core::EmmetRequest{abbreviation, syntax, "\t", base, "\n", lines});
        const std::string got = expansion.has_value() ? marked(expansion.value()) : "refused";
        if (got != expected)
        {
            std::cerr << abbreviation << " <- " << wrapped << "\n got: " << got
                      << "\nwant: " << expected << '\n';
        }
        expect(got == expected, "wrapping follows the upstream emmet output for the same text");
    }
}

// 名前に置いた複数行（#2479 のレビュー L1）: 改行は値と同じく、文書の改行の形と今の字下げになる。上
// 流の出力（output.newline は CRLF・output.inlineBreak は 1）の写し。
void verify_wrapped_names()
{
    using Row = std::tuple<std::string_view, core::EmmetSyntax, std::string_view, std::string_view>;
    constexpr std::array<Row, 7> rows{{
        {"p[data-$#=1]", core::EmmetSyntax::html, "  ", "<p data-a\r\n  b=\"1\"></p>"},
        {"p[$#]", core::EmmetSyntax::html, "  ", "<p a\r\n  b=\"\"></p>"},
        {"$#", core::EmmetSyntax::html, "  ", "<a\r\n  b></a\r\n  b>"},
        {"div>x-$#", core::EmmetSyntax::html, "  ",
         "<div>\r\n  \t<x-a\r\n  \tb></x-a\r\n  \tb>\r\n  </div>"},
        {"ul>li[$#=1]>b", core::EmmetSyntax::xml, "\t",
         "<ul>\r\n\t\t<li a\r\n\t\tb=\"1\">\r\n\t\t\t<b></b>\r\n\t\t</li>\r\n\t</ul>"},
        {"$#/", core::EmmetSyntax::xml, "  ", "<a\r\n  b/>"},
        {"Foo[$#={x}]", core::EmmetSyntax::jsx, "  ", "<Foo a\r\n  b={x}></Foo>"},
    }};
    const std::vector<std::string> lines{"a", "b"};
    for (const auto &[abbreviation, syntax, base, expected] : rows)
    {
        const auto expansion = core::emmet_expanded(
            core::EmmetRequest{abbreviation, syntax, "\t", base, "\r\n", lines});
        const std::string got = expansion.has_value() ? expansion.value().text : "refused";
        if (got != expected)
        {
            std::cerr << abbreviation << "\n got: " << got << "\nwant: " << expected << '\n';
        }
        expect(got == expected, "a line break in a name takes the document's form and the indent");
    }
}

// 包まない展開では `$#` は空（上流も text が無ければ空）。`$#` は名前の一部で、`$$#` は番号と `#`。
void verify_placeholder_without_text()
{
    constexpr std::array<std::tuple<std::string_view, std::string_view>, 4> rows{{
        {"li{$#}", "<li></li>"},
        {".a$#", "<div class=\"a\"></div>"},
        {"p[a=$#]", "<p a=\"\"></p>"},
        {"li.a$$#b", "<li class=\"a01\" id=\"b\"></li>"},
    }};
    for (const auto &[abbreviation, expected] : rows)
    {
        const auto expansion = core::emmet_expanded(
            core::EmmetRequest{abbreviation, core::EmmetSyntax::html, "\t", "", "\n"});
        expect(expansion.has_value() && expansion.value().text == expected,
               "$# is empty when nothing is wrapped");
    }
}

[[nodiscard]] std::optional<core::EmmetFailure> failure_of(std::string_view abbreviation,
                                                           const std::vector<std::string> &lines)
{
    const auto expansion = core::emmet_expanded(
        core::EmmetRequest{abbreviation, core::EmmetSyntax::html, "\t", "", "\n", lines});
    return expansion.has_value() ? std::nullopt : std::optional{expansion.error()};
}

// 上限: 包む文字を何度も置く記法は、合計が emmet_output_limit を越えた所で写しをやめて断る。空白だ
// けの行を暗黙の回数で回すと置く節が無いので読めない（上流も投げる）。
void verify_wrap_failures()
{
    const std::vector<std::string> wide{std::string(core::emmet_output_limit / 2, 'x')};
    expect(!failure_of("p", wide).has_value(), "half of the output limit still wraps");
    expect(failure_of("p{$#}*9999", wide) == core::EmmetFailure::too_large,
           "placing the wrapped text many times stops at the output limit");
    expect(failure_of("div>p", std::vector<std::string>(core::emmet_output_limit / 2, "")) ==
               core::EmmetFailure::too_large,
           "the indent added to every wrapped line counts toward the output limit");
    expect(failure_of("li*", std::vector<std::string>(10001, "x")) == core::EmmetFailure::too_large,
           "the implicit repeater keeps the element limit");
    expect(failure_of("li*", {"", " "}) == core::EmmetFailure::unreadable,
           "blank lines leave the implicit repeater nothing to repeat");
    expect(failure_of("div)", {"x"}) == core::EmmetFailure::unreadable,
           "an unreadable abbreviation is refused");
}

// 包む区間。‹ › は選択、答えは区間の中身（値なしは包まない）。
void verify_wrap_ranges()
{
    using Row = std::tuple<std::string_view, std::string_view, std::string_view,
                           std::optional<std::string_view>>;
    constexpr std::array<Row, 10> rows{{
        {"a ", "bc", " d", "bc"},
        {"", "  a\n  b", "\n", "a\n  b"},
        {"", "  a\n", "  b", "a"},
        {"", "a\r\n", "b", "a"},
        {" ", " a\n  ", "b", "a\n  "},
        {"a", "\n", "b", std::nullopt},
        {"  ", "", "a", std::nullopt},
        {"", " ", " a", std::nullopt},
        {"", "  ", "", "  "},
        {"", "\n  a", "", "\n  a"},
    }};
    for (const auto &[before, selected, after, expected] : rows)
    {
        const std::string whole = std::string(before) + std::string(selected) + std::string(after);
        const auto text = core::TextBuffer::from_utf8(whole).value();
        const auto range = core::emmet_wrap_range(
            text, core::OffsetRange{core::Offset{before.size()},
                                    core::Offset{before.size() + selected.size()}});
        const auto got = range.transform(
            [&whole](const core::OffsetRange &found)
            { return whole.substr(found.begin.value, found.end.value - found.begin.value); });
        expect(got == expected, "the wrapped range drops the first indent and the last empty line");
    }
}

// 行の分け方: 1 行はそのまま、複数行は行の終わりの空白（CR も）を落とし、2 行目から基準の字下げを
// 外す。
void verify_wrap_lines()
{
    using Lines = std::vector<std::string>;
    expect(core::emmet_wrap_lines("a  ", "  ") == Lines{"a  "}, "one line stays as it is");
    expect(core::emmet_wrap_lines("a \t\r\n    b\r\n c\r\n\r\n\td", "  ") ==
               Lines{"a", "  b", "c", "", "\td"},
           "lines lose the base indent they share and their trailing blanks");
}
} // namespace

void verify_emmet_wrap()
{
    verify_upstream_wraps();
    verify_wrapped_names();
    verify_placeholder_without_text();
    verify_wrap_failures();
    verify_wrap_ranges();
    verify_wrap_lines();
}
} // namespace nenenib::tests
