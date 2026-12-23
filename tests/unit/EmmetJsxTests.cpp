// scope `--emmet` の JSX・TSX・Vue・Svelte（#2321 の段 2f・D177 の (3)・ADR 0201 の 2026-12-23 の
// 追補）。出力の形 jsx の期待値は上流の emmet 2.4.11 の expand（syntax `jsx` に、VS Code が jsx
// に渡す output.selfClosingStyle `xhtml` を足した形）の出力の写し（道具は
// D:/NeNeNib/scripts/20261223/emmet-2f-expectations.py・上流は D:/NeNeNib/temp/2321-2f の npm の
// emmet@2.4.11・最初の跳び先を ‹ › で囲む）。Tab の線の JSX・TSX の行は VS Code と同じ線（D184:
// 遡って `<` にも `>` にも当たらない JavaScript のコードの所も広げる）。Vue・Svelte は HTML の形
// で、`<script>` `<style>` の中の Tab は広げない。
#include "Column.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFeature.hpp"
#include "EditorOperation.hpp"
#include "EditorSettings.hpp"
#include "EmmetExpand.hpp"
#include "EmmetExpansion.hpp"
#include "EmmetRequest.hpp"
#include "EmmetSyntax.hpp"
#include "EmmetTab.hpp"
#include "EmmetTabRequest.hpp"
#include "ExpandAbbreviation.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "IndentShift.hpp"
#include "LineNumber.hpp"
#include "MarkupPlace.hpp"
#include "MarkupTagScan.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "ShiftIndent.hpp"
#include "TestSupport.hpp"
#include "TextPosition.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

constexpr std::string_view jump_open = "\u2039";
constexpr std::string_view jump_close = "\u203a";

constexpr std::string_view jsx_path = "C:\\work\\App.jsx";
constexpr std::string_view tsx_path = "C:\\work\\App.tsx";
constexpr std::string_view js_path = "C:\\work\\app.js";
constexpr std::string_view vue_path = "C:\\work\\Card.vue";
constexpr std::string_view svelte_path = "C:\\work\\Card.svelte";

// 省略記法・出力の形・最初の跳び先を ‹ › で囲んだ上流の出力（字下げは Tab・基準の字下げなし・LF）。
using UpstreamCase = std::tuple<std::string_view, core::EmmetSyntax, std::string_view>;

