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

// 仮の値の中の `$#`（#2482 のレビュー M1）:
// 字のまま残り、包む文字を置いたと数えないので、包む文字は
// `$#` を書いていないときと同じ所へ行く。上流の出力の写し。
void verify_wrapped_placeholders()
{
    using Row = std::tuple<std::string_view, std::vector<std::string>, std::string_view>;
    const std::vector<std::string> one{"one"};
    const std::vector<std::string> two{"one", "two"};
    const std::array<Row, 10> rows{{
        {"p{${1:$#}}>b", one, "<p><b>one</b></p>\u20390\u203a"},
        {"p{${1:$#}}", one, "<p>\u20392:$#\u203aone</p>\u20390\u203a"},
        {"p{${1:$#}}*>b", two, "<p>\n\t<b>one</b>\n</p>\n<p>\n\t<b>two</b>\n</p>\u20390\u203a"},
        {"(p{${1:$#}}>b)*", two, "<p>\n\t<b>one</b>\n</p>\n<p>\n\t<b>two</b>\n</p>\u20390\u203a"},
        {"p[t=\"${1:$#}\"]", one, "<p t=\"\u20392:$#\u203a\">one</p>\u20390\u203a"},
        {"{${1:$#}}>b", one, "<b>one</b>\u20390\u203a"},
        {"p{${1:$#} $#}>b", one, "<p><b>\u20390\u203a</b> one</p>"},
        {"p{${1:{$#}}}", one, "<p>\u20392:{$#}\u203aone</p>\u20390\u203a"},
        {"p{${1:${$#}}}", one, "<p>\u20392:${$#}\u203aone</p>\u20390\u203a"},
        {"p{${lang$#}}", one, "<p>lang$#one</p>\u20390\u203a"},
    }};
    for (const auto &[abbreviation, lines, expected] : rows)
    {
        const auto expansion = core::emmet_expanded(
            core::EmmetRequest{abbreviation, core::EmmetSyntax::html, "\t", "", "\n", lines});
        const std::string got = expansion.has_value() ? marked(expansion.value()) : "refused";
        if (got != expected)
        {
            std::cerr << abbreviation << "\n got: " << got << "\nwant: " << expected << '\n';
        }
        expect(got == expected, "a placeholder keeps its $# and the wrapped text goes elsewhere");
    }
}

[[nodiscard]] bool keeps_text(std::string_view abbreviation)
{
    const std::vector<std::string> lines{"QaQ", "QbQ"};
    const auto expansion = core::emmet_expanded(
        core::EmmetRequest{abbreviation, core::EmmetSyntax::html, "\t", "", "\n", lines});
    return expansion.has_value() && expansion.value().text.contains("QaQ") &&
           expansion.value().text.contains("QbQ");
}

