// scope `--emmet` の、上流と同じにした記法の契約（#2431・ADR 0201 の #2431 の追補）。
// 期待値は上流の emmet 2.4.11 の出力の写し（EmmetFormCases.hpp）。
// 上流と違うまま残す形もここに名指しで置く。
#include "EmmetExpand.hpp"
#include "EmmetFailure.hpp"
#include "EmmetFormCases.hpp"
#include "EmmetParse.hpp"
#include "EmmetRender.hpp"
#include "EmmetRequest.hpp"
#include "EmmetSyntax.hpp"
#include "LspSnippetStop.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;

// 跳び先を ‹N›・‹N:仮の値› で印した本文（EmmetStopsTests.cpp と同じ印）。読めなければ refused。
[[nodiscard]] std::string marked(std::string_view abbreviation, core::EmmetSyntax syntax)
{
    const auto expansion =
        core::emmet_expanded(core::EmmetRequest{abbreviation, syntax, "\t", "", "\n"});
    if (!expansion.has_value())
    {
        return "refused";
    }
    std::vector<core::LspSnippetStop> by_place = expansion.value().stops;
    std::ranges::sort(by_place,
                      [](const core::LspSnippetStop &left, const core::LspSnippetStop &right)
                      {
                          return left.begin != right.begin ? left.begin > right.begin
                                                           : left.order > right.order;
                      });
    std::string text = expansion.value().text;
    for (const core::LspSnippetStop &stop : by_place)
    {
        const std::string value = text.substr(stop.begin, stop.end - stop.begin);
        text.replace(stop.begin, stop.end - stop.begin,
                     "\u2039" + std::to_string(stop.number) +
                         (value.empty() ? std::string{} : ":" + value) + "\u203a");
    }
    return text;
}

void verify_form(std::string_view abbreviation, core::EmmetSyntax syntax, std::string_view expected,
                 const char *contract)
{
    const std::string got = marked(abbreviation, syntax);
    if (got != expected)
    {
        std::cerr << abbreviation << "\n got: " << got << "\nwant: " << expected << '\n';
    }
    expect(got == expected, contract);
}

// 出力の下限は、どの記法でも実際の本文より大きくならない（越えたと読んで通る列を断らない）。
void verify_floor(std::string_view abbreviation, core::EmmetSyntax syntax)
{
    const auto expansion =
        core::emmet_expanded(core::EmmetRequest{abbreviation, syntax, "\t", "", "\n"});
    const auto parsed = core::emmet_parsed(abbreviation, syntax);
    expect(expansion.has_value() && parsed.has_value() &&
               core::emmet_output_floor(parsed.value()) <= expansion.value().text.size(),
           "the output floor never passes the written text");
}

// 上流と違うまま残す形（理由は ADR 0201 の #2431 の追補）。
void verify_kept_forms()
{
    constexpr std::array<std::tuple<std::string_view, std::string_view>, 10> rows{{
        {"li*", "<li>\u20390\u203a</li>"},
        {"p[t=it's]", "<p t=\"it's\">\u20390\u203a</p>"},
        {"p[a=x=y]", "<p a=\"x=y\">\u20390\u203a</p>"},
        {"p{*a}", "<p>*a</p>\u20390\u203a"},
        {"p[(click)=x]", "<p (click)=\"x\">\u20390\u203a</p>"},
        {"cc:ie.a.b", "<div class=\"a b\"><!--[if IE]>\u20390\u203a<![endif]--></div>"},
        {"p{a", "refused"},
        {"p[a", "refused"},
        {"()+p", "refused"},
        {"(p)/", "refused"},
    }};
    for (const auto &[abbreviation, expected] : rows)
    {
        verify_form(abbreviation, core::EmmetSyntax::html, expected,
                    "a form kept apart from upstream stays as it is written down");
    }
}
} // namespace

void verify_emmet_forms()
{
    for (const auto &[abbreviation, syntax, expected] : emmet_form_cases)
    {
        verify_form(abbreviation, syntax, expected,
                    "the form expands to the upstream emmet output with its tab stops");
        verify_floor(abbreviation, syntax);
    }
    verify_kept_forms();
}
} // namespace nenenib::tests
