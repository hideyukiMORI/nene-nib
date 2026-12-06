// scope `--emmet` の契約（#2138・ADR 0201）。省略記法の展開は core の emmet_expanded の 1 本で、期待値は
// 上流の emmet（emmetio/emmet 2.4.11・MIT・VS Code に入っているもの）の expand の出力を写した物
// （D:/NeNeNib/scripts/20261205/emmet-expectations.mjs で上流に打って作った・最初の跳び先を ‹ › で
// 囲む・跳び先の無い展開は終わりに ‹›）。切り出しの期待値は上流の extract（lookAhead なし）の答え
// （位置はバイト）。controller の道は通常モードと Vim の INSERT で 1 回の編集にし、ほかは 1 行知らせる。
#include "Editing.hpp"
#include "EmmetExpand.hpp"
#include "EmmetExtract.hpp"
#include "EmmetParse.hpp"
#include "EmmetRequest.hpp"
#include "EmmetSyntax.hpp"
#include "ExpandAbbreviation.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InsertText.hpp"
#include "OpenDocument.hpp"
#include "SaveDocument.hpp"
#include "Scopes.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

constexpr std::string_view jump_open = "\u2039";
constexpr std::string_view jump_close = "\u203a";

// 省略記法・出力の形・最初の跳び先を ‹ › で囲んだ上流の出力（字下げは Tab・基準の字下げなし・LF）。
using UpstreamCase = std::tuple<std::string_view, core::EmmetSyntax, std::string_view>;