// 包む文字は、`$#` をどこに置いても出力に残る（素の形・繰り返しと組の内外・親と子の側）。消えるの
// は、上流も書かない属性に置いたときだけ（ADR 0201 の #2431 の追補に挙げた形）。
void verify_wrapped_text_is_kept()
{
    constexpr std::array<std::string_view, 27> places{
        "p",
        "$#",
        "x-$#",
        ".$#",
        "#$#",
        "p[$#]",
        "p[$#=1]",
        "p[$#.]",
        "p[t=$#]",
        "p[t=\"$#\"]",
        "p[t={$#}]",
        "p[!t=$#]",
        "p{$#}",
        "p{a $# b}",
        "p{{$#}}",
        "p{${1} $#}",
        "p{${1:$#}}",
        "p{${1:$#}$#}",
        "p[t=${1:$#}]",
        "p[t=\"${1:$#}\"]",
        "p{${lang}}",
        "p{${lang$#}}",
        "p{${$#}}",
        "p{\\$#}",
        "p[${1:$#}=1]",
        "a:link[href=$#]",
        "label[for=$#]",
    };
    for (const std::string_view place : places)
    {
        const std::string form(place);
        for (const std::string &whole :
             {form, form + "*", form + "*2", "(" + form + ")*", "(" + form + ")*2", form + ">b",
              "(" + form + ">input)*", "ul>" + form, "ul>li*>" + form, "{x}>" + form,
              "{${1:$#}}>" + form, form + "+b", "b+" + form, form + "*>b*"})
        {
            expect(keeps_text(whole), ("the wrapped text stays in the output: " + whole).c_str());
        }
    }
    for (const std::string_view dropped :
         {"p[!$#]", "p[\"$#\"]", "p[t=$# t=1]", "p[t=$#][t]", "p#$##x"})
    {
        expect(!keeps_text(dropped), "upstream writes no attribute here, so the text is dropped");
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

// 選択が無いときの区間（#2509）: 行頭の字下げと改行を除いた中身。空白だけの行は字下げの後ろの空の
// 区間。省略記法の上限より長い字下げも最後まで外す。{行・外す字下げの長さ}。
void verify_wrap_line_ranges()
{
    using Row = std::tuple<std::string, std::size_t>;
    const std::array<Row, 8> rows{{
        {"", 0U},
        {"one  ", 0U},
        {" \tone two", 2U},
        {" \t ", 3U},
        {"\t日本語の行", 1U},
        {"　全角", 0U},
        {std::string(core::emmet_abbreviation_limit + 5U, ' '),
         core::emmet_abbreviation_limit + 5U},
        {std::string(core::emmet_abbreviation_limit + 5U, ' ') + "x",
         core::emmet_abbreviation_limit + 5U},
    }};
    for (const auto &[line, indent] : rows)
    {
        const auto text = core::TextBuffer::from_utf8("a\r\n" + line + "\r\nb").value();
        for (const std::size_t caret : {std::size_t{0}, line.size()})
        {
            const auto range = core::emmet_wrap_line(text, core::Offset{3U + caret});
            expect(range.begin.value == 3U + indent && range.end.value == 3U + line.size(),
                   "the caret's line is wrapped without its indent and line break");
        }
    }
}

// 空の行を包んだときにキャレットが入る所（#2509・ADR 0201 の追補 2）:
// 上流の出力に跳び先が無いか後ろの空の要素の中なら、最初の空の要素の中（D200・#2551）。跳び先が
// 手前か属性にあるとき、空の要素が無いとき、空白を選んで包んだときは値なし。{省略記法・包む行・入る所を
// `|` で印した出力}。
void verify_blank_line_place()
{
    using Row = std::tuple<std::string_view, std::string_view, std::string_view>;
    constexpr std::array<Row, 17> rows{{
        {"div", "", "<div>|</div>"},
        {"ul>li", "", "<ul>\n\t<li>|</li>\n</ul>"},
        {"ul>li*", "", "<ul>|</ul>"},
        {"h1{x}+p", "", "<h1>x</h1>\n<p>|</p>"},
        {"a", "", "<a href=\"\">|</a>"},
        {"p[title]", "", "<p title=\"\"></p>"},
        {"div*2", "", "<div></div>\n<div></div>"},
        {"div{x}", "", "<div>x</div>"},
        {"p{$#}*2", "", "<p>|</p>\n<p></p>"},
        {"ul>li{$#}*2", "", "<ul>\n\t<li>|</li>\n\t<li></li>\n</ul>"},
        {"p*2", "", "<p></p>\n<p></p>"},
        {"p+p{$#}", "", "<p></p>\n<p></p>"},
        {"p{$#}+p", "", "<p>|</p>\n<p></p>"},
        {"p{$#}+img", "", "<p></p>\n<img src=\"\" alt=\"\">"},
        {"p{$#}+a", "", "<p></p>\n<a href=\"\"></a>"},
        {"p{$#}*2", "x", "<p>x</p>\n<p>x</p>"},
        {"div", " ", "<div> </div>"},
    }};
    for (const auto &[abbreviation, wrapped, expected] : rows)
    {
        const std::vector<std::string> lines = lines_of(wrapped);
        const auto expansion = core::emmet_expanded(
            core::EmmetRequest{abbreviation, core::EmmetSyntax::html, "\t", "", "\n", lines});
        std::string got = expansion.value().text;
        const std::optional<std::size_t> blank = expansion.value().blank;
        if (blank.has_value())
        {
            got.insert(blank.value(), "|");
        }
        if (got != expected)
        {
            std::cerr << abbreviation << "\n got: " << got << "\nwant: " << expected << '\n';
        }
        expect(got == expected, "an empty line's caret has a place in the first empty element");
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
    verify_wrapped_placeholders();
    verify_wrapped_text_is_kept();
    verify_placeholder_without_text();
    verify_wrap_failures();
    verify_wrap_ranges();
    verify_wrap_line_ranges();
    verify_blank_line_place();
    verify_wrap_lines();
}
} // namespace nenenib::tests
