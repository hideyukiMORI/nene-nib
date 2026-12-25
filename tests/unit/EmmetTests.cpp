// scope `--emmet` の契約（#2138・ADR 0201）。省略記法の展開は core の emmet_expanded の 1 本で、期
// 待値は上流の emmet（emmetio/emmet 2.4.11・MIT・VS Code に入っているもの）の expand の出力を写した
// 物（D:/NeNeNib/scripts/20261205/emmet-expectations.mjs で上流に打って作った・最初の跳び先を ‹ ›
// で囲む・跳び先の無い展開は終わりに ‹›）。切り出しの期待値は上流の extract（lookAhead なし）の答え
// （位置はバイト）。controller の道は通常モードと Vim の INSERT で 1 回の編集にし、ほかは 1 行知ら
// せる。
#include "Editing.hpp"
#include "EmmetExpand.hpp"
#include "EmmetExtract.hpp"
#include "EmmetParse.hpp"
#include "EmmetRender.hpp"
#include "EmmetRequest.hpp"
#include "EmmetSnippets.hpp"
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
#include <span>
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

constexpr std::array<UpstreamCase, 225> upstream_cases{{
    {"ul>li.item*3", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"item\">‹›</li>\n\t<li class=\"item\"></li>\n\t<li "
     "class=\"item\"></li>\n</ul>"},
    {"a", core::EmmetSyntax::html, "<a href=\"‹›\"></a>"},
    {"img", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\">"},
    {"br", core::EmmetSyntax::html, "<br>‹›"},
    {"input", core::EmmetSyntax::html, "<input type=\"‹text›\">"},
    {"inp", core::EmmetSyntax::html, "<input type=\"‹text›\" name=\"\" id=\"\">"},
    {"input:text", core::EmmetSyntax::html, "<input type=\"text\" name=\"‹›\" id=\"\">"},
    {"!", core::EmmetSyntax::html,
     "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta "
     "name=\"viewport\" content=\"width=‹device-width›, "
     "initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t\n</body>\n</html>"},
    {"html:5", core::EmmetSyntax::html,
     "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta "
     "name=\"viewport\" content=\"width=‹device-width›, "
     "initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t\n</body>\n</html>"},
    {".a", core::EmmetSyntax::html, "<div class=\"a\">‹›</div>"},
    {"ul>.a", core::EmmetSyntax::html, "<ul>\n\t<li class=\"a\">‹›</li>\n</ul>"},
    {"div>p+p^span", core::EmmetSyntax::html,
     "<div>\n\t<p>‹›</p>\n\t<p></p>\n</div>\n<span></span>"},
    {"a*2", core::EmmetSyntax::html, "<a href=\"‹›\"></a><a href=\"\"></a>"},
    {"a*3", core::EmmetSyntax::html, "<a href=\"‹›\"></a>\n<a href=\"\"></a>\n<a href=\"\"></a>"},
    {"span+span", core::EmmetSyntax::html, "<span>‹›</span><span></span>"},
    {"p{hi}", core::EmmetSyntax::html, "<p>hi</p>‹›"},
    {"li.item$*3", core::EmmetSyntax::html,
     "<li class=\"item1\">‹›</li>\n<li class=\"item2\"></li>\n<li class=\"item3\"></li>"},
    {"li.item$$*3", core::EmmetSyntax::html,
     "<li class=\"item01\">‹›</li>\n<li class=\"item02\"></li>\n<li class=\"item03\"></li>"},
    {"#x.a.b[title=t data-x]", core::EmmetSyntax::html,
     "<div id=\"x\" class=\"a b\" title=\"t\" data-x=\"‹›\"></div>"},
    {"(div>p)+footer", core::EmmetSyntax::html, "<div>\n\t<p>‹›</p>\n</div>\n<footer></footer>"},
    {"link:css", core::EmmetSyntax::html, "<link rel=\"stylesheet\" href=\"‹style›.css\">"},
    {"script:src", core::EmmetSyntax::html, "<script src=\"‹›\"></script>"},
    {"table>.r>.c", core::EmmetSyntax::html,
     "<table>\n\t<tr class=\"r\">\n\t\t<td class=\"c\">‹›</td>\n\t</tr>\n</table>"},
    {"select>.o", core::EmmetSyntax::html,
     "<select name=\"‹›\" id=\"\">\n\t<option class=\"o\"></option>\n</select>"},
    {"em>.x", core::EmmetSyntax::html, "<em><span class=\"x\">‹›</span></em>"},
    {"p>a", core::EmmetSyntax::html, "<p><a href=\"‹›\"></a></p>"},
    {"div>a+div", core::EmmetSyntax::html, "<div>\n\t<a href=\"‹›\"></a>\n\t<div></div>\n</div>"},
    {"ul*2>li.x$", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"x1\">‹›</li>\n</ul>\n<ul>\n\t<li class=\"x2\"></li>\n</ul>"},
    {"li$", core::EmmetSyntax::html, "<li1>‹›</li1>"},
    {"(a)>b", core::EmmetSyntax::html, "<a href=\"‹›\"></a><b></b>"},
    {"div[title=\"\"]", core::EmmetSyntax::html, "<div title=\"\">‹›</div>"},
    {"div[disabled]", core::EmmetSyntax::html, "<div disabled=\"disabled\">‹›</div>"},
    {"input[disabled]", core::EmmetSyntax::html, "<input type=\"‹text›\" disabled=\"disabled\">"},
    {"h$*3", core::EmmetSyntax::html, "<h1>‹›</h1>\n<h2></h2>\n<h3></h3>"},
    {"div^p", core::EmmetSyntax::html, "<div>‹›</div>\n<p></p>"},
    {"p>span^^div", core::EmmetSyntax::html, "<p><span>‹›</span></p>\n<div></div>"},
    {"a{text}", core::EmmetSyntax::html, "<a href=\"‹›\">text</a>"},
    {"ul>li*2>a", core::EmmetSyntax::html,
     "<ul>\n\t<li><a href=\"‹›\"></a></li>\n\t<li><a href=\"\"></a></li>\n</ul>"},
    {"div+", core::EmmetSyntax::html, "<div>‹›</div>"},
    {"div>", core::EmmetSyntax::html, "<div>‹›</div>"},
    {".", core::EmmetSyntax::html, "<div class=\"‹›\"></div>"},
    {"br/", core::EmmetSyntax::html, "<br>‹›"},
    {"div/", core::EmmetSyntax::html, "<div>‹›"},
    {"{text}", core::EmmetSyntax::html, "text‹›"},
    {"{a}+{b}", core::EmmetSyntax::html, "a\nb‹›"},
    {"p{x}+p{y}", core::EmmetSyntax::html, "<p>x</p>\n<p>y</p>‹›"},
    {"nav>ul>li*3>a{Item $}", core::EmmetSyntax::html,
     "<nav>\n\t<ul>\n\t\t<li><a href=\"‹›\">Item 1</a></li>\n\t\t<li><a href=\"\">Item "
     "2</a></li>\n\t\t<li><a href=\"\">Item 3</a></li>\n\t</ul>\n</nav>"},
    {"b+i+u", core::EmmetSyntax::html, "<b>‹›</b>\n<i></i>\n<u></u>"},
    {"(li>a)*2", core::EmmetSyntax::html,
     "<li><a href=\"‹›\"></a></li>\n<li><a href=\"\"></a></li>"},
    {"div>(header>h1)+main", core::EmmetSyntax::html,
     "<div>\n\t<header>\n\t\t<h1>‹›</h1>\n\t</header>\n\t<main></main>\n</div>"},
    {"ul>(li>a)*2+li", core::EmmetSyntax::html,
     "<ul>\n\t<li><a href=\"‹›\"></a></li>\n\t<li><a href=\"\"></a></li>\n\t<li></li>\n</ul>"},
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
    {"a:blank", core::EmmetSyntax::html,
     "<a href=\"http://‹›\" target=\"_blank\" rel=\"noopener noreferrer\"></a>"},
    {"a:mail", core::EmmetSyntax::html, "<a href=\"mailto:‹›\"></a>"},
    {"abbr", core::EmmetSyntax::html, "<abbr title=\"‹›\"></abbr>"},
    {"base", core::EmmetSyntax::html, "<base href=\"‹›\">"},
    {"hr", core::EmmetSyntax::html, "<hr>‹›"},
    {"link", core::EmmetSyntax::html, "<link rel=\"stylesheet\" href=\"‹›\">"},
    {"link:favicon", core::EmmetSyntax::html,
     "<link rel=\"shortcut icon\" href=\"‹favicon.ico›\" type=\"image/x-icon\">"},
    {"meta", core::EmmetSyntax::html, "<meta>‹›"},
    {"meta:utf", core::EmmetSyntax::html,
     "<meta http-equiv=\"Content-Type\" content=\"text/html;charset=UTF-8\">‹›"},
    {"meta:vp", core::EmmetSyntax::html,
     "<meta name=\"viewport\" content=\"width=‹device-width›, initial-scale=1.0\">"},
    {"meta:edge", core::EmmetSyntax::html,
     "<meta http-equiv=\"X-UA-Compatible\" content=\"‹ie=edge›\">"},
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
    {"!>p", core::EmmetSyntax::html,
     "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta "
     "name=\"viewport\" content=\"width=‹device-width›, "
     "initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t<p></p>\n</body>\n</"
     "html>"},
    {"form>label+input:text", core::EmmetSyntax::html,
     "<form action=\"‹›\"><label for=\"\"></label><input type=\"text\" name=\"\" id=\"\"></form>"},
    {"select>option*2", core::EmmetSyntax::html,
     "<select name=\"‹›\" id=\"\">\n\t<option value=\"\"></option>\n\t<option "
     "value=\"\"></option>\n</select>"},
    {"table>tr*2>td*2", core::EmmetSyntax::html,
     "<table>\n\t<tr>\n\t\t<td>‹›</td>\n\t\t<td></td>\n\t</tr>\n\t<tr>\n\t\t<td></td>\n\t\t<td></"
     "td>\n\t</tr>\n</table>"},
    {"section>header+main+footer", core::EmmetSyntax::html,
     "<section>\n\t<header>‹›</header>\n\t<main></main>\n\t<footer></footer>\n</section>"},
    {"ul>li*3>a", core::EmmetSyntax::html,
     "<ul>\n\t<li><a href=\"‹›\"></a></li>\n\t<li><a href=\"\"></a></li>\n\t<li><a "
     "href=\"\"></a></li>\n</ul>"},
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
    {"meta:compat", core::EmmetSyntax::html,
     "<meta http-equiv=\"X-UA-Compatible\" content=\"‹IE=7›\">"},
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
    {"doc", core::EmmetSyntax::html,
     "<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta name=\"viewport\" "
     "content=\"width=‹device-width›, "
     "initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t\n</body>\n</html>"},
    {"br", core::EmmetSyntax::xml, "<br/>‹›"},
    {"img", core::EmmetSyntax::xml, "<img src=\"‹›\" alt=\"\"/>"},
    {"item>sub*2", core::EmmetSyntax::xml, "<item><sub>‹›</sub><sub></sub></item>"},
    {"ul>.x", core::EmmetSyntax::xml, "<ul>\n\t<li class=\"x\">‹›</li>\n</ul>"},
    {"{a}+{b}", core::EmmetSyntax::html, "a\nb‹›"},
    {"{a}+{b}+{c}", core::EmmetSyntax::html, "a\nb\nc‹›"},
    {"p>span>div", core::EmmetSyntax::html, "<p>\n\t<span>\n\t\t<div>‹›</div>\n\t</span>\n</p>"},
    {"p{${1:{x}}}", core::EmmetSyntax::html, "<p>‹{x}›</p>"},
    {"p{${1}a:b}", core::EmmetSyntax::html, "<p>‹›a:b</p>"},
    {"p{a$}", core::EmmetSyntax::html, "<p>a1</p>‹›"},
    {"div{<p>x</p>}", core::EmmetSyntax::html, "<div>\n\t<p>x</p>\n</div>‹›"},
    {"div{<b>x</b>}", core::EmmetSyntax::html, "<div><b>x</b></div>‹›"},
    {"div{<abc}", core::EmmetSyntax::html, "<div><abc</div>‹›"},
    {"div{<>x}", core::EmmetSyntax::html, "<div><>x</div>‹›"},
    {"br>span", core::EmmetSyntax::html, "<br><span>‹›</span></br>"},
    {"br{x}", core::EmmetSyntax::html, "<br>x</br>‹›"},
    {"div+span+span", core::EmmetSyntax::html, "<div>‹›</div>\n<span></span><span></span>"},
    {"span+span+div", core::EmmetSyntax::html, "<span>‹›</span><span></span>\n<div></div>"},
    {"{a\nb}", core::EmmetSyntax::html, "a\nb‹›"},
    {"my_tag", core::EmmetSyntax::html, "<my_tag>‹›</my_tag>"},
    {"a[x=1\ty=2]", core::EmmetSyntax::html, "<a href=\"‹›\" x=\"1\" y=\"2\"></a>"},
    {"a[\tx]", core::EmmetSyntax::html, "<a href=\"‹›\" x=\"\"></a>"},
    {"a/", core::EmmetSyntax::html, "<a href=\"‹›\">"},
    {"div.a[class]", core::EmmetSyntax::html, "<div class=\"a\">‹›</div>"},
    {"div[class].a", core::EmmetSyntax::html, "<div class=\"a\">‹›</div>"},
    {"div[class=''].a", core::EmmetSyntax::html, "<div class=\"a\">‹›</div>"},
    {"SPAN+SPAN", core::EmmetSyntax::html, "<SPAN>‹›</SPAN><SPAN></SPAN>"},
    {"Br", core::EmmetSyntax::html, "<Br>‹›</Br>"},
    {"{${1:x}}+span", core::EmmetSyntax::html, "‹x›<span></span>"},
    {"{a$}+{b}", core::EmmetSyntax::html, "a1\nb‹›"},
    {"p{${1:a}${2:b}}", core::EmmetSyntax::html, "<p>‹a›b</p>"},
    {"p+{a}+{b}", core::EmmetSyntax::html, "<p>‹›</p>\na\nb"},
    {"div>{a}+{b}", core::EmmetSyntax::html, "<div>\n\ta\n\tb\n</div>‹›"},
    {"p+{a\nb}", core::EmmetSyntax::html, "<p>‹›</p>\na\nb"},
    {"p+{${1:x}}", core::EmmetSyntax::html, "<p>‹›</p>\nx"},
    {"p+{a\\$b}", core::EmmetSyntax::html, "<p>‹›</p>\na$b"},
    {"p+b1", core::EmmetSyntax::html, "<p>‹›</p>\n<b1></b1>"},
    {"p+{a}", core::EmmetSyntax::html, "<p>‹›</p>\na"},
    {"item/", core::EmmetSyntax::xml, "<item/>‹›"},
}};