constexpr std::array<UpstreamCase, 190> upstream_cases{{
    {"ul>li.item*3", core::EmmetSyntax::html, "<ul>\n\t<li class=\"item\">‹›</li>\n\t<li class=\"item\"></li>\n\t<li class=\"item\"></li>\n</ul>"},
    {"a", core::EmmetSyntax::html, "<a href=\"‹›\"></a>"},
    {"img", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\">"},
    {"br", core::EmmetSyntax::html, "<br>‹›"},
    {"input", core::EmmetSyntax::html, "<input type=\"‹text›\">"},
    {"inp", core::EmmetSyntax::html, "<input type=\"‹text›\" name=\"\" id=\"\">"},
    {"input:text", core::EmmetSyntax::html, "<input type=\"text\" name=\"‹›\" id=\"\">"},
    {"!", core::EmmetSyntax::html, "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta name=\"viewport\" content=\"width=‹device-width›, initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t\n</body>\n</html>"},
    {"html:5", core::EmmetSyntax::html, "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta name=\"viewport\" content=\"width=‹device-width›, initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t\n</body>\n</html>"},
    {".a", core::EmmetSyntax::html, "<div class=\"a\">‹›</div>"},
    {"ul>.a", core::EmmetSyntax::html, "<ul>\n\t<li class=\"a\">‹›</li>\n</ul>"},
    {"div>p+p^span", core::EmmetSyntax::html, "<div>\n\t<p>‹›</p>\n\t<p></p>\n</div>\n<span></span>"},
    {"a*2", core::EmmetSyntax::html, "<a href=\"‹›\"></a><a href=\"\"></a>"},
    {"a*3", core::EmmetSyntax::html, "<a href=\"‹›\"></a>\n<a href=\"\"></a>\n<a href=\"\"></a>"},
    {"span+span", core::EmmetSyntax::html, "<span>‹›</span><span></span>"},
    {"p{hi}", core::EmmetSyntax::html, "<p>hi</p>‹›"},
    {"li.item$*3", core::EmmetSyntax::html, "<li class=\"item1\">‹›</li>\n<li class=\"item2\"></li>\n<li class=\"item3\"></li>"},
    {"li.item$$*3", core::EmmetSyntax::html, "<li class=\"item01\">‹›</li>\n<li class=\"item02\"></li>\n<li class=\"item03\"></li>"},
    {"#x.a.b[title=t data-x]", core::EmmetSyntax::html, "<div id=\"x\" class=\"a b\" title=\"t\" data-x=\"‹›\"></div>"},
    {"(div>p)+footer", core::EmmetSyntax::html, "<div>\n\t<p>‹›</p>\n</div>\n<footer></footer>"},
    {"link:css", core::EmmetSyntax::html, "<link rel=\"stylesheet\" href=\"‹style›.css\">"},
    {"script:src", core::EmmetSyntax::html, "<script src=\"‹›\"></script>"},
    {"table>.r>.c", core::EmmetSyntax::html, "<table>\n\t<tr class=\"r\">\n\t\t<td class=\"c\">‹›</td>\n\t</tr>\n</table>"},
    {"select>.o", core::EmmetSyntax::html, "<select name=\"‹›\" id=\"\">\n\t<option class=\"o\"></option>\n</select>"},
    {"em>.x", core::EmmetSyntax::html, "<em><span class=\"x\">‹›</span></em>"},
    {"p>a", core::EmmetSyntax::html, "<p><a href=\"‹›\"></a></p>"},
    {"div>a+div", core::EmmetSyntax::html, "<div>\n\t<a href=\"‹›\"></a>\n\t<div></div>\n</div>"},
    {"ul*2>li.x$", core::EmmetSyntax::html, "<ul>\n\t<li class=\"x1\">‹›</li>\n</ul>\n<ul>\n\t<li class=\"x2\"></li>\n</ul>"},
    {"li$", core::EmmetSyntax::html, "<li1>‹›</li1>"},
    {"(a)>b", core::EmmetSyntax::html, "<a href=\"‹›\"></a><b></b>"},
    {"div[title=\"\"]", core::EmmetSyntax::html, "<div title=\"\">‹›</div>"},
    {"div[disabled]", core::EmmetSyntax::html, "<div disabled=\"disabled\">‹›</div>"},
    {"input[disabled]", core::EmmetSyntax::html, "<input type=\"‹text›\" disabled=\"disabled\">"},
    {"h$*3", core::EmmetSyntax::html, "<h1>‹›</h1>\n<h2></h2>\n<h3></h3>"},
    {"div^p", core::EmmetSyntax::html, "<div>‹›</div>\n<p></p>"},
    {"p>span^^div", core::EmmetSyntax::html, "<p><span>‹›</span></p>\n<div></div>"},
    {"a{text}", core::EmmetSyntax::html, "<a href=\"‹›\">text</a>"},
    {"ul>li*2>a", core::EmmetSyntax::html, "<ul>\n\t<li><a href=\"‹›\"></a></li>\n\t<li><a href=\"\"></a></li>\n</ul>"},
    {"div+", core::EmmetSyntax::html, "<div>‹›</div>"},
    {"div>", core::EmmetSyntax::html, "<div>‹›</div>"},
    {".", core::EmmetSyntax::html, "<div class=\"‹›\"></div>"},
    {"br/", core::EmmetSyntax::html, "<br>‹›"},
    {"div/", core::EmmetSyntax::html, "<div>‹›"},
    {"{text}", core::EmmetSyntax::html, "text‹›"},
    {"{a}+{b}", core::EmmetSyntax::html, "a\nb‹›"},
    {"p{x}+p{y}", core::EmmetSyntax::html, "<p>x</p>\n<p>y</p>‹›"},
    {"nav>ul>li*3>a{Item $}", core::EmmetSyntax::html, "<nav>\n\t<ul>\n\t\t<li><a href=\"‹›\">Item 1</a></li>\n\t\t<li><a href=\"\">Item 2</a></li>\n\t\t<li><a href=\"\">Item 3</a></li>\n\t</ul>\n</nav>"},
    {"b+i+u", core::EmmetSyntax::html, "<b>‹›</b>\n<i></i>\n<u></u>"},
    {"(li>a)*2", core::EmmetSyntax::html, "<li><a href=\"‹›\"></a></li>\n<li><a href=\"\"></a></li>"},
    {"div>(header>h1)+main", core::EmmetSyntax::html, "<div>\n\t<header>\n\t\t<h1>‹›</h1>\n\t</header>\n\t<main></main>\n</div>"},
    {"ul>(li>a)*2+li", core::EmmetSyntax::html, "<ul>\n\t<li><a href=\"‹›\"></a></li>\n\t<li><a href=\"\"></a></li>\n\t<li></li>\n</ul>"},
    {"a[href=x target=_blank]", core::EmmetSyntax::html, "<a href=\"x\" target=\"_blank\">‹›</a>"},
    {"a[title='a b']", core::EmmetSyntax::html, "<a href=\"‹›\" title=\"a b\"></a>"},
    {"div#a#b", core::EmmetSyntax::html, "<div id=\"b\">‹›</div>"},
    {"div.a.a", core::EmmetSyntax::html, "<div class=\"a a\">‹›</div>"},
    {"p.$$$*2", core::EmmetSyntax::html, "<p class=\"001\">‹›</p>\n<p class=\"002\"></p>"},
    {"div[x=${1:y}]", core::EmmetSyntax::html, "<div x=\"‹y›\"></div>"},
    {"div>p*0", core::EmmetSyntax::html, "<div>\n\t<p>‹›</p>\n</div>"},
    {"(div", core::EmmetSyntax::html, "<div>‹›</div>"},
    {"div{a}*2", core::EmmetSyntax::html, "<div>a</div>\n<div>a</div>‹›"},
    {"span{$}*2", core::EmmetSyntax::html, "<span>1</span><span>2</span>‹›"},
    {"DIV", core::EmmetSyntax::html, "<DIV>‹›</DIV>"},
    {"my-el.x", core::EmmetSyntax::html, "<my-el class=\"x\">‹›</my-el>"},
    {"ns:el", core::EmmetSyntax::html, "<ns:el>‹›</ns:el>"},
    {"p{こんにちは 世界}", core::EmmetSyntax::html, "<p>こんにちは 世界</p>‹›"},
    {"a:blank", core::EmmetSyntax::html, "<a href=\"http://‹›\" target=\"_blank\" rel=\"noopener noreferrer\"></a>"},
    {"a:mail", core::EmmetSyntax::html, "<a href=\"mailto:‹›\"></a>"},
    {"abbr", core::EmmetSyntax::html, "<abbr title=\"‹›\"></abbr>"},
    {"base", core::EmmetSyntax::html, "<base href=\"‹›\">"},
    {"hr", core::EmmetSyntax::html, "<hr>‹›"},
    {"link", core::EmmetSyntax::html, "<link rel=\"stylesheet\" href=\"‹›\">"},
    {"link:favicon", core::EmmetSyntax::html, "<link rel=\"shortcut icon\" href=\"‹favicon.ico›\" type=\"image/x-icon\">"},
    {"meta", core::EmmetSyntax::html, "<meta>‹›"},
    {"meta:utf", core::EmmetSyntax::html, "<meta http-equiv=\"Content-Type\" content=\"text/html;charset=UTF-8\">‹›"},
    {"meta:vp", core::EmmetSyntax::html, "<meta name=\"viewport\" content=\"width=‹device-width›, initial-scale=1.0\">"},
    {"meta:edge", core::EmmetSyntax::html, "<meta http-equiv=\"X-UA-Compatible\" content=\"‹ie=edge›\">"},
    {"style", core::EmmetSyntax::html, "<style>‹›</style>"},
    {"script", core::EmmetSyntax::html, "<script>‹›</script>"},
    {"script:module", core::EmmetSyntax::html, "<script type=\"module\" src=\"‹›\"></script>"},
    {"source", core::EmmetSyntax::html, "<source>‹›"},
    {"iframe", core::EmmetSyntax::html, "<iframe src=\"‹›\" frameborder=\"0\"></iframe>"},
    {"embed", core::EmmetSyntax::html, "<embed src=\"‹›\" type=\"\">"},
    {"object", core::EmmetSyntax::html, "<object data=\"‹›\" type=\"\"></object>"},
    {"area", core::EmmetSyntax::html, "<area shape=\"‹›\" coords=\"\" href=\"\" alt=\"\">"},
    {"form", core::EmmetSyntax::html, "<form action=\"‹›\"></form>"},
    {"form:post", core::EmmetSyntax::html, "<form action=\"‹›\" method=\"post\"></form>"},
    {"label", core::EmmetSyntax::html, "<label for=\"‹›\"></label>"},
    {"input:hidden", core::EmmetSyntax::html, "<input type=\"hidden\" name=\"‹›\">"},
    {"input:email", core::EmmetSyntax::html, "<input type=\"email\" name=\"‹›\" id=\"\">"},
    {"input:password", core::EmmetSyntax::html, "<input type=\"password\" name=\"‹›\" id=\"\">"},
    {"input:checkbox", core::EmmetSyntax::html, "<input type=\"checkbox\" name=\"‹›\" id=\"\">"},
    {"input:radio", core::EmmetSyntax::html, "<input type=\"radio\" name=\"‹›\" id=\"\">"},
    {"input:file", core::EmmetSyntax::html, "<input type=\"file\" name=\"‹›\" id=\"\">"},
    {"input:submit", core::EmmetSyntax::html, "<input type=\"submit\" value=\"‹›\">"},
    {"input:image", core::EmmetSyntax::html, "<input type=\"image\" src=\"‹›\" alt=\"\">"},
    {"input:button", core::EmmetSyntax::html, "<input type=\"button\" value=\"‹›\">"},
    {"input:reset", core::EmmetSyntax::html, "<input type=\"reset\" value=\"‹›\">"},
    {"select", core::EmmetSyntax::html, "<select name=\"‹›\" id=\"\"></select>"},
    {"opt", core::EmmetSyntax::html, "<option value=\"‹›\"></option>"},
    {"textarea", core::EmmetSyntax::html, "<textarea name=\"‹›\" id=\"\"></textarea>"},
    {"video", core::EmmetSyntax::html, "<video src=\"‹›\"></video>"},
    {"audio", core::EmmetSyntax::html, "<audio src=\"‹›\"></audio>"},
    {"btn", core::EmmetSyntax::html, "<button>‹›</button>"},
    {"btn:s", core::EmmetSyntax::html, "<button type=\"submit\">‹›</button>"},
    {"button:reset", core::EmmetSyntax::html, "<button type=\"reset\">‹›</button>"},
    {"bq", core::EmmetSyntax::html, "<blockquote>‹›</blockquote>"},
    {"sect", core::EmmetSyntax::html, "<section>‹›</section>"},
    {"art", core::EmmetSyntax::html, "<article>‹›</article>"},
    {"hdr", core::EmmetSyntax::html, "<header>‹›</header>"},
    {"ftr", core::EmmetSyntax::html, "<footer>‹›</footer>"},
    {"mn", core::EmmetSyntax::html, "<main>‹›</main>"},
    {"str", core::EmmetSyntax::html, "<strong>‹›</strong>"},
    {"tarea", core::EmmetSyntax::html, "<textarea name=\"‹›\" id=\"\"></textarea>"},
    {"time", core::EmmetSyntax::html, "<time datetime=\"‹›\"></time>"},
    {"c", core::EmmetSyntax::html, "<!-- ‹› -->"},
    {"!!!", core::EmmetSyntax::html, "<!DOCTYPE html>‹›"},
    {"!>p", core::EmmetSyntax::html, "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta name=\"viewport\" content=\"width=‹device-width›, initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t<p></p>\n</body>\n</html>"},
    {"form>label+input:text", core::EmmetSyntax::html, "<form action=\"‹›\"><label for=\"\"></label><input type=\"text\" name=\"\" id=\"\"></form>"},
    {"select>option*2", core::EmmetSyntax::html, "<select name=\"‹›\" id=\"\">\n\t<option value=\"\"></option>\n\t<option value=\"\"></option>\n</select>"},
    {"table>tr*2>td*2", core::EmmetSyntax::html, "<table>\n\t<tr>\n\t\t<td>‹›</td>\n\t\t<td></td>\n\t</tr>\n\t<tr>\n\t\t<td></td>\n\t\t<td></td>\n\t</tr>\n</table>"},
    {"section>header+main+footer", core::EmmetSyntax::html, "<section>\n\t<header>‹›</header>\n\t<main></main>\n\t<footer></footer>\n</section>"},
    {"ul>li*3>a", core::EmmetSyntax::html, "<ul>\n\t<li><a href=\"‹›\"></a></li>\n\t<li><a href=\"\"></a></li>\n\t<li><a href=\"\"></a></li>\n</ul>"},
    {"img*2", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\"><img src=\"\" alt=\"\">"},
    {"wbr", core::EmmetSyntax::html, "<wbr>‹›</wbr>"},
    {"a>img", core::EmmetSyntax::html, "<a href=\"‹›\"><img src=\"\" alt=\"\"></a>"},
    {"p>br+br+br", core::EmmetSyntax::html, "<p>\n\t<br>\n\t<br>\n\t<br>\n</p>‹›"},
    {"div>{text}+span", core::EmmetSyntax::html, "<div>text<span>‹›</span></div>"},
    {"img.x[alt=y]", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"y\" class=\"x\">"},
    {"a:link", core::EmmetSyntax::html, "<a href=\"http://‹›\"></a>"},
    {"a:tel", core::EmmetSyntax::html, "<a href=\"tel:+‹›\"></a>"},
    {"meta:kw", core::EmmetSyntax::html, "<meta name=\"keywords\" content=\"‹›\">"},
    {"meta:desc", core::EmmetSyntax::html, "<meta name=\"description\" content=\"‹›\">"},
    {"meta:compat", core::EmmetSyntax::html, "<meta http-equiv=\"X-UA-Compatible\" content=\"‹IE=7›\">"},
    {"form:get", core::EmmetSyntax::html, "<form action=\"‹›\" method=\"get\"></form>"},
    {"input:url", core::EmmetSyntax::html, "<input type=\"url\" name=\"‹›\" id=\"\">"},
    {"input:search", core::EmmetSyntax::html, "<input type=\"search\" name=\"‹›\" id=\"\">"},
    {"input:date", core::EmmetSyntax::html, "<input type=\"date\" name=\"‹›\" id=\"\">"},
    {"input:time", core::EmmetSyntax::html, "<input type=\"time\" name=\"‹›\" id=\"\">"},
    {"input:tel", core::EmmetSyntax::html, "<input type=\"tel\" name=\"‹›\" id=\"\">"},
    {"input:number", core::EmmetSyntax::html, "<input type=\"number\" name=\"‹›\" id=\"\">"},
    {"input:range", core::EmmetSyntax::html, "<input type=\"range\" name=\"‹›\" id=\"\">"},
    {"input:h", core::EmmetSyntax::html, "<input type=\"hidden\" name=\"‹›\">"},
    {"input:t", core::EmmetSyntax::html, "<input type=\"text\" name=\"‹›\" id=\"\">"},
    {"input:p", core::EmmetSyntax::html, "<input type=\"password\" name=\"‹›\" id=\"\">"},
    {"input:c", core::EmmetSyntax::html, "<input type=\"checkbox\" name=\"‹›\" id=\"\">"},
    {"input:r", core::EmmetSyntax::html, "<input type=\"radio\" name=\"‹›\" id=\"\">"},
    {"input:f", core::EmmetSyntax::html, "<input type=\"file\" name=\"‹›\" id=\"\">"},
    {"input:s", core::EmmetSyntax::html, "<input type=\"submit\" value=\"‹›\">"},
    {"input:i", core::EmmetSyntax::html, "<input type=\"image\" src=\"‹›\" alt=\"\">"},
    {"input:b", core::EmmetSyntax::html, "<input type=\"button\" value=\"‹›\">"},
    {"input:btn", core::EmmetSyntax::html, "<input type=\"button\" value=\"‹›\">"},
    {"src", core::EmmetSyntax::html, "<source>‹›"},
    {"col", core::EmmetSyntax::html, "<col>‹›"},
    {"param", core::EmmetSyntax::html, "<param name=\"‹›\" value=\"\">"},
    {"map", core::EmmetSyntax::html, "<map name=\"‹›\"></map>"},
    {"btn:r", core::EmmetSyntax::html, "<button type=\"reset\">‹›</button>"},
    {"btn:b", core::EmmetSyntax::html, "<button type=\"button\">‹›</button>"},
    {"button:s", core::EmmetSyntax::html, "<button type=\"submit\">‹›</button>"},
    {"button:submit", core::EmmetSyntax::html, "<button type=\"submit\">‹›</button>"},
    {"button:r", core::EmmetSyntax::html, "<button type=\"reset\">‹›</button>"},
    {"button:b", core::EmmetSyntax::html, "<button type=\"button\">‹›</button>"},
    {"button:button", core::EmmetSyntax::html, "<button type=\"button\">‹›</button>"},
    {"option", core::EmmetSyntax::html, "<option value=\"‹›\"></option>"},
    {"fig", core::EmmetSyntax::html, "<figure>‹›</figure>"},
    {"figc", core::EmmetSyntax::html, "<figcaption>‹›</figcaption>"},
    {"pic", core::EmmetSyntax::html, "<picture>‹›</picture>"},
    {"ifr", core::EmmetSyntax::html, "<iframe src=\"‹›\" frameborder=\"0\"></iframe>"},
    {"emb", core::EmmetSyntax::html, "<embed src=\"‹›\" type=\"\">"},
    {"obj", core::EmmetSyntax::html, "<object data=\"‹›\" type=\"\"></object>"},
    {"cap", core::EmmetSyntax::html, "<caption>‹›</caption>"},
    {"colg", core::EmmetSyntax::html, "<colgroup>‹›</colgroup>"},
    {"fst", core::EmmetSyntax::html, "<fieldset>‹›</fieldset>"},
    {"optg", core::EmmetSyntax::html, "<optgroup>‹›</optgroup>"},
    {"leg", core::EmmetSyntax::html, "<legend>‹›</legend>"},
    {"adr", core::EmmetSyntax::html, "<address>‹›</address>"},
    {"dlg", core::EmmetSyntax::html, "<dialog>‹›</dialog>"},
    {"prog", core::EmmetSyntax::html, "<progress>‹›</progress>"},
    {"tem", core::EmmetSyntax::html, "<template>‹›</template>"},
    {"fset", core::EmmetSyntax::html, "<fieldset>‹›</fieldset>"},
    {"datal", core::EmmetSyntax::html, "<datalist>‹›</datalist>"},
    {"out", core::EmmetSyntax::html, "<output>‹›</output>"},
    {"det", core::EmmetSyntax::html, "<details>‹›</details>"},
    {"sum", core::EmmetSyntax::html, "<summary>‹›</summary>"},
    {"data", core::EmmetSyntax::html, "<data value=\"‹›\"></data>"},
    {"meter", core::EmmetSyntax::html, "<meter value=\"‹›\"></meter>"},
    {"doc", core::EmmetSyntax::html, "<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta name=\"viewport\" content=\"width=‹device-width›, initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t\n</body>\n</html>"},
    {"br", core::EmmetSyntax::xml, "<br/>‹›"},
    {"img", core::EmmetSyntax::xml, "<img src=\"‹›\" alt=\"\"/>"},
    {"item>sub*2", core::EmmetSyntax::xml, "<item><sub>‹›</sub><sub></sub></item>"},
    {"ul>.x", core::EmmetSyntax::xml, "<ul>\n\t<li class=\"x\">‹›</li>\n</ul>"},
}};