// jsx の形（class → className・for → htmlFor・続けた印 `..a` → styleName={styles.a}・`.{式}`
// `#{式}`・部品の名前 `Foo.Bar`・空要素の ` />`）。真偽の印の別名（`select:d` `button:disabled`）は
// html と同じく断る（段 1 の限界）。
constexpr std::array<UpstreamCase, 91> jsx_cases{{
    {"div.foo", core::EmmetSyntax::jsx, "<div className=\"foo\">‹›</div>"},
    {"label[for=x]", core::EmmetSyntax::jsx, "<label htmlFor=\"x\">‹›</label>"},
    {"br", core::EmmetSyntax::jsx, "<br />‹›"},
    {"img", core::EmmetSyntax::jsx, "<img src=\"‹›\" alt=\"\" />"},
    {"input", core::EmmetSyntax::jsx, "<input type=\"‹text›\" />"},
    {"hr", core::EmmetSyntax::jsx, "<hr />‹›"},
    {"hr/", core::EmmetSyntax::jsx, "<hr />‹›"},
    {"div/", core::EmmetSyntax::jsx, "<div />‹›"},
    {"Foo.Bar/", core::EmmetSyntax::jsx, "<Foo.Bar />‹›"},
    {"a[href={url}]", core::EmmetSyntax::jsx, "<a href={url}>‹›</a>"},
    {"div[onClick={() => go()}]", core::EmmetSyntax::jsx, "<div onClick={() => go()}>‹›</div>"},
    {"input[disabled]", core::EmmetSyntax::jsx, "<input type=\"‹text›\" disabled=\"disabled\" />"},
    {"ul>li.item$*2", core::EmmetSyntax::jsx,
     "<ul>\n\t<li className=\"item1\">‹›</li>\n\t<li className=\"item2\"></li>\n</ul>"},
    {"div#x.y", core::EmmetSyntax::jsx, "<div id=\"x\" className=\"y\">‹›</div>"},
    {"p{hi}", core::EmmetSyntax::jsx, "<p>hi</p>‹›"},
    {"div.a.b", core::EmmetSyntax::jsx, "<div className=\"a b\">‹›</div>"},
    {"div[class=foo]", core::EmmetSyntax::jsx, "<div className=\"foo\">‹›</div>"},
    {"td[colspan=2]", core::EmmetSyntax::jsx, "<td colspan=\"2\">‹›</td>"},
    {"MyComponent", core::EmmetSyntax::jsx, "<MyComponent>‹›</MyComponent>"},
    {"Foo>Bar", core::EmmetSyntax::jsx, "<Foo>\n\t<Bar>‹›</Bar>\n</Foo>"},
    {"div.Foo.Bar", core::EmmetSyntax::jsx, "<div className=\"Foo Bar\">‹›</div>"},
    {"div..foo", core::EmmetSyntax::jsx, "<div styleName={styles.foo}>‹›</div>"},
    {"div..foo..bar", core::EmmetSyntax::jsx, "<div styleName={styles['foo bar']}>‹›</div>"},
    {"div..foo-bar", core::EmmetSyntax::jsx, "<div styleName={styles['foo-bar']}>‹›</div>"},
    {"div.a..b", core::EmmetSyntax::jsx, "<div className=\"a b\">‹›</div>"},
    {"div..a.b", core::EmmetSyntax::jsx, "<div styleName={styles['a b']}>‹›</div>"},
    {"div..for", core::EmmetSyntax::jsx, "<div styleName={styles['for']}>‹›</div>"},
    {"div..class", core::EmmetSyntax::jsx, "<div styleName={styles.class}>‹›</div>"},
    {"div..a1", core::EmmetSyntax::jsx, "<div styleName={styles.a1}>‹›</div>"},
    {"div..1a", core::EmmetSyntax::jsx, "<div styleName={styles['1a']}>‹›</div>"},
    {"div..$a", core::EmmetSyntax::jsx, "<div styleName={styles['1a']}>‹›</div>"},
    {"div..a$*2", core::EmmetSyntax::jsx,
     "<div styleName={styles.a1}>‹›</div>\n<div styleName={styles.a2}></div>"},
    {"p..x{t}", core::EmmetSyntax::jsx, "<p styleName={styles.x}>t</p>‹›"},
    {"Foo..x", core::EmmetSyntax::jsx, "<Foo styleName={styles.x}>‹›</Foo>"},
    {"div..{a}", core::EmmetSyntax::jsx, "<div styleName={styles.a}>‹›</div>"},
    {"div##x", core::EmmetSyntax::jsx, "<div id={x}>‹›</div>"},
    {"div##a#b", core::EmmetSyntax::jsx, "<div id={b}>‹›</div>"},
    {"div#a##b", core::EmmetSyntax::jsx, "<div id=\"b\">‹›</div>"},
    {"div#{a}#b", core::EmmetSyntax::jsx, "<div id={b}>‹›</div>"},
    {"div#b#{a}", core::EmmetSyntax::jsx, "<div id={a}>‹›</div>"},
    {"div#{a}.{b}", core::EmmetSyntax::jsx, "<div id={a} className={b}>‹›</div>"},
    {"div.{a}.b", core::EmmetSyntax::jsx, "<div className={a b}>‹›</div>"},
    {"div.b.{a}", core::EmmetSyntax::jsx, "<div className=\"b a\">‹›</div>"},
    {"p.{a}{t}", core::EmmetSyntax::jsx, "<p className={a}>t</p>‹›"},
    {"p.{}", core::EmmetSyntax::jsx, "<p className={}>‹›</p>"},
    {"p.a.{x}", core::EmmetSyntax::jsx, "<p className=\"a x\">‹›</p>"},
    {"div.{cls}", core::EmmetSyntax::jsx, "<div className={cls}>‹›</div>"},
    {"div#{id}", core::EmmetSyntax::jsx, "<div id={id}>‹›</div>"},
    {"Foo.Bar.Baz", core::EmmetSyntax::jsx, "<Foo.Bar.Baz>‹›</Foo.Bar.Baz>"},
    {"Foo.Bar.baz", core::EmmetSyntax::jsx, "<Foo.Bar className=\"baz\">‹›</Foo.Bar>"},
    {"Foo.bar", core::EmmetSyntax::jsx, "<Foo className=\"bar\">‹›</Foo>"},
    {"foo.Bar", core::EmmetSyntax::jsx, "<foo className=\"Bar\">‹›</foo>"},
    {"Foo.Bar*2", core::EmmetSyntax::jsx, "<Foo.Bar>‹›</Foo.Bar>\n<Foo.Bar></Foo.Bar>"},
    {"Foo.Bar>p", core::EmmetSyntax::jsx, "<Foo.Bar>\n\t<p>‹›</p>\n</Foo.Bar>"},
    {"Foo.Bar$", core::EmmetSyntax::jsx, "<Foo.Bar1>‹›</Foo.Bar1>"},
    {"Foo.Bar$*2", core::EmmetSyntax::jsx, "<Foo.Bar1>‹›</Foo.Bar1>\n<Foo.Bar2></Foo.Bar2>"},
    {"A.B.C.d.E", core::EmmetSyntax::jsx, "<A.B.C className=\"d E\">‹›</A.B.C>"},
    {"Foo.Bar-x", core::EmmetSyntax::jsx, "<Foo.Bar-x>‹›</Foo.Bar-x>"},
    {"Foo.Bar{t}", core::EmmetSyntax::jsx, "<Foo.Bar>t</Foo.Bar>‹›"},
    {"Foo#x", core::EmmetSyntax::jsx, "<Foo id=\"x\">‹›</Foo>"},
    {"label", core::EmmetSyntax::jsx, "<label htmlFor=\"‹›\"></label>"},
    {"label.x[for=y]", core::EmmetSyntax::jsx, "<label htmlFor=\"y\" className=\"x\">‹›</label>"},
    {"div[for=x class=y]", core::EmmetSyntax::jsx, "<div htmlFor=\"x\" className=\"y\">‹›</div>"},
    {"div[class=a].b", core::EmmetSyntax::jsx, "<div className=\"a b\">‹›</div>"},
    {"div[className=a]", core::EmmetSyntax::jsx, "<div className=\"a\">‹›</div>"},
    {"div[for={x}]", core::EmmetSyntax::jsx, "<div htmlFor={x}>‹›</div>"},
    {"label[for={x}]", core::EmmetSyntax::jsx, "<label htmlFor={x}>‹›</label>"},
    {"div[class={b}].a", core::EmmetSyntax::jsx, "<div className={b a}>‹›</div>"},
    {"div.a[class={b}]", core::EmmetSyntax::jsx, "<div className=\"a b\">‹›</div>"},
    {"div[id={x}]#y", core::EmmetSyntax::jsx, "<div id={y}>‹›</div>"},
    {"div#y[id={x}]", core::EmmetSyntax::jsx, "<div id={x}>‹›</div>"},
    {"form>label+input", core::EmmetSyntax::jsx,
     "<form action=\"‹›\"><label htmlFor=\"\"></label><input type=\"text\" /></form>"},
    {"!", core::EmmetSyntax::jsx,
     "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n\t<meta charset=\"UTF-8\" />\n\t<meta "
     "name=\"viewport\" content=\"width=‹device-width›, initial-scale=1.0\" "
     "/>\n\t<title>Document</title>\n</head>\n<body>\n\t\n</body>\n</html>"},
    {"link:css", core::EmmetSyntax::jsx, "<link rel=\"stylesheet\" href=\"‹style›.css\" />"},
    {"input:text", core::EmmetSyntax::jsx, "<input type=\"text\" name=\"‹›\" id=\"\" />"},
    {"input:checkbox", core::EmmetSyntax::jsx, "<input type=\"checkbox\" name=\"‹›\" id=\"\" />"},
    {"a[title={${1:x}}]", core::EmmetSyntax::jsx, "<a href=\"‹›\" title={x}></a>"},
    {"div[a={b c}]", core::EmmetSyntax::jsx, "<div a={b c}>‹›</div>"},
    {"a[href={url}x]", core::EmmetSyntax::jsx, "<a href={url}x}>‹›</a>"},
    {"a[href={a}{b}]", core::EmmetSyntax::jsx, "<a href={a}{b}>‹›</a>"},
    {"a[x={}]", core::EmmetSyntax::jsx, "<a href=\"‹›\" x={}></a>"},
    {"div[a=\"{x}\" b={y}]", core::EmmetSyntax::jsx, "<div a=\"{x}\" b={y}>‹›</div>"},
    {"img[src={s}]", core::EmmetSyntax::jsx, "<img src={s} alt=\"‹›\" />"},
    {"ul>li*3", core::EmmetSyntax::jsx, "<ul>\n\t<li>‹›</li>\n\t<li></li>\n\t<li></li>\n</ul>"},
    {"(header>nav)+main", core::EmmetSyntax::jsx,
     "<header>\n\t<nav>‹›</nav>\n</header>\n<main></main>"},
    {"p*2>{x$}", core::EmmetSyntax::jsx, "<p>x1</p>\n<p>x2</p>‹›"},
    // 名前の無い印（レビューの 7）。
    {"div..", core::EmmetSyntax::jsx, "<div styleName={‹›}></div>"},
    {"div##", core::EmmetSyntax::jsx, "<div id={‹›}></div>"},
    {"Foo.", core::EmmetSyntax::jsx, "<Foo className=\"‹›\"></Foo>"},
    {"Foo.Bar.", core::EmmetSyntax::jsx, "<Foo.Bar className=\"‹›\"></Foo.Bar>"},
    {"p..a..a", core::EmmetSyntax::jsx, "<p styleName={styles['a a']}>‹›</p>"},
}};