// 逃がし `\x`（上流は `x` の字として読み、番号 `$` と `{ }` の数えから外す・列の終わりの `\` は捨て
// る）。期待値は上流の出力（同じ道具・入力は D:/NeNeNib/temp/2138-fixes/esc-final.txt）。
constexpr std::array<UpstreamCase, 23> escape_cases{{
    {"li*3>{\\$10}", core::EmmetSyntax::html, "<li>$10</li>\n<li>$10</li>\n<li>$10</li>‹›"},
    {"p{C:\\path}", core::EmmetSyntax::html, "<p>C:path</p>‹›"},
    {"a[title=a\\\"b]", core::EmmetSyntax::html, "<a href=\"‹›\" title=\"a\"b\"></a>"},
    {"p{a\\{b\\}c}", core::EmmetSyntax::html, "<p>a{b}c</p>‹›"},
    {"p{\\}}", core::EmmetSyntax::html, "<p>}</p>‹›"},
    {"p{x\\\\y}", core::EmmetSyntax::html, "<p>x\\y</p>‹›"},
    {"a[title=\"a\\\"b\"]", core::EmmetSyntax::html, "<a href=\"‹›\" title=\"a\"b\"></a>"},
    {"a[title='it\\'s']", core::EmmetSyntax::html, "<a href=\"‹›\" title=\"it's\"></a>"},
    {"a[x=\\]]", core::EmmetSyntax::html, "<a href=\"‹›\" x=\"]\"></a>"},
    {"a[x=\\{]", core::EmmetSyntax::html, "<a href=\"‹›\" x=\"{\"></a>"},
    {"a[x=a\\ b]", core::EmmetSyntax::html, "<a href=\"‹›\" x=\"a b\"></a>"},
    {"a[t=x\\$]*2", core::EmmetSyntax::html,
     "<a href=\"‹›\" t=\"x$\"></a><a href=\"\" t=\"x$\"></a>"},
    {"li.i\\$*2", core::EmmetSyntax::html, "<li class=\"i$\">‹›</li>\n<li class=\"i$\"></li>"},
    {"p.a\\$b", core::EmmetSyntax::html, "<p class=\"a$b\">‹›</p>"},
    {"div\\.x", core::EmmetSyntax::html, "<div.x>‹›</div.x>"},
    {"a\\*3", core::EmmetSyntax::html, "<a*3>‹›</a*3>"},
    {"p{\\${1:x}}", core::EmmetSyntax::html, "<p>${1:x}</p>‹›"},
    {"span*2>{\\$$}", core::EmmetSyntax::html, "<span>$1</span><span>$2</span>‹›"},
    {"li*2>{a\\$$b}", core::EmmetSyntax::html, "<li>a$1b</li>\n<li>a$2b</li>‹›"},
    {"p\\", core::EmmetSyntax::html, "<p>‹›</p>"},
    {"ul>li\\", core::EmmetSyntax::html, "<ul>\n\t<li>‹›</li>\n</ul>"},
    {"a\\", core::EmmetSyntax::html, "<a href=\"‹›\"></a>"},
    {"\\", core::EmmetSyntax::html, "‹›"},
}};