// 字下げ・基準の字下げ・改行を変えた上流の出力（output.indent・output.baseIndent・output.newline）。
using LayoutCase = std::tuple<std::string_view, core::EmmetSyntax, std::string_view,
                              std::string_view, std::string_view, std::string_view>;

constexpr std::array<LayoutCase, 3> layout_cases{{
    {"ul>li*2", core::EmmetSyntax::html, "<ul>\r\n      <li>‹›</li>\r\n      <li></li>\r\n  </ul>", "    ", "  ", "\r\n"},
    {"!", core::EmmetSyntax::html, "<!DOCTYPE html>\r\n\t<html lang=\"en\">\r\n\t<head>\r\n\t  <meta charset=\"UTF-8\">\r\n\t  <meta name=\"viewport\" content=\"width=‹device-width›, initial-scale=1.0\">\r\n\t  <title>Document</title>\r\n\t</head>\r\n\t<body>\r\n\t  \r\n\t</body>\r\n\t</html>", "  ", "\t", "\r\n"},
    {"div>p>span+div", core::EmmetSyntax::html, "<div>\n\t\t<p>\n\t\t\t\t<span>‹›</span>\n\t\t\t\t<div></div>\n\t\t</p>\n</div>", "\t\t", "", "\n"},
}};

// 行頭からキャレットまでの文字 → 省略記法の始まり（上流の extract の start）。
using ExtractCase = std::tuple<std::string_view, std::optional<std::size_t>>;