// 属性の値 `{式}`（上流の valueType `expression`）はどの形でも引用符の代わりに `{ }` で書く。
constexpr std::array<UpstreamCase, 16> expression_cases{{
    {"a[href={url}]", core::EmmetSyntax::html, "<a href={url}>‹›</a>"},
    {"div[a={b c}]", core::EmmetSyntax::html, "<div a={b c}>‹›</div>"},
    {"a[href={url}x]", core::EmmetSyntax::html, "<a href={url}x}>‹›</a>"},
    {"a[href={a}{b}]", core::EmmetSyntax::html, "<a href={a}{b}>‹›</a>"},
    {"div[class={b}].a", core::EmmetSyntax::html, "<div class={b a}>‹›</div>"},
    {"div.a[class={b}]", core::EmmetSyntax::html, "<div class=\"a b\">‹›</div>"},
    {"div[a=\"{x}\" b={y}]", core::EmmetSyntax::html, "<div a=\"{x}\" b={y}>‹›</div>"},
    {"img[src={s}]", core::EmmetSyntax::html, "<img src={s} alt=\"‹›\">"},
    {"a[x={}]", core::EmmetSyntax::html, "<a href=\"‹›\" x={}></a>"},
    {"div[id={x}]#y", core::EmmetSyntax::html, "<div id={y}>‹›</div>"},
    {"div#y[id={x}]", core::EmmetSyntax::html, "<div id={x}>‹›</div>"},
    {"a[title={${1:x}}]", core::EmmetSyntax::html, "<a href=\"‹›\" title={x}></a>"},
    {"a[href={url}]{t}", core::EmmetSyntax::html, "<a href={url}>t</a>‹›"},
    {"a[href={url}]", core::EmmetSyntax::xml, "<a href={url}>‹›</a>"},
    {"div[a={b c}]", core::EmmetSyntax::xml, "<div a={b c}>‹›</div>"},
    {"br", core::EmmetSyntax::xml, "<br/>‹›"},
}};