// 番号の修飾（#2321 の段 2e）: `$@-` は逆順・`$@N` は N から・`$@-N` は逆順で N で終わる・`$@^` は
// 上った祖先の番号 × 回数を足す（上流の repeaterNumber）。回数 `*` を書いた節は `*1` `*0`
// でも自分の 番号を持ち、回数の無い所は修飾によらず 1。期待値は上流の出力（道具は
// D:/NeNeNib/scripts/20261222/emmet-2e-expectations.py・上流は D:/NeNeNib/temp/2321-2e の npm の
// emmet@2.4.11）。
constexpr std::array<UpstreamCase, 53> numbering_cases{{
    {"li.a$@-*3", core::EmmetSyntax::html,
     "<li class=\"a3\">‹›</li>\n<li class=\"a2\"></li>\n<li class=\"a1\"></li>"},
    {"li.a$@3*3", core::EmmetSyntax::html,
     "<li class=\"a3\">‹›</li>\n<li class=\"a4\"></li>\n<li class=\"a5\"></li>"},
    {"li.a$@-3*3", core::EmmetSyntax::html,
     "<li class=\"a5\">‹›</li>\n<li class=\"a4\"></li>\n<li class=\"a3\"></li>"},
    {"li.a$$@-*3", core::EmmetSyntax::html,
     "<li class=\"a03\">‹›</li>\n<li class=\"a02\"></li>\n<li class=\"a01\"></li>"},
    {"li.a$$$@5*2", core::EmmetSyntax::html,
     "<li class=\"a005\">‹›</li>\n<li class=\"a006\"></li>"},
    {"li{$@-}*3", core::EmmetSyntax::html, "<li>3</li>\n<li>2</li>\n<li>1</li>‹›"},
    {"h$@-*3", core::EmmetSyntax::html, "<h3>‹›</h3>\n<h2></h2>\n<h1></h1>"},
    {"p[x$@-=1]*2", core::EmmetSyntax::html, "<p x2=\"1\">‹›</p>\n<p x1=\"1\"></p>"},
    {"p[x=\"$@-\"]*2", core::EmmetSyntax::html, "<p x=\"2\">‹›</p>\n<p x=\"1\"></p>"},
    {"p[x='a$@3b']*2", core::EmmetSyntax::html, "<p x=\"a3b\">‹›</p>\n<p x=\"a4b\"></p>"},
    {"p#i$@2*2", core::EmmetSyntax::html, "<p id=\"i2\">‹›</p>\n<p id=\"i3\"></p>"},
    {"p.a$@0*2", core::EmmetSyntax::html, "<p class=\"a0\">‹›</p>\n<p class=\"a1\"></p>"},
    {"p.a$@-0*2", core::EmmetSyntax::html, "<p class=\"a1\">‹›</p>\n<p class=\"a0\"></p>"},
    {"p.a$@*2", core::EmmetSyntax::html, "<p class=\"a1\">‹›</p>\n<p class=\"a2\"></p>"},
    {"p.a$@x*2", core::EmmetSyntax::html, "<p class=\"a1x\">‹›</p>\n<p class=\"a2x\"></p>"},
    {"p.a$@--*2", core::EmmetSyntax::html, "<p class=\"a2-\">‹›</p>\n<p class=\"a1-\"></p>"},
    {"p.a$@-07*2", core::EmmetSyntax::html, "<p class=\"a8\">‹›</p>\n<p class=\"a7\"></p>"},
    {"p.a$$@-07*2", core::EmmetSyntax::html, "<p class=\"a08\">‹›</p>\n<p class=\"a07\"></p>"},
    {"p{$$@-10}*3", core::EmmetSyntax::html, "<p>12</p>\n<p>11</p>\n<p>10</p>‹›"},
    {"p.a$@-$$@2*3", core::EmmetSyntax::html,
     "<p class=\"a302\">‹›</p>\n<p class=\"a203\"></p>\n<p class=\"a104\"></p>"},
    {"p.$@-x*2", core::EmmetSyntax::html, "<p class=\"2x\">‹›</p>\n<p class=\"1x\"></p>"},
    {"p.a$@-*12", core::EmmetSyntax::html,
     "<p class=\"a12\">‹›</p>\n<p class=\"a11\"></p>\n<p class=\"a10\"></p>\n<p "
     "class=\"a9\"></p>\n<p class=\"a8\"></p>\n<p class=\"a7\"></p>\n<p class=\"a6\"></p>\n<p "
     "class=\"a5\"></p>\n<p class=\"a4\"></p>\n<p class=\"a3\"></p>\n<p class=\"a2\"></p>\n<p "
     "class=\"a1\"></p>"},
    {"ul*2>li.x$@-*2", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"x2\">‹›</li>\n\t<li class=\"x1\"></li>\n</ul>\n<ul>\n\t<li "
     "class=\"x2\"></li>\n\t<li class=\"x1\"></li>\n</ul>"},
    {"ul*2>li.x$@-", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"x2\">‹›</li>\n</ul>\n<ul>\n\t<li class=\"x1\"></li>\n</ul>"},
    {"ul*2>li.x$@-*3>b.y$@-", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"x3\"><b class=\"y3\">‹›</b></li>\n\t<li class=\"x2\"><b "
     "class=\"y2\"></b></li>\n\t<li class=\"x1\"><b class=\"y1\"></b></li>\n</ul>\n<ul>\n\t<li "
     "class=\"x3\"><b class=\"y3\"></b></li>\n\t<li class=\"x2\"><b class=\"y2\"></b></li>\n\t<li "
     "class=\"x1\"><b class=\"y1\"></b></li>\n</ul>"},
    {"ul*2>li.x$@-*3>span{$@-}", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"x3\"><span>3</span></li>\n\t<li class=\"x2\"><span>2</span></li>\n\t<li "
     "class=\"x1\"><span>1</span></li>\n</ul>\n<ul>\n\t<li class=\"x3\"><span>3</span></li>\n\t<li "
     "class=\"x2\"><span>2</span></li>\n\t<li class=\"x1\"><span>1</span></li>\n</ul>‹›"},
    {"ul*3>(li.a$@-+li.b$@2)", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"a3\">‹›</li>\n\t<li class=\"b2\"></li>\n</ul>\n<ul>\n\t<li "
     "class=\"a2\"></li>\n\t<li class=\"b3\"></li>\n</ul>\n<ul>\n\t<li class=\"a1\"></li>\n\t<li "
     "class=\"b4\"></li>\n</ul>"},
    {"ul>li*3>(span.a$@-)*2", core::EmmetSyntax::html,
     "<ul>\n\t<li><span class=\"a2\">‹›</span><span class=\"a1\"></span></li>\n\t<li><span "
     "class=\"a2\"></span><span class=\"a1\"></span></li>\n\t<li><span class=\"a2\"></span><span "
     "class=\"a1\"></span></li>\n</ul>"},
    {"(p.a$@-)*2", core::EmmetSyntax::html, "<p class=\"a2\">‹›</p>\n<p class=\"a1\"></p>"},
    {"p$@-*2>{x$@-}", core::EmmetSyntax::html, "<p2>x2</p2>\n<p1>x1</p1>‹›"},
    {"ul>li*3>a.$@-{$@2}", core::EmmetSyntax::html,
     "<ul>\n\t<li><a href=\"‹›\" class=\"3\">2</a></li>\n\t<li><a href=\"\" "
     "class=\"2\">3</a></li>\n\t<li><a href=\"\" class=\"1\">4</a></li>\n</ul>"},
    {"li$@-", core::EmmetSyntax::html, "<li1>‹›</li1>"},
    {"li$@5", core::EmmetSyntax::html, "<li1>‹›</li1>"},
    {"li.a$@-5", core::EmmetSyntax::html, "<li class=\"a1\">‹›</li>"},
    {"p.a$@", core::EmmetSyntax::html, "<p class=\"a1\">‹›</p>"},
    {"p.a$@-", core::EmmetSyntax::html, "<p class=\"a1\">‹›</p>"},
    {"li.a$@-*0", core::EmmetSyntax::html, "<li class=\"a1\">‹›</li>"},
    {"p.a$@0*0", core::EmmetSyntax::html, "<p class=\"a0\">‹›</p>"},
    {"ul*2>li.x$*1", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"x1\">‹›</li>\n</ul>\n<ul>\n\t<li class=\"x1\"></li>\n</ul>"},
    {"ul*2>li.x$@-*1", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"x1\">‹›</li>\n</ul>\n<ul>\n\t<li class=\"x1\"></li>\n</ul>"},
    {"p.a$@^*2", core::EmmetSyntax::html, "<p class=\"a1\">‹›</p>\n<p class=\"a2\"></p>"},
    {"ul*2>li.a$@^*2", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"a1\">‹›</li>\n\t<li class=\"a2\"></li>\n</ul>\n<ul>\n\t<li "
     "class=\"a3\"></li>\n\t<li class=\"a4\"></li>\n</ul>"},
    {"ul*2>li.a$@^-*2", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"a2\">‹›</li>\n\t<li class=\"a1\"></li>\n</ul>\n<ul>\n\t<li "
     "class=\"a4\"></li>\n\t<li class=\"a3\"></li>\n</ul>"},
    {"ul*2>li.a$@^3*2", core::EmmetSyntax::html,
     "<ul>\n\t<li class=\"a3\">‹›</li>\n\t<li class=\"a4\"></li>\n</ul>\n<ul>\n\t<li "
     "class=\"a5\"></li>\n\t<li class=\"a6\"></li>\n</ul>"},
    {"ul*2>li*2>span.a$@^^*2", core::EmmetSyntax::html,
     "<ul>\n\t<li><span class=\"a1\">‹›</span><span class=\"a2\"></span></li>\n\t<li><span "
     "class=\"a1\"></span><span class=\"a2\"></span></li>\n</ul>\n<ul>\n\t<li><span "
     "class=\"a3\"></span><span class=\"a4\"></span></li>\n\t<li><span class=\"a3\"></span><span "
     "class=\"a4\"></span></li>\n</ul>"},
    {"ul*2>li*2>span.a$@^*2", core::EmmetSyntax::html,
     "<ul>\n\t<li><span class=\"a1\">‹›</span><span class=\"a2\"></span></li>\n\t<li><span "
     "class=\"a3\"></span><span class=\"a4\"></span></li>\n</ul>\n<ul>\n\t<li><span "
     "class=\"a1\"></span><span class=\"a2\"></span></li>\n\t<li><span class=\"a3\"></span><span "
     "class=\"a4\"></span></li>\n</ul>"},
    {"p{\\$@-}*2", core::EmmetSyntax::html, "<p>$@-</p>\n<p>$@-</p>‹›"},
    {"p{$@-${1}}*2", core::EmmetSyntax::html, "<p>2‹›</p>\n<p>1</p>"},
    {"p{a@b$@2}*2", core::EmmetSyntax::html, "<p>a@b2</p>\n<p>a@b3</p>‹›"},
    {"p.a$@99999999999*2", core::EmmetSyntax::html,
     "<p class=\"a99999999999\">‹›</p>\n<p class=\"a100000000000\"></p>"},
    {"p.a$@999999999999999*2", core::EmmetSyntax::html,
     "<p class=\"a999999999999999\">‹›</p>\n<p class=\"a1000000000000000\"></p>"},
    {"p.a$@-999999999999999*2", core::EmmetSyntax::html,
     "<p class=\"a1000000000000000\">‹›</p>\n<p class=\"a999999999999999\"></p>"},
    {"p.a$@0000000000000000000003*2", core::EmmetSyntax::html,
     "<p class=\"a3\">‹›</p>\n<p class=\"a4\"></p>"},
}};