const std::array<ExtractCase, 24> extract_cases{{
    {"hello ul>li", 6U},
    {"<div>ul>li*2", 5U},
    {"foo bar", 4U},
    {"x a[title=\"a b\"]", 2U},
    {"p{hello world}", 0U},
    {"  .a", 2U},
    {"text.", 0U},
    {"a)", std::nullopt},
    {"(a", 1U},
    {"foo,ul", 4U},
    {"ul>li ", std::nullopt},
    {"", std::nullopt},
    {"a=b", 2U},
    {"ul'li", 3U},
    {"</p>div", 4U},
    {"<br/>p", 5U},
    {">ul", 1U},
    {"+a*2", 1U},
    {"\tnav>ul>li*3>a{Item $}", 1U},
    {"日本語ul>li", 9U},
    {"a[x=]y]", std::nullopt},
    {"p{a}b}", std::nullopt},
    {"div>(p+p)*2", 0U},
    {"say: hi.there", 5U},
}};

[[nodiscard]] std::string marked(const core::EmmetExpansion &expansion)
{
    std::string text = expansion.text;
    text.insert(expansion.jump_end, jump_close);
    text.insert(expansion.jump_begin, jump_open);
    return text;
}

[[nodiscard]] std::optional<std::string> expanded(const core::EmmetRequest &request)
{
    const auto expansion = core::emmet_expanded(request);
    return expansion.has_value() ? std::optional{marked(expansion.value())} : std::nullopt;
}