// Tab の結果。expand は F1 と同じ本文、tab はスイッチ emmettab を切った Tab と同じ本文。
enum class TabOutcome : std::uint8_t
{
    expand,
    tab
};

constexpr TabOutcome expand = TabOutcome::expand;
constexpr TabOutcome indent = TabOutcome::tab;

// JSX・TSX の Tab の線の 1 行: 設計の §2 の番号（表の外は 200 番台）・文書・`|` がキャレット・既定
// （VS Code と同じ線・D184）・厳しい線。どの行も `features=emmetjsx` を入れて試す。
using JsxTabCase = std::tuple<int, std::string_view, std::string_view, TabOutcome, TabOutcome>;

// 既定の線は VS Code のまま（D184）。遡って `<` にも `>` にも当たらない所（`const x = foo|`・行頭の
// `ul>li*3|`・`=>` の後ろ）も広げる。厳しい線は html と同じ（行頭と `>` の直後だけ・文の途中は
// Tab）。
constexpr std::array jsx_tab_cases{
    JsxTabCase{25, jsx_path, "const x = foo|\n", expand, indent},
    JsxTabCase{26, jsx_path, "return <ul>li*3|\n", expand, expand},
    JsxTabCase{201, tsx_path, "const x = foo|\n", expand, indent},
    JsxTabCase{202, tsx_path, "return <ul>li*3|\n", expand, expand},
    JsxTabCase{203, jsx_path, "ul>li*3|\n", expand, expand},
    JsxTabCase{204, jsx_path, "console.log|\n", expand, expand},
    JsxTabCase{205, jsx_path, "const f = () => li|\n", expand, indent},
    JsxTabCase{206, jsx_path, "return (\n  <div>\n    p|\n", expand, expand},
    JsxTabCase{207, jsx_path, "<Card>Title|\n", expand, expand},
    JsxTabCase{208, jsx_path, "<ul>{items.map((i) => li|\n", expand, indent},
    JsxTabCase{209, jsx_path, "<div className=\"a|\n", indent, indent},
    JsxTabCase{210, jsx_path, "/*\n<p>ul>li|\n", indent, indent},
    // 遡りは字だけを見るので、文字列の中や型引数の `>` もタグの終わりと読む（VS Code と同じ）。
    JsxTabCase{211, jsx_path, "const s = \"<p>\" + em|\n", expand, indent},
    JsxTabCase{212, tsx_path, "const list: Array<string> = foo|\n", expand, indent},
};