// `a{…}` の href（#2321 の段 2e）: 上流の `markup.href` は包む文字（段 2d の wrap の options.text）
// だけを見て、`{}` の文字からは href を埋めない（2.4.11 の convert の insertHref）。期待値は上の
// 道具で打った上流の出力で、`{}` の URL・メールの 4 形でも href は空のまま。
constexpr std::array<UpstreamCase, 19> href_cases{{
    {"a{http://x.com}", core::EmmetSyntax::html, "<a href=\"‹›\">http://x.com</a>"},
    {"a{https://x.com/a?b=1&c=2}", core::EmmetSyntax::html,
     "<a href=\"‹›\">https://x.com/a?b=1&c=2</a>"},
    {"a{www.x.com}", core::EmmetSyntax::html, "<a href=\"‹›\">www.x.com</a>"},
    {"a{mail@x.com}", core::EmmetSyntax::html, "<a href=\"‹›\">mail@x.com</a>"},
    {"a{ftp://x}", core::EmmetSyntax::html, "<a href=\"‹›\">ftp://x</a>"},
    {"a{//x}", core::EmmetSyntax::html, "<a href=\"‹›\">//x</a>"},
    {"a[href=x]{http://y}", core::EmmetSyntax::html, "<a href=\"x\">http://y</a>‹›"},
    {"a[href=x]{mail@y.z}", core::EmmetSyntax::html, "<a href=\"x\">mail@y.z</a>‹›"},
    {"a[href]{http://x}", core::EmmetSyntax::html, "<a href=\"‹›\">http://x</a>"},
    {"a{http://x\"<>&}", core::EmmetSyntax::html, "<a href=\"‹›\">http://x\"<>&</a>"},
    {"a{http://x\\{y\\}}", core::EmmetSyntax::html, "<a href=\"‹›\">http://x{y}</a>"},
    {"a{http://x\\$}", core::EmmetSyntax::html, "<a href=\"‹›\">http://x$</a>"},
    {"a:link{http://y}", core::EmmetSyntax::html, "<a href=\"http://‹›\">http://y</a>"},
    {"a:mail{a@b.c}", core::EmmetSyntax::html, "<a href=\"mailto:‹›\">a@b.c</a>"},
    {"a{http://x$}*2", core::EmmetSyntax::html,
     "<a href=\"‹›\">http://x1</a><a href=\"\">http://x2</a>"},
    {"a.c{http://x}", core::EmmetSyntax::html, "<a href=\"‹›\" class=\"c\">http://x</a>"},
    {"a#i{www.x}", core::EmmetSyntax::html, "<a href=\"‹›\" id=\"i\">www.x</a>"},
    {"p>a{http://x}", core::EmmetSyntax::html, "<p><a href=\"‹›\">http://x</a></p>"},
    {"a{${1:http://x}}", core::EmmetSyntax::html, "<a href=\"‹›\">http://x</a>"},
}};