void verify_upstream_cases()
{
    for (const auto &[abbreviation, syntax, expected] : upstream_cases)
    {
        const auto text = expanded(core::EmmetRequest{abbreviation, syntax, "\t", "", "\n"});
        expect(text.has_value() && text.value() == expected,
               "the expansion matches the upstream emmet output and its first tab stop");
    }
}

void verify_layout_cases()
{
    for (const auto &[abbreviation, syntax, expected, indent, base, newline] : layout_cases)
    {
        const auto text = expanded(core::EmmetRequest{abbreviation, syntax, indent, base, newline});
        expect(text.has_value() && text.value() == expected,
               "the indent unit, the base indent and the newline follow the request");
    }
}

void verify_extract_cases()
{
    for (const auto &[before, start] : extract_cases)
    {
        expect(core::emmet_abbreviation_start(before) == start,
               "the abbreviation starts where the upstream extract finds it");
    }
}

[[nodiscard]] std::optional<core::EmmetFailure> failure_of(std::string_view abbreviation)
{
    const auto expansion =
        core::emmet_expanded(core::EmmetRequest{abbreviation, core::EmmetSyntax::html, "\t", "", "\n"});
    return expansion.has_value() ? std::nullopt : std::optional{expansion.error()};
}

// 読めない列（上流でも誤り: `div)` `*3`）と上限（要素の数・深さ・長さ・決定 1）。
void verify_failures()
{
    for (const std::string_view abbreviation : {"div)", "*3", "a[b", "p{x", "", "()", "a b", "a[x='y]"})
    {
        expect(failure_of(abbreviation) == core::EmmetFailure::unreadable,
               "an abbreviation that does not read is refused as unreadable");
    }
    expect(failure_of("div*10001") == core::EmmetFailure::too_large &&
               failure_of("ul*100>li*101") == core::EmmetFailure::too_large &&
               !failure_of("div*10000").has_value(),
           "more elements than the limit are refused as too large");
    std::string deep;
    for (std::size_t level = 0; level < core::emmet_depth_limit + 1; ++level)
    {
        deep += "a>";
    }
    expect(failure_of(deep + "b") == core::EmmetFailure::too_large,
           "nesting deeper than the limit is refused as too large");
    expect(failure_of(std::string(core::emmet_abbreviation_limit + 1, 'a')) ==
               core::EmmetFailure::too_large,
           "an abbreviation longer than the limit is refused as too large");
}