// Vue・Svelte の Tab（既定オン・HTML の形・`<script>` `<style>` の中は Tab）。既定と厳しい線。
using SectionCase = std::tuple<int, std::string_view, std::string_view, TabOutcome, TabOutcome>;

constexpr std::array section_cases{
    SectionCase{301, vue_path, "<template>\n  ul>li*2|\n</template>\n", expand, expand},
    SectionCase{302, vue_path, "<template>\n  <div>p|</div>\n</template>\n", expand, expand},
    SectionCase{303, vue_path, "<script>\nconst a = 1\nul>li|\n</script>\n", indent, indent},
    SectionCase{304, vue_path, "<script setup lang=\"ts\">\nfoo|\n", indent, indent},
    SectionCase{305, vue_path, "<style scoped>\n.box|\n</style>\n", indent, indent},
    SectionCase{306, vue_path, "<script>\n</script>\n<template>\n  div|\n", expand, expand},
    SectionCase{307, vue_path, "<template>\n  <!-- ul>li|\n", indent, indent},
    SectionCase{308, vue_path, "<template>\n  <div clas|\n", indent, indent},
    SectionCase{311, svelte_path, "ul>li*2|\n", expand, expand},
    SectionCase{312, svelte_path, "<script>\n  let n = 0;\n  foo|\n</script>\n", indent, indent},
    SectionCase{313, svelte_path, "<style>\n  .box|\n", indent, indent},
    SectionCase{314, svelte_path, "<SCRIPT>\n</Script>\n<p>Use a|\n", expand, indent},
    // Svelte の頭の `{` は式なので断る（jsx と同じ）。Vue の `{x}` は Vue の記法でないので html
    // のまま。
    SectionCase{315, svelte_path, "<p>{count}|\n", indent, indent},
    SectionCase{316, svelte_path, "{x}|\n", indent, indent},
    SectionCase{317, svelte_path, "<p>span{x}|\n", expand, expand},
    SectionCase{309, vue_path, "<template>\n  <p>{x}|\n", expand, expand},
    // 区画の印の行にマルチバイトの字がある（字の途中で `<` を探さない）。
    SectionCase{318, svelte_path, "<p>日本語</p><script>\n// 名前\nul>li|\n", indent, indent},
    SectionCase{319, svelte_path, "<script>// 名前</script><p>日本語 a|\n", expand, indent},
};

[[nodiscard]] std::string marked(const core::EmmetExpansion &expansion)
{
    std::string text = expansion.text;
    text.insert(expansion.jump_end, jump_close);
    text.insert(expansion.jump_begin, jump_open);
    return text;
}

void verify_upstream(std::span<const UpstreamCase> cases)
{
    for (const auto &[abbreviation, syntax, expected] : cases)
    {
        const auto expansion =
            core::emmet_expanded(core::EmmetRequest{abbreviation, syntax, "\t", "", "\n"});
        expect(expansion.has_value() && marked(expansion.value()) == expected,
               ("the expansion matches the upstream output: " + std::string(abbreviation)).c_str());
    }
}

// jsx だけが読む記法は、html と xml では今までどおり（部品の名前を読まない・`..a` は class）。
void verify_syntax_kept_apart()
{
    const auto text = [](std::string_view abbreviation, core::EmmetSyntax syntax)
    {
        const auto expansion =
            core::emmet_expanded(core::EmmetRequest{abbreviation, syntax, "\t", "", "\n"});
        return expansion.has_value() ? expansion.value().text : std::string{"(refused)"};
    };
    expect(text("Foo.Bar", core::EmmetSyntax::html) == "<Foo class=\"Bar\"></Foo>" &&
               text("div..foo", core::EmmetSyntax::html) == "<div class=\"foo\"></div>" &&
               text("label", core::EmmetSyntax::html) == "<label for=\"\"></label>" &&
               text("br", core::EmmetSyntax::html) == "<br>",
           "html keeps class, for, component names and void elements as before");
    expect(text("select:d", core::EmmetSyntax::jsx) == "(refused)" &&
               text("p.{a", core::EmmetSyntax::jsx) == "(refused)",
           "jsx refuses the boolean mark and an unclosed expression like html");
}