// 別名の表（EmmetSnippets.cpp）の全部の名前のうち、段 1 の記法で書ける物の上流の出力（同じ道具・名
// 前は上流の markupSnippets の並び）。値が `[disabled.]` を使う名前は refused_snippets で断る。
constexpr std::array<UpstreamCase, 193> snippet_cases{{
    {"a", core::EmmetSyntax::html, "<a href=\"‹›\"></a>"},
    {"a:blank", core::EmmetSyntax::html,
     "<a href=\"http://‹›\" target=\"_blank\" rel=\"noopener noreferrer\"></a>"},
    {"a:link", core::EmmetSyntax::html, "<a href=\"http://‹›\"></a>"},
    {"a:mail", core::EmmetSyntax::html, "<a href=\"mailto:‹›\"></a>"},
    {"a:tel", core::EmmetSyntax::html, "<a href=\"tel:+‹›\"></a>"},
    {"abbr", core::EmmetSyntax::html, "<abbr title=\"‹›\"></abbr>"},
    {"acr", core::EmmetSyntax::html, "<acronym title=\"‹›\"></acronym>"},
    {"acronym", core::EmmetSyntax::html, "<acronym title=\"‹›\"></acronym>"},
    {"base", core::EmmetSyntax::html, "<base href=\"‹›\">"},
    {"basefont", core::EmmetSyntax::html, "<basefont>‹›"},
    {"br", core::EmmetSyntax::html, "<br>‹›"},
    {"frame", core::EmmetSyntax::html, "<frame>‹›"},
    {"hr", core::EmmetSyntax::html, "<hr>‹›"},
    {"bdo", core::EmmetSyntax::html, "<bdo dir=\"‹›\"></bdo>"},
    {"bdo:r", core::EmmetSyntax::html, "<bdo dir=\"rtl\">‹›</bdo>"},
    {"bdo:l", core::EmmetSyntax::html, "<bdo dir=\"ltr\">‹›</bdo>"},
    {"col", core::EmmetSyntax::html, "<col>‹›"},
    {"link", core::EmmetSyntax::html, "<link rel=\"stylesheet\" href=\"‹›\">"},
    {"link:css", core::EmmetSyntax::html, "<link rel=\"stylesheet\" href=\"‹style›.css\">"},
    {"link:print", core::EmmetSyntax::html,
     "<link rel=\"stylesheet\" href=\"‹print›.css\" media=\"print\">"},
    {"link:favicon", core::EmmetSyntax::html,
     "<link rel=\"shortcut icon\" href=\"‹favicon.ico›\" type=\"image/x-icon\">"},
    {"link:mf", core::EmmetSyntax::html, "<link rel=\"manifest\" href=\"‹manifest.json›\">"},
    {"link:manifest", core::EmmetSyntax::html, "<link rel=\"manifest\" href=\"‹manifest.json›\">"},
    {"link:touch", core::EmmetSyntax::html,
     "<link rel=\"apple-touch-icon\" href=\"‹favicon.png›\">"},
    {"link:rss", core::EmmetSyntax::html,
     "<link rel=\"alternate\" href=\"‹rss.xml›\" type=\"application/rss+xml\" title=\"RSS\">"},
    {"link:atom", core::EmmetSyntax::html,
     "<link rel=\"alternate\" href=\"‹atom.xml›\" type=\"application/atom+xml\" title=\"Atom\">"},
    {"link:im", core::EmmetSyntax::html, "<link rel=\"import\" href=\"‹component›.html\">"},
    {"link:import", core::EmmetSyntax::html, "<link rel=\"import\" href=\"‹component›.html\">"},
    {"meta", core::EmmetSyntax::html, "<meta>‹›"},
    {"meta:utf", core::EmmetSyntax::html,
     "<meta http-equiv=\"Content-Type\" content=\"text/html;charset=UTF-8\">‹›"},
    {"meta:vp", core::EmmetSyntax::html,
     "<meta name=\"viewport\" content=\"width=‹device-width›, initial-scale=1.0\">"},
    {"meta:compat", core::EmmetSyntax::html,
     "<meta http-equiv=\"X-UA-Compatible\" content=\"‹IE=7›\">"},
    {"meta:edge", core::EmmetSyntax::html,
     "<meta http-equiv=\"X-UA-Compatible\" content=\"‹ie=edge›\">"},
    {"meta:redirect", core::EmmetSyntax::html,
     "<meta http-equiv=\"refresh\" content=\"0; url=‹http://example.com›\">"},
    {"meta:refresh", core::EmmetSyntax::html, "<meta http-equiv=\"refresh\" content=\"‹5›\">"},
    {"meta:kw", core::EmmetSyntax::html, "<meta name=\"keywords\" content=\"‹›\">"},
    {"meta:desc", core::EmmetSyntax::html, "<meta name=\"description\" content=\"‹›\">"},
    {"style", core::EmmetSyntax::html, "<style>‹›</style>"},
    {"script", core::EmmetSyntax::html, "<script>‹›</script>"},
    {"script:src", core::EmmetSyntax::html, "<script src=\"‹›\"></script>"},
    {"script:module", core::EmmetSyntax::html, "<script type=\"module\" src=\"‹›\"></script>"},
    {"img", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\">"},
    {"img:s", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\" srcset=\"\">"},
    {"img:srcset", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\" srcset=\"\">"},
    {"img:z", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\" sizes=\"\" srcset=\"\">"},
    {"img:sizes", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\" sizes=\"\" srcset=\"\">"},
    {"picture", core::EmmetSyntax::html, "<picture>‹›</picture>"},
    {"src", core::EmmetSyntax::html, "<source>‹›"},
    {"source", core::EmmetSyntax::html, "<source>‹›"},
    {"src:sc", core::EmmetSyntax::html, "<source src=\"‹›\" type=\"\">"},
    {"source:src", core::EmmetSyntax::html, "<source src=\"‹›\" type=\"\">"},
    {"src:s", core::EmmetSyntax::html, "<source srcset=\"‹›\">"},
    {"source:srcset", core::EmmetSyntax::html, "<source srcset=\"‹›\">"},
    {"src:t", core::EmmetSyntax::html, "<source srcset=\"‹›\" type=\"image/\">"},
    {"source:type", core::EmmetSyntax::html, "<source srcset=\"‹›\" type=\"image/\">"},
    {"src:z", core::EmmetSyntax::html, "<source sizes=\"‹›\" srcset=\"\">"},
    {"source:sizes", core::EmmetSyntax::html, "<source sizes=\"‹›\" srcset=\"\">"},
    {"src:m", core::EmmetSyntax::html, "<source media=\"(‹min-width: ›)\" srcset=\"\">"},
    {"source:media", core::EmmetSyntax::html, "<source media=\"(‹min-width: ›)\" srcset=\"\">"},
    {"src:mt", core::EmmetSyntax::html,
     "<source media=\"(‹min-width: ›)\" srcset=\"\" type=\"image/\">"},
    {"source:media:type", core::EmmetSyntax::html,
     "<source media=\"(‹min-width: ›)\" srcset=\"\" type=\"image/\">"},
    {"src:mz", core::EmmetSyntax::html,
     "<source media=\"(‹min-width: ›)\" srcset=\"\" sizes=\"\">"},
    {"source:media:sizes", core::EmmetSyntax::html,
     "<source media=\"(‹min-width: ›)\" srcset=\"\" sizes=\"\">"},
    {"src:zt", core::EmmetSyntax::html, "<source sizes=\"‹›\" srcset=\"\" type=\"image/\">"},
    {"source:sizes:type", core::EmmetSyntax::html,
     "<source sizes=\"‹›\" srcset=\"\" type=\"image/\">"},
    {"iframe", core::EmmetSyntax::html, "<iframe src=\"‹›\" frameborder=\"0\"></iframe>"},
    {"embed", core::EmmetSyntax::html, "<embed src=\"‹›\" type=\"\">"},
    {"object", core::EmmetSyntax::html, "<object data=\"‹›\" type=\"\"></object>"},
    {"param", core::EmmetSyntax::html, "<param name=\"‹›\" value=\"\">"},
    {"map", core::EmmetSyntax::html, "<map name=\"‹›\"></map>"},
    {"area", core::EmmetSyntax::html, "<area shape=\"‹›\" coords=\"\" href=\"\" alt=\"\">"},
    {"area:d", core::EmmetSyntax::html,
     "<area shape=\"default\" coords=\"‹›\" href=\"\" alt=\"\">"},
    {"area:c", core::EmmetSyntax::html, "<area shape=\"circle\" coords=\"‹›\" href=\"\" alt=\"\">"},
    {"area:r", core::EmmetSyntax::html, "<area shape=\"rect\" coords=\"‹›\" href=\"\" alt=\"\">"},
    {"area:p", core::EmmetSyntax::html, "<area shape=\"poly\" coords=\"‹›\" href=\"\" alt=\"\">"},
    {"form", core::EmmetSyntax::html, "<form action=\"‹›\"></form>"},
    {"form:get", core::EmmetSyntax::html, "<form action=\"‹›\" method=\"get\"></form>"},
    {"form:post", core::EmmetSyntax::html, "<form action=\"‹›\" method=\"post\"></form>"},
    {"label", core::EmmetSyntax::html, "<label for=\"‹›\"></label>"},
    {"input", core::EmmetSyntax::html, "<input type=\"‹text›\">"},
    {"inp", core::EmmetSyntax::html, "<input type=\"‹text›\" name=\"\" id=\"\">"},
    {"input:h", core::EmmetSyntax::html, "<input type=\"hidden\" name=\"‹›\">"},
    {"input:hidden", core::EmmetSyntax::html, "<input type=\"hidden\" name=\"‹›\">"},
    {"input:t", core::EmmetSyntax::html, "<input type=\"text\" name=\"‹›\" id=\"\">"},
    {"input:text", core::EmmetSyntax::html, "<input type=\"text\" name=\"‹›\" id=\"\">"},
    {"input:search", core::EmmetSyntax::html, "<input type=\"search\" name=\"‹›\" id=\"\">"},
    {"input:email", core::EmmetSyntax::html, "<input type=\"email\" name=\"‹›\" id=\"\">"},
    {"input:url", core::EmmetSyntax::html, "<input type=\"url\" name=\"‹›\" id=\"\">"},
    {"input:p", core::EmmetSyntax::html, "<input type=\"password\" name=\"‹›\" id=\"\">"},
    {"input:password", core::EmmetSyntax::html, "<input type=\"password\" name=\"‹›\" id=\"\">"},
    {"input:datetime", core::EmmetSyntax::html, "<input type=\"datetime\" name=\"‹›\" id=\"\">"},
    {"input:date", core::EmmetSyntax::html, "<input type=\"date\" name=\"‹›\" id=\"\">"},
    {"input:datetime-local", core::EmmetSyntax::html,
     "<input type=\"datetime-local\" name=\"‹›\" id=\"\">"},
    {"input:month", core::EmmetSyntax::html, "<input type=\"month\" name=\"‹›\" id=\"\">"},
    {"input:week", core::EmmetSyntax::html, "<input type=\"week\" name=\"‹›\" id=\"\">"},
    {"input:time", core::EmmetSyntax::html, "<input type=\"time\" name=\"‹›\" id=\"\">"},
    {"input:tel", core::EmmetSyntax::html, "<input type=\"tel\" name=\"‹›\" id=\"\">"},
    {"input:number", core::EmmetSyntax::html, "<input type=\"number\" name=\"‹›\" id=\"\">"},
    {"input:color", core::EmmetSyntax::html, "<input type=\"color\" name=\"‹›\" id=\"\">"},
    {"input:c", core::EmmetSyntax::html, "<input type=\"checkbox\" name=\"‹›\" id=\"\">"},
    {"input:checkbox", core::EmmetSyntax::html, "<input type=\"checkbox\" name=\"‹›\" id=\"\">"},
    {"input:r", core::EmmetSyntax::html, "<input type=\"radio\" name=\"‹›\" id=\"\">"},
    {"input:radio", core::EmmetSyntax::html, "<input type=\"radio\" name=\"‹›\" id=\"\">"},
    {"input:range", core::EmmetSyntax::html, "<input type=\"range\" name=\"‹›\" id=\"\">"},
    {"input:f", core::EmmetSyntax::html, "<input type=\"file\" name=\"‹›\" id=\"\">"},
    {"input:file", core::EmmetSyntax::html, "<input type=\"file\" name=\"‹›\" id=\"\">"},
    {"input:s", core::EmmetSyntax::html, "<input type=\"submit\" value=\"‹›\">"},
    {"input:submit", core::EmmetSyntax::html, "<input type=\"submit\" value=\"‹›\">"},
    {"input:i", core::EmmetSyntax::html, "<input type=\"image\" src=\"‹›\" alt=\"\">"},
    {"input:image", core::EmmetSyntax::html, "<input type=\"image\" src=\"‹›\" alt=\"\">"},
    {"input:b", core::EmmetSyntax::html, "<input type=\"button\" value=\"‹›\">"},
    {"input:btn", core::EmmetSyntax::html, "<input type=\"button\" value=\"‹›\">"},
    {"input:button", core::EmmetSyntax::html, "<input type=\"button\" value=\"‹›\">"},
    {"input:reset", core::EmmetSyntax::html, "<input type=\"reset\" value=\"‹›\">"},
    {"isindex", core::EmmetSyntax::html, "<isindex>‹›"},
    {"select", core::EmmetSyntax::html, "<select name=\"‹›\" id=\"\"></select>"},
    {"opt", core::EmmetSyntax::html, "<option value=\"‹›\"></option>"},
    {"option", core::EmmetSyntax::html, "<option value=\"‹›\"></option>"},
    {"textarea", core::EmmetSyntax::html, "<textarea name=\"‹›\" id=\"\"></textarea>"},
    {"tarea:c", core::EmmetSyntax::html, "<textarea name=\"‹›\" id=\"\" cols=\"30\"></textarea>"},
    {"textarea:cols", core::EmmetSyntax::html,
     "<textarea name=\"‹›\" id=\"\" cols=\"30\"></textarea>"},
    {"tarea:r", core::EmmetSyntax::html, "<textarea name=\"‹›\" id=\"\" rows=\"10\"></textarea>"},
    {"textarea:rows", core::EmmetSyntax::html,
     "<textarea name=\"‹›\" id=\"\" rows=\"10\"></textarea>"},
    {"tarea:cr", core::EmmetSyntax::html,
     "<textarea name=\"‹›\" id=\"\" cols=\"30\" rows=\"10\"></textarea>"},
    {"textarea:cols:rows", core::EmmetSyntax::html,
     "<textarea name=\"‹›\" id=\"\" cols=\"30\" rows=\"10\"></textarea>"},
    {"marquee", core::EmmetSyntax::html, "<marquee behavior=\"‹›\" direction=\"\"></marquee>"},
    {"menu:c", core::EmmetSyntax::html, "<menu type=\"context\">‹›</menu>"},
    {"menu:context", core::EmmetSyntax::html, "<menu type=\"context\">‹›</menu>"},
    {"menu:t", core::EmmetSyntax::html, "<menu type=\"toolbar\">‹›</menu>"},
    {"menu:toolbar", core::EmmetSyntax::html, "<menu type=\"toolbar\">‹›</menu>"},
    {"video", core::EmmetSyntax::html, "<video src=\"‹›\"></video>"},
    {"audio", core::EmmetSyntax::html, "<audio src=\"‹›\"></audio>"},
    {"html:xml", core::EmmetSyntax::html, "<html xmlns=\"http://www.w3.org/1999/xhtml\">‹›</html>"},
    {"keygen", core::EmmetSyntax::html, "<keygen>‹›"},
    {"command", core::EmmetSyntax::html, "<command>‹›"},
    {"btn:s", core::EmmetSyntax::html, "<button type=\"submit\">‹›</button>"},
    {"button:s", core::EmmetSyntax::html, "<button type=\"submit\">‹›</button>"},
    {"button:submit", core::EmmetSyntax::html, "<button type=\"submit\">‹›</button>"},
    {"btn:r", core::EmmetSyntax::html, "<button type=\"reset\">‹›</button>"},
    {"button:r", core::EmmetSyntax::html, "<button type=\"reset\">‹›</button>"},
    {"button:reset", core::EmmetSyntax::html, "<button type=\"reset\">‹›</button>"},
    {"btn:b", core::EmmetSyntax::html, "<button type=\"button\">‹›</button>"},
    {"button:b", core::EmmetSyntax::html, "<button type=\"button\">‹›</button>"},
    {"button:button", core::EmmetSyntax::html, "<button type=\"button\">‹›</button>"},
    {"bq", core::EmmetSyntax::html, "<blockquote>‹›</blockquote>"},
    {"fig", core::EmmetSyntax::html, "<figure>‹›</figure>"},
    {"figc", core::EmmetSyntax::html, "<figcaption>‹›</figcaption>"},
    {"pic", core::EmmetSyntax::html, "<picture>‹›</picture>"},
    {"ifr", core::EmmetSyntax::html, "<iframe src=\"‹›\" frameborder=\"0\"></iframe>"},
    {"emb", core::EmmetSyntax::html, "<embed src=\"‹›\" type=\"\">"},
    {"obj", core::EmmetSyntax::html, "<object data=\"‹›\" type=\"\"></object>"},
    {"cap", core::EmmetSyntax::html, "<caption>‹›</caption>"},
    {"colg", core::EmmetSyntax::html, "<colgroup>‹›</colgroup>"},
    {"fst", core::EmmetSyntax::html, "<fieldset>‹›</fieldset>"},
    {"btn", core::EmmetSyntax::html, "<button>‹›</button>"},
    {"optg", core::EmmetSyntax::html, "<optgroup>‹›</optgroup>"},
    {"tarea", core::EmmetSyntax::html, "<textarea name=\"‹›\" id=\"\"></textarea>"},
    {"leg", core::EmmetSyntax::html, "<legend>‹›</legend>"},
    {"sect", core::EmmetSyntax::html, "<section>‹›</section>"},
    {"art", core::EmmetSyntax::html, "<article>‹›</article>"},
    {"hdr", core::EmmetSyntax::html, "<header>‹›</header>"},
    {"ftr", core::EmmetSyntax::html, "<footer>‹›</footer>"},
    {"adr", core::EmmetSyntax::html, "<address>‹›</address>"},
    {"dlg", core::EmmetSyntax::html, "<dialog>‹›</dialog>"},
    {"str", core::EmmetSyntax::html, "<strong>‹›</strong>"},
    {"prog", core::EmmetSyntax::html, "<progress>‹›</progress>"},
    {"mn", core::EmmetSyntax::html, "<main>‹›</main>"},
    {"tem", core::EmmetSyntax::html, "<template>‹›</template>"},
    {"fset", core::EmmetSyntax::html, "<fieldset>‹›</fieldset>"},
    {"datal", core::EmmetSyntax::html, "<datalist>‹›</datalist>"},
    {"kg", core::EmmetSyntax::html, "<keygen>‹›"},
    {"out", core::EmmetSyntax::html, "<output>‹›</output>"},
    {"det", core::EmmetSyntax::html, "<details>‹›</details>"},
    {"sum", core::EmmetSyntax::html, "<summary>‹›</summary>"},
    {"cmd", core::EmmetSyntax::html, "<command>‹›"},
    {"data", core::EmmetSyntax::html, "<data value=\"‹›\"></data>"},
    {"meter", core::EmmetSyntax::html, "<meter value=\"‹›\"></meter>"},
    {"time", core::EmmetSyntax::html, "<time datetime=\"‹›\"></time>"},
    {"ri:d", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\" srcset=\"\">"},
    {"ri:dpr", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\" srcset=\"\">"},
    {"ri:v", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\" sizes=\"\" srcset=\"\">"},
    {"ri:viewport", core::EmmetSyntax::html, "<img src=\"‹›\" alt=\"\" sizes=\"\" srcset=\"\">"},
    {"ri:a", core::EmmetSyntax::html,
     "<picture>\n\t<source media=\"(‹min-width: ›)\" srcset=\"\">\n\t<img src=\"\" "
     "alt=\"\">\n</picture>"},
    {"ri:art", core::EmmetSyntax::html,
     "<picture>\n\t<source media=\"(‹min-width: ›)\" srcset=\"\">\n\t<img src=\"\" "
     "alt=\"\">\n</picture>"},
    {"ri:t", core::EmmetSyntax::html,
     "<picture>\n\t<source srcset=\"‹›\" type=\"image/\">\n\t<img src=\"\" alt=\"\">\n</picture>"},
    {"ri:type", core::EmmetSyntax::html,
     "<picture>\n\t<source srcset=\"‹›\" type=\"image/\">\n\t<img src=\"\" alt=\"\">\n</picture>"},
    {"!!!", core::EmmetSyntax::html, "<!DOCTYPE html>‹›"},
    {"doc", core::EmmetSyntax::html,
     "<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta name=\"viewport\" "
     "content=\"width=‹device-width›, "
     "initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t\n</body>\n</html>"},
    {"!", core::EmmetSyntax::html,
     "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta "
     "name=\"viewport\" content=\"width=‹device-width›, "
     "initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t\n</body>\n</html>"},
    {"html:5", core::EmmetSyntax::html,
     "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta "
     "name=\"viewport\" content=\"width=‹device-width›, "
     "initial-scale=1.0\">\n\t<title>Document</title>\n</head>\n<body>\n\t\n</body>\n</html>"},
    {"c", core::EmmetSyntax::html, "<!-- ‹› -->"},
    {"cc:ie", core::EmmetSyntax::html, "<!--[if IE]>‹›<![endif]-->"},
    {"cc:noie", core::EmmetSyntax::html, "<!--[if !IE]><!-->‹›<!--<![endif]-->"},
}};