constexpr std::string_view html_path = "C:\\work\\page.html";
constexpr std::string_view xml_path = "C:\\work\\data.xml";
constexpr std::string_view text_path = "C:\\work\\note.txt";

[[nodiscard]] core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

void open_at(Editing &editing, std::string_view path, std::string body)
{
    editing.files().hold_at(std::string(path), Bytes{std::move(body)});
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    applied(editing.controller(), app::OpenDocument{path_of(path)});
}

[[nodiscard]] std::string saved(Editing &editing, std::string_view path)
{
    applied(editing.controller(),
            app::SaveDocument{path_of(path), core::TextEncoding::utf8});
    return editing.files().written();
}

[[nodiscard]] std::string notice(Editing &editing)
{
    const auto &message = editing.controller().frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

// 決定 4・5: 通常モードはキャレットの左を 1 回の編集で置き換え、最初の跳び先（空の要素の中）へ移る。
// undo 1 回で省略記法に戻る。
void verify_ordinary_expansion()
{
    Editing editing;
    open_at(editing, html_path, "\n");
    auto &controller = editing.controller();
    applied(controller, app::InsertText{"ul>li*2"});
    applied(controller, app::ExpandAbbreviation{});
    applied(controller, app::InsertText{"x"});
    expect(saved(editing, html_path) == "<ul>\n\t<li>x</li>\n\t<li></li>\n</ul>\n",
           "the abbreviation becomes the HTML and the caret stops inside the first empty element");
    applied(controller, app::HistoryAction{core::HistoryDirection::undo});
    // applied は見えている行を | で繋ぐ（本文 "ul>li*2\n" は 2 行）。
    expect(applied(controller, app::HistoryAction{core::HistoryDirection::undo}) == "ul>li*2|",
           "one undo brings the abbreviation back");
}

// 決定 5: 仮の値は選んだ形になり、打てば置き換わる。跳び先の無い展開は終わりに移る。
void verify_placeholder_and_end()
{
    Editing editing;
    open_at(editing, html_path, "\n");
    auto &controller = editing.controller();
    applied(controller, app::InsertText{"input"});
    applied(controller, app::ExpandAbbreviation{});
    applied(controller, app::InsertText{"email"});
    expect(saved(editing, html_path) == "<input type=\"email\">\n",
           "the placeholder is selected, so typing replaces it");
    Editing ending;
    open_at(ending, xml_path, "\n");
    applied(ending.controller(), app::InsertText{"br"});
    applied(ending.controller(), app::ExpandAbbreviation{});
    applied(ending.controller(), app::InsertText{"x"});
    expect(saved(ending, xml_path) == "<br/>x\n",
           "XML closes an empty element with /> and an expansion without a tab stop ends the caret "
           "after it");
}

// 決定 4: 行の字下げを継ぎ、1 段は Vim の字下げの値、改行は文書の形。Vim の INSERT でも展開する。
void verify_vim_insert_layout()
{
    Editing editing;
    open_at(editing, html_path, "  <div>ul>li\r\n");
    auto &controller = editing.controller();
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(run_ex(controller, "set sw=2 et"));
    vim_replay(controller, "A");
    applied(controller, app::ExpandAbbreviation{});
    vim_replay(controller, "x<Esc>");
    expect(saved(editing, html_path) == "  <div><ul>\r\n    <li>x</li>\r\n  </ul>\r\n",
           "the expansion keeps the line's indent, indents by shiftwidth and uses the document's "
           "newline");
}

// 決定 6・7: 断る道は本文を変えずに 1 行知らせる（保存は知らせを置き換えるので、知らせを先に読む）。
void verify_refusals()
{
    Editing vim;
    open_at(vim, html_path, "ul>li\n");
    applied(vim.controller(), app::SelectEditMode{core::EditMode::vim});
    vim_replay(vim.controller(), "d");
    applied(vim.controller(), app::ExpandAbbreviation{});
    expect(vim_body(vim.controller().frame()) == "ul>li\n" &&
               notice(vim) == "INSERT モードで選んでください" &&
               !vim.controller().vim_state().pending.has_value(),
           "Vim NORMAL expands nothing, cancels the pending operator and says so in one line");
    Editing selected;
    open_at(selected, html_path, "\n");
    applied(selected.controller(), app::InsertText{"ul>li"});
    applied(selected.controller(), app::SelectAll{});
    applied(selected.controller(), app::ExpandAbbreviation{});
    expect(notice(selected) == "選択を外してから展開してください" &&
               saved(selected, html_path) == "ul>li\n",
           "a selection is refused in stage 1");
    Editing plain;
    open_at(plain, text_path, "\n");
    applied(plain.controller(), app::InsertText{"ul>li"});
    applied(plain.controller(), app::ExpandAbbreviation{});
    expect(notice(plain) == "この言語では Emmet の省略記法を展開できません" &&
               saved(plain, text_path) == "ul>li\n",
           "a language outside the table is refused");
    Editing unreadable;
    open_at(unreadable, html_path, "\n");
    applied(unreadable.controller(), app::InsertText{"div) "});
    applied(unreadable.controller(), app::ExpandAbbreviation{});
    expect(notice(unreadable) == "キャレットの左に展開できる省略記法がありません" &&
               saved(unreadable, html_path) == "div) \n",
           "nothing to expand left of the caret is said in one line");
}
} // namespace

void verify_emmet_contracts()
{
    verify_upstream_cases();
    verify_layout_cases();
    verify_extract_cases();
    verify_failures();
    verify_ordinary_expansion();
    verify_placeholder_and_end();
    verify_vim_insert_layout();
    verify_refusals();
}
} // namespace nenenib::tests