[[nodiscard]] SettingsReading with_features(std::initializer_list<std::string_view> names)
{
    auto settings = core::default_editor_settings();
    for (const std::string_view name : names)
    {
        const bool off = name.starts_with("no_");
        const auto feature = core::feature_named(off ? name.substr(3) : name);
        expect(feature.has_value(), "the test names a feature");
        if (feature.has_value())
        {
            settings = core::feature_set(std::move(settings), feature.value(), !off);
        }
    }
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

// `|` の位置（行と桁・ASCII だけの本文）。
[[nodiscard]] core::TextPosition caret_of(std::string_view marked_text)
{
    const std::size_t at = marked_text.find('|');
    const std::string_view head = marked_text.substr(0, at);
    const std::size_t line_start = head.rfind('\n');
    const std::size_t lines = static_cast<std::size_t>(std::ranges::count(head, '\n')) + 1U;
    const std::size_t column =
        at - (line_start == std::string_view::npos ? 0U : line_start + 1U) + 1U;
    return core::TextPosition{core::LineNumber{lines}, core::Column{column}};
}

[[nodiscard]] std::string unmarked(std::string_view marked_text)
{
    std::string text(marked_text);
    text.erase(text.find('|'), 1);
    return text;
}

void opened(Editing &editing, std::string_view path, std::string_view marked_text)
{
    editing.files().hold_at(std::string(path), Bytes{unmarked(marked_text)});
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(path).value()});
    applied(editing.controller(),
            app::PlaceCaret{caret_of(marked_text), core::SelectionAnchoring::collapse});
}

[[nodiscard]] std::string body(Editing &editing)
{
    return vim_body(editing.controller().frame());
}

// features の設定で marked を開いて Tab を 1 回押した本文。
[[nodiscard]] std::string tabbed(std::initializer_list<std::string_view> features,
                                 std::string_view path, std::string_view marked_text)
{
    Editing editing(with_features(features));
    opened(editing, path, marked_text);
    applied(editing.controller(), app::ShiftIndent{core::IndentShift::deeper});
    return body(editing);
}

// F1 の一覧の展開の本文（F1 はスイッチに依らない）。
[[nodiscard]] std::string listed(std::string_view path, std::string_view marked_text)
{
    Editing editing;
    opened(editing, path, marked_text);
    applied(editing.controller(), app::ExpandAbbreviation{});
    return body(editing);
}

// Ctrl+E（窓の press_key と同じ判定・controller の問いの 1 本）の本文。
[[nodiscard]] std::string pressed(std::initializer_list<std::string_view> features,
                                  std::string_view path, std::string_view marked_text)
{
    Editing editing(with_features(features));
    opened(editing, path, marked_text);
    if (editing.controller().takes_operation_key(core::EditorOperation::expand_abbreviation))
    {
        applied(editing.controller(), app::ExpandAbbreviation{});
    }
    return body(editing);
}

[[nodiscard]] std::string expected_of(TabOutcome outcome,
                                      std::initializer_list<std::string_view> on,
                                      std::string_view path, std::string_view marked_text)
{
    return outcome == TabOutcome::expand ? listed(path, marked_text)
                                         : tabbed(on, path, marked_text);
}