// 値が段 1 に無い記法（真偽の印 `[disabled.]`）を使う別名。黙って別のタグにせず読めないで断る
// （ADR 0201 の結果の限界）。
constexpr std::array<std::string_view, 9> refused_snippets{
    "select:d", "select:disabled", "btn:d",      "button:d",         "button:disabled",
    "fst:d",    "fset:d",          "fieldset:d", "fieldset:disabled"};

// 字下げ・基準の字下げ・改行を変えた上流の出力（output.indent・output.baseIndent・
// output.newline）。
using LayoutCase = std::tuple<std::string_view, core::EmmetSyntax, std::string_view,
                              std::string_view, std::string_view, std::string_view>;

constexpr std::array<LayoutCase, 3> layout_cases{{
    {"ul>li*2", core::EmmetSyntax::html, "<ul>\r\n      <li>‹›</li>\r\n      <li></li>\r\n  </ul>",
     "    ", "  ", "\r\n"},
    {"!", core::EmmetSyntax::html,
     "<!DOCTYPE html>\r\n\t<html lang=\"en\">\r\n\t<head>\r\n\t  <meta charset=\"UTF-8\">\r\n\t  "
     "<meta name=\"viewport\" content=\"width=‹device-width›, initial-scale=1.0\">\r\n\t  "
     "<title>Document</title>\r\n\t</head>\r\n\t<body>\r\n\t  \r\n\t</body>\r\n\t</html>",
     "  ", "\t", "\r\n"},
    {"div>p>span+div", core::EmmetSyntax::html,
     "<div>\n\t\t<p>\n\t\t\t\t<span>‹›</span>\n\t\t\t\t<div></div>\n\t\t</p>\n</div>", "\t\t", "",
     "\n"},
}};