// JSX・TSX の Tab の線（VS Code と同じ・D184）。広げない行は Tab の本文が emmettab を切った Tab と
// 1 バイトも違わない。
void verify_jsx_tab_line()
{
    for (const auto &[number, path, marked_text, standard, strict] : jsx_tab_cases)
    {
        const std::string label = "row " + std::to_string(number) + " " + std::string(marked_text);
        expect(tabbed({"emmetjsx"}, path, marked_text) ==
                   expected_of(standard, {"emmetjsx", "no_emmettab"}, path, marked_text),
               ("the default JSX Tab follows the VS Code line: " + label).c_str());
        expect(tabbed({"emmetjsx", "emmetstrict"}, path, marked_text) ==
                   expected_of(strict, {"emmetjsx", "no_emmettab"}, path, marked_text),
               ("emmetstrict JSX Tab follows the strict line: " + label).c_str());
        expect(tabbed({}, path, marked_text) == tabbed({"no_emmet"}, path, marked_text),
               ("without emmetjsx the JSX Tab is plain: " + label).c_str());
    }
    expect(tabbed({"emmetjsx"}, jsx_path, "return <ul>li*3|\n") ==
               "return <ul><li></li>\n<li></li>\n<li></li>\n",
           "the JSX Tab after a tag expands the list");
    expect(tabbed({"emmetjsx"}, jsx_path, "return <form>label.a|\n") ==
               "return <form><label htmlFor=\"\" className=\"a\"></label>\n",
           "the JSX Tab writes the jsx form");
    expect(tabbed({"emmetjsx"}, jsx_path, "const x = foo|\n") == "const x = <foo></foo>\n" &&
               tabbed({"emmetjsx"}, jsx_path, "console.log|\n") ==
                   "<console className=\"log\"></console>\n" &&
               tabbed({"emmetjsx"}, jsx_path, "const f = () => li|\n") ==
                   "const f = () => <li></li>\n",
           "the JSX Tab expands in the code like VS Code (D184)");
    expect(tabbed({"emmetjsx", "emmetstrict"}, jsx_path, "const x = foo|\n") == "const x = foo\t\n",
           "emmetstrict keeps the Tab in the code");
}

// 純関数の線（controller を通さない）。遡りは html と同じ 1 本（`<` にも `>` にも当たらなければ
// 広げる・D184）で、jsx だけの違いは `{` で始まる記法を断る所（VS Code の jsx の線と同じ）。
void verify_jsx_pure_line()
{
    const auto claims =
        [](std::string_view earlier, std::string_view before, core::EmmetSyntax syntax)
    {
        return core::emmet_tab_claim(core::EmmetTabRequest{earlier, before, true, "", syntax,
                                                           core::MarkupPlace::text, false, false})
            .has_value();
    };
    expect(claims("", "foo", core::EmmetSyntax::html) &&
               claims("", "foo", core::EmmetSyntax::jsx) &&
               claims("const x = ", "foo", core::EmmetSyntax::jsx) &&
               claims("const f = () => ", "li", core::EmmetSyntax::jsx) &&
               claims("<ul>", "li", core::EmmetSyntax::jsx) &&
               claims("a => <b>", "i", core::EmmetSyntax::jsx),
           "JSX backtracks like html and expands in the code like VS Code (D184)");
    expect(!claims("<div ", "a", core::EmmetSyntax::jsx) &&
               !claims("<p>", "{x}", core::EmmetSyntax::jsx) &&
               claims("<p>", "{x}", core::EmmetSyntax::html),
           "JSX does not take a tag interior nor an abbreviation that starts with {");
}

// 切り替え: emmetjsx は既定オフ（Tab と Ctrl+E は何もしない）・F1 はスイッチに依らない・Ctrl+E
// は Tab の線の外でも広げる・`.js` の文書は表に無い。
void verify_jsx_switches()
{
    expect(pressed({}, jsx_path, "const x = foo|\n") == "const x = foo\n" &&
               pressed({"emmetjsx"}, jsx_path, "const x = foo|\n") == "const x = <foo></foo>\n" &&
               pressed({"emmetjsx", "no_emmet"}, jsx_path, "div|\n") == "div\n",
           "Ctrl+E in JSX needs emmetjsx and emmet and ignores the Tab line");
    expect(listed(jsx_path, "label.a|\n") == "<label htmlFor=\"\" className=\"a\"></label>\n" &&
               listed(tsx_path, "br|\n") == "<br />\n" && listed(js_path, "div|\n") == "div\n" &&
               pressed({"emmetjsx"}, js_path, "div|\n") == "div\n",
           "F1 expands in .jsx and .tsx without the switch and a .js document is not a JSX one");
}