// 行頭からキャレットまでの文字 → 省略記法の始まり（上流の extract の start）。
using ExtractCase = std::tuple<std::string_view, std::optional<std::size_t>>;

const std::array<ExtractCase, 54> extract_cases{{
    {"x li.a$@-3*3", 2U},
    {"<p>ul>li.a$@^-*2", 3U},
    {"a{$@-}*2", 0U},
    {"<2>", std::nullopt},
    {"<1x>", std::nullopt},
    {"<->", std::nullopt},
    {"<:a>", std::nullopt},
    {"<2>ul", 3U},
    {"<1x>ul", 4U},
    {"<->ul", 3U},
    {"<:a>ul", 4U},
    {"<div>ul>li", 5U},
    {"</p>ul", 4U},
    {"<br/>ul", 5U},
    {"x<y>ul", 4U},
    {"li.i\\$*2", 5U},
    {"div\\.x", 4U},
    {"p{C:\\path}", 0U},
    {"a[x=\\]]", std::nullopt},
    {"p{\\}}", std::nullopt},
    {"p\\", std::nullopt},
    {"x \\ul>li", 3U},
    {"a\\>b", 3U},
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
    {"Ul>Li", 0U},
    {"x~ul", 2U},
    {"a|b", 2U},
    {"<P>ul", 3U},
    {"<~>ul", 3U},
    {"<_>ul", 1U},
    {"<>ul", 2U},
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

void verify_upstream(std::span<const UpstreamCase> cases)
{
    for (const auto &[abbreviation, syntax, expected] : cases)
    {
        const auto text = expanded(core::EmmetRequest{abbreviation, syntax, "\t", "", "\n"});
        expect(text.has_value() && text.value() == expected,
               "the expansion matches the upstream emmet output and its first tab stop");
    }
}

void verify_upstream_cases()
{
    verify_upstream(upstream_cases);
    verify_upstream(escape_cases);
    verify_upstream(snippet_cases);
    verify_upstream(numbering_cases);
    verify_upstream(href_cases);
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
    const auto expansion = core::emmet_expanded(
        core::EmmetRequest{abbreviation, core::EmmetSyntax::html, "\t", "", "\n"});
    return expansion.has_value() ? std::nullopt : std::optional{expansion.error()};
}

// 読めない列（上流でも誤り: `div)` `*3`）と上限（要素の数・深さ・長さ・決定 1）。
void verify_failures()
{
    for (const std::string_view abbreviation :
         {"div)", "*3", "a[b", "p{x", "", "()", "a b", "a[x='y]", "a[x=y", "a[x=", "a[=x]"})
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
    expect(failure_of("a*999999999") == core::EmmetFailure::too_large,
           "a repeat count far beyond the limit is refused as too large");
    // 番号の始まり N は emmet_number_limit まで（上流は JavaScript の数で、大きな N
    // は桁が丸まる）。 逃がした `\$` の後の `@` は上流でも読めない。
    expect(failure_of("p.a$@1000000000000000*2") == core::EmmetFailure::too_large &&
               failure_of("p{$@-1000000000000000}*2") == core::EmmetFailure::too_large &&
               failure_of("p[x=$@^99999999999999999999]") == core::EmmetFailure::too_large &&
               !failure_of("p.a$@999999999999999*2").has_value() &&
               failure_of("p.a\\$@-*2") == core::EmmetFailure::unreadable,
           "a numbering start beyond the limit is refused as too large");
    expect(failure_of("!*2000") == core::EmmetFailure::too_large,
           "snippets that widen past the element limit are refused after they are resolved");
    // 名前の字は下限（emmet_output_floor）に数えないので、長い名前の 5,000 個は書く段で越える。
    expect(failure_of(std::string(200, 'a') + "*5000") == core::EmmetFailure::too_large,
           "long element names that pass the floor are refused while being written");
    expect(failure_of(std::string(core::emmet_depth_limit, '(') + "a") ==
                   core::EmmetFailure::too_large &&
               !failure_of(std::string(core::emmet_depth_limit - 1, '(') + "a").has_value(),
           "groups nested deeper than the limit are refused as too large");
}

// 別名の表: 書ける名前は全部 snippet_cases で上流と比べ、`[disabled.]` を使う名前は読めないで断る。
void verify_snippet_table()
{
    for (const auto &[name, syntax, expected] : snippet_cases)
    {
        expect(core::emmet_snippet(name).has_value(),
               "every upstream snippet name is in the table");
    }
    for (const std::string_view name : refused_snippets)
    {
        expect(core::emmet_snippet(name).has_value() &&
                   failure_of(name) == core::EmmetFailure::unreadable &&
                   failure_of(std::string("div>") + std::string(name)) ==
                       core::EmmetFailure::unreadable,
               "a snippet whose value uses a notation outside stage 1 is refused, not turned into "
               "another tag");
    }
}

[[nodiscard]] std::size_t floor_of(std::string_view abbreviation)
{
    return core::emmet_output_floor(
        core::emmet_parsed(abbreviation, core::EmmetSyntax::html).value());
}

// 解く段の前の下限（emmet_output_floor）: 通る列では実際の本文より大きくならず、`p{4,000 字}*9999`
// は写しを作る前に越える。境は文字だけの節の 1024 回（上流の長さは 1024 × 字数 + 1023: 1,023 字で
// 1,048,575 が通り、1,024 字で 1,049,599 が書く段で断られ、1,025 字は下限で断られる）。
void verify_output_floor()
{
    for (const auto &cases :
         {std::span<const UpstreamCase>{upstream_cases},
          std::span<const UpstreamCase>{escape_cases}, std::span<const UpstreamCase>{snippet_cases},
          std::span<const UpstreamCase>{numbering_cases},
          std::span<const UpstreamCase>{href_cases}})
    {
        for (const auto &[abbreviation, syntax, expected] : cases)
        {
            const auto expansion =
                core::emmet_expanded(core::EmmetRequest{abbreviation, syntax, "\t", "", "\n"});
            expect(expansion.has_value() && floor_of(abbreviation) <= expansion.value().text.size(),
                   "the output floor never exceeds the written expansion");
        }
    }
    const std::string under = "{" + std::string(1023, 'x') + "}*1024";
    const auto written =
        core::emmet_expanded(core::EmmetRequest{under, core::EmmetSyntax::html, "\t", "", "\n"});
    expect(floor_of(under) == 1023U * 1024U && written.has_value() &&
               written.value().text.size() == core::emmet_output_limit - 1U,
           "an expansion just under the limit passes the floor and is written");
    const std::string at_limit = "{" + std::string(1024, 'x') + "}*1024";
    expect(floor_of(at_limit) == core::emmet_output_limit &&
               failure_of(at_limit) == core::EmmetFailure::too_large,
           "a floor at the limit is left to the writing stage, which refuses it");
    const std::string over = "{" + std::string(1025, 'x') + "}*1024";
    expect(floor_of(over) > core::emmet_output_limit &&
               failure_of(over) == core::EmmetFailure::too_large &&
               floor_of("p{" + std::string(4000, 'x') + "}*9999") > core::emmet_output_limit &&
               floor_of("p{" + std::string(4088, 'x') + "}*256") <= core::emmet_output_limit,
           "a floor over the limit is refused before the repeats are copied");
}

// 出力の大きさ（決定 1）: 書く段が 1 MiB を越えたら断り、すぐ下は通る。行内の要素の数えは 3 で打ち
// 切る。
void verify_output_limits()
{
    // 上流の出力の長さは 256 × (8 + 字数) − 1（4,088 字で 1,048,575・4,089 字で 1,048,831）。
    const auto under = core::emmet_expanded(core::EmmetRequest{
        "p{" + std::string(4088, 'x') + "}*256", core::EmmetSyntax::html, "\t", "", "\n"});
    expect(under.has_value() && under.value().text.size() == core::emmet_output_limit - 1U,
           "an expansion just under the output limit is written");
    expect(failure_of("p{" + std::string(4089, 'x') + "}*256") == core::EmmetFailure::too_large &&
               failure_of("p{" + std::string(4000, 'x') + "}*9999") ==
                   core::EmmetFailure::too_large,
           "an expansion over the output limit is refused as too large");
    verify_output_floor();
    // 上流の span*10000 は `<span></span>` を改行で 10,000 個並べた物（道具で確かめた）。
    std::string spans = "<span>";
    spans += jump_open;
    spans += jump_close;
    spans += "</span>";
    for (std::size_t index = 1; index < 10000; ++index)
    {
        spans += "\n<span></span>";
    }
    const auto text =
        expanded(core::EmmetRequest{"span*10000", core::EmmetSyntax::html, "\t", "", "\n"});
    expect(text.has_value() && text.value() == spans,
           "ten thousand inline elements break one per line like upstream");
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
    applied(editing.controller(), app::SaveDocument{path_of(path), core::TextEncoding::utf8});
    return editing.files().written();
}

[[nodiscard]] std::string notice(Editing &editing)
{
    const auto &message = editing.controller().frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

// 決定 4・5: 通常モードはキャレットの左を 1 回の編集で置き換え、最初の跳び先（空の要素の中）へ移
// る。undo 1 回で省略記法に戻る。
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

// 決定 5: Vim の INSERT で展開した後、NORMAL の `u` 1 回で元の省略記法に戻る。
void verify_vim_insert_undo()
{
    Editing editing;
    open_at(editing, html_path, "ul>li\n");
    auto &controller = editing.controller();
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    vim_replay(controller, "A");
    applied(controller, app::ExpandAbbreviation{});
    vim_replay(controller, "<Esc>");
    const bool expanded_first = vim_body(controller.frame()) == "<ul>\n\t<li></li>\n</ul>\n";
    vim_replay(controller, "u");
    expect(expanded_first && vim_body(controller.frame()) == "ul>li\n",
           "one u in Vim NORMAL brings back the abbreviation expanded in INSERT");
}

// 決定 4: controller はキャレットの左の emmet_abbreviation_limit バイトの窓だけを読む。窓の頭まで続
// く列（窓より長いかもしれない）は断り、行頭から始まって窓に収まる列は展開する。
void verify_window_head()
{
    const std::string whole(core::emmet_abbreviation_limit, 'a');
    Editing longer;
    open_at(longer, html_path, "b" + whole + "\n");
    applied(longer.controller(), app::SelectEditMode{core::EditMode::vim});
    vim_replay(longer.controller(), "A");
    applied(longer.controller(), app::ExpandAbbreviation{});
    expect(vim_body(longer.controller().frame()) == "b" + whole + "\n" &&
               notice(longer) == "キャレットの左に展開できる省略記法がありません",
           "a run that reaches the head of the window is refused");
    Editing fitting;
    open_at(fitting, html_path, whole + "\n");
    applied(fitting.controller(), app::SelectEditMode{core::EditMode::vim});
    vim_replay(fitting.controller(), "A");
    applied(fitting.controller(), app::ExpandAbbreviation{});
    expect(vim_body(fitting.controller().frame()) == "<" + whole + "></" + whole + ">\n",
           "a run that starts at the line start and fits the window expands");
}

// 決定 6・7: 断る道は本文を変えずに 1 行知らせる（保存は知らせを置き換えるので、知らせを先に読
// む）。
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
    verify_snippet_table();
    verify_output_limits();
    verify_ordinary_expansion();
    verify_placeholder_and_end();
    verify_vim_insert_layout();
    verify_vim_insert_undo();
    verify_window_head();
    verify_refusals();
    verify_emmet_stops();
    verify_emmet_vim_key();
    verify_emmet_tab();
    verify_emmet_jsx();
    verify_emmet_wrap();
    verify_emmet_wrap_command();
}
} // namespace nenenib::tests