// Vue・Svelte: 既定オン・HTML の形・`<script>` `<style>` の中は Tab（区画のタグは大小を問わない）。
void verify_sections()
{
    for (const auto &[number, path, marked_text, standard, strict] : section_cases)
    {
        const std::string label = "row " + std::to_string(number) + " " + std::string(marked_text);
        expect(tabbed({}, path, marked_text) ==
                   expected_of(standard, {"no_emmettab"}, path, marked_text),
               ("the Vue and Svelte Tab expands only in the markup: " + label).c_str());
        expect(tabbed({"emmetstrict"}, path, marked_text) ==
                   expected_of(strict, {"no_emmettab"}, path, marked_text),
               ("emmetstrict in Vue and Svelte: " + label).c_str());
    }
    expect(tabbed({}, vue_path, "<template>\n  .box|\n") ==
                   "<template>\n  <div class=\"box\"></div>\n" &&
               tabbed({"no_emmetvue"}, vue_path, "<template>\n  div|\n") ==
                   tabbed({"no_emmet"}, vue_path, "<template>\n  div|\n") &&
               tabbed({"no_emmetsvelte"}, svelte_path, "div|\n") ==
                   tabbed({"no_emmet"}, svelte_path, "div|\n") &&
               pressed({}, vue_path, "<script>\ndiv|\n") == "<script>\n<div></div>\n" &&
               pressed({"no_emmetvue"}, vue_path, "div|\n") == "div\n",
           "Vue and Svelte write the html form, follow their switches and Ctrl+E is not bound "
           "to the template");
    expect(core::markup_section_mark("<script setup>") == core::MarkupPlace::embedded &&
               core::markup_section_mark("x</style> <p>") == core::MarkupPlace::text &&
               core::markup_section_mark("<scripts>") == std::nullopt &&
               core::markup_section_mark("<style></style><script>") == core::MarkupPlace::embedded,
           "the section mark is the last script or style tag of the line");
}

// 区画のタグを数十行遡る・片をまたぐ・キャレットの手前だけを読む（core::markup_section_place・
// 行を写さない）。
void verify_far_sections()
{
    std::string lines;
    for (int line = 0; line < 60; ++line)
    {
        lines += "  <p>line</p>\n";
    }
    const std::string far_template = "<template>\n" + lines + "  ul>li|\n";
    expect(tabbed({}, vue_path, far_template) == listed(vue_path, far_template) &&
               tabbed({}, vue_path, far_template) != tabbed({"no_emmet"}, vue_path, far_template) &&
               tabbed({}, vue_path, "<script>\n" + lines + "  ul>li|\n") ==
                   tabbed({"no_emmet"}, vue_path, "<script>\n" + lines + "  ul>li|\n"),
           "the section is found sixty lines up");
    const std::array<std::string_view, 3> split{"<p>x</p><scr", "ipt>\nlet a = 1;</sc",
                                                "ript>\n<p>"};
    const auto at = [&split](std::size_t piece, std::size_t offset)
    {
        std::size_t start = 0;
        for (std::size_t before = 0; before < piece; ++before)
        {
            start += split.at(before).size();
        }
        return core::markup_section_place(split, start + offset);
    };
    expect(at(1, 6) == core::MarkupPlace::embedded && at(2, 9) == core::MarkupPlace::text &&
               at(0, 12) == core::MarkupPlace::text && at(1, 2) == core::MarkupPlace::text &&
               core::markup_section_place({}, 0) == core::MarkupPlace::text,
           "the section tag is read across pieces and only before the caret");
}

// Vim の INSERT の `Ctrl+Y ,` も同じ鍵の言語の 1 本を読む（emmetjsx・emmetvue）。
void verify_vim_key()
{
    const auto typed = [](std::initializer_list<std::string_view> features, std::string_view path,
                          std::string text)
    {
        Editing editing(with_features(features));
        editing.files().hold_at(std::string(path), Bytes{std::move(text)});
        applied(editing.controller(), app::VisibleLines{vim_visible_lines});
        applied(editing.controller(), app::OpenDocument{core::FilePath::parse(path).value()});
        applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
        for (const core::VimKey &key : vim_keys_of("A<C-y>,<Esc>"))
        {
            static_cast<void>(editing.controller().apply_frame(app::VimKeyPress{key}));
        }
        return body(editing);
    };
    expect(typed({"emmetjsx"}, tsx_path, "p.a\n") == "<p className=\"a\"></p>\n" &&
               typed({}, tsx_path, "p.a\n") == "p.a,\n" &&
               typed({}, vue_path, "p.a\n") == "<p class=\"a\"></p>\n" &&
               typed({"no_emmetvue"}, vue_path, "p.a\n") == "p.a,\n",
           "Ctrl+Y , expands in TSX with emmetjsx and in Vue by default, not with no_emmetvue");
}
} // namespace

void verify_emmet_jsx()
{
    verify_upstream(jsx_cases);
    verify_upstream(expression_cases);
    verify_syntax_kept_apart();
    verify_jsx_tab_line();
    verify_jsx_pure_line();
    verify_jsx_switches();
    verify_sections();
    verify_far_sections();
    verify_vim_key();
}
} // namespace nenenib::tests
