// scope `--closing-tag` の契約（#2128 の段 2・ADR 0209・D180・D181）。閉じタグを入れるかは core の
// closing_tag_for の 1 本で、採用案 `docs/design/2026-12-19-closing-tag.md` の §2 の例の表（28 行・
// Vim の行は無い）を純関数の表の試験にする。期待は「打った後」の本文で、`|` はキャレット。ほかに
// 空要素の 13 個と大文字・引用符・名前の字・`</` の積み下ろし・窓の頭の字句の状態・窓の上限の前後・
// 巨大な行。Emmet と共用の読み（MarkupTagScan）は `--emmet` が期待を変えずに縛る。controller の筋は
// ClosingTagOrdinaryTests.cpp（通常モード・段 3）。
#include "ClosingTag.hpp"
#include "ClosingTagClose.hpp"
#include "ClosingTagInsert.hpp"
#include "ClosingTagName.hpp"
#include "ClosingTagRequest.hpp"
#include "EmmetSyntax.hpp"
#include "Language.hpp"
#include "LexKind.hpp"
#include "LexState.hpp"
#include "Lexer.hpp"
#include "MarkupPlace.hpp"
#include "MarkupTagScan.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using namespace std::string_view_literals;

constexpr std::optional<core::LexState> line_head = core::LexState{};
// 巨大な行（字句器を通さない行・場所を見分けられない）。
constexpr std::optional<core::LexState> giant = std::nullopt;

// 言語・窓の頭の字句の状態・打つ前と打った字（窓）・キャレットの後ろ・打った後（`|`
// はキャレット）。
using Row = std::tuple<core::Language, std::optional<core::LexState>, std::string_view,
                       std::string_view, std::string_view>;

// 採用案 §2 の表の 1〜28 の順。
constexpr std::array<Row, 28> table{{
    {core::Language::html, line_head, "<div>"sv, ""sv, "<div>|</div>"sv},
    {core::Language::html, line_head, "<div class=\"a\">"sv, ""sv, "<div class=\"a\">|</div>"sv},
    {core::Language::html, line_head, "<a href=\"x>"sv, ""sv, "<a href=\"x>|"sv},
    {core::Language::html, line_head, "<br>"sv, ""sv, "<br>|"sv},
    {core::Language::html, line_head, "<BR>"sv, ""sv, "<BR>|"sv},
    {core::Language::html, line_head, "<img src=\"a\" />"sv, ""sv, "<img src=\"a\" />|"sv},
    {core::Language::html, line_head, "<div>"sv, "</div>"sv, "<div>|</div>"sv},
    {core::Language::html, line_head, "<!-- <div>"sv, " -->"sv, "<!-- <div>| -->"sv},
    {core::Language::html, line_head, "<DIV>"sv, ""sv, "<DIV>|</DIV>"sv},
    {core::Language::html, line_head, "<script>"sv, ""sv, "<script>|</script>"sv},
    {core::Language::html, line_head, "<script>\nif (a <b>"sv, ""sv, "<script>\nif (a <b>|"sv},
    {core::Language::html, line_head, "<!DOCTYPE html>"sv, ""sv, "<!DOCTYPE html>|"sv},
    {core::Language::html, line_head, "<div></div>"sv, ""sv, "<div></div>|"sv},
    {core::Language::html, line_head, "<ul>\n  <li>a</li>\n  </"sv, ""sv,
     "<ul>\n  <li>a</li>\n  </ul>|"sv},
    {core::Language::html, line_head, "<p><b>x</"sv, ""sv, "<p><b>x</b>|"sv},
    {core::Language::html, line_head, "<div></"sv, ">"sv, "<div></div|>"sv},
    {core::Language::html, line_head, "<script>\nvar a = 1;\n</"sv, ""sv,
     "<script>\nvar a = 1;\n</script>|"sv},
    {core::Language::xml, line_head, "<item>"sv, ""sv, "<item>|</item>"sv},
    {core::Language::xml, line_head, "<a:b>"sv, ""sv, "<a:b>|</a:b>"sv},
    {core::Language::xml, line_head, "<Foo.Bar>"sv, ""sv, "<Foo.Bar>|</Foo.Bar>"sv},
    {core::Language::xml, line_head, "<br>"sv, ""sv, "<br>|</br>"sv},
    {core::Language::xml, line_head, "<?xml version=\"1.0\"?>"sv, ""sv,
     "<?xml version=\"1.0\"?>|"sv},
    {core::Language::php, line_head, "<?php echo 1; ?>\n<div>"sv, ""sv,
     "<?php echo 1; ?>\n<div>|</div>"sv},
    {core::Language::php, line_head, "<?php if ($a <b>"sv, ""sv, "<?php if ($a <b>|"sv},
    {core::Language::php, line_head, "<?php echo \"<div>"sv, ""sv, "<?php echo \"<div>|"sv},
    {core::Language::markdown, line_head, "<div>"sv, ""sv, "<div>|"sv},
    {core::Language::html, giant, "<div>"sv, ""sv, "<div>|"sv},
    {core::Language::html, line_head, "<b>"sv, "hello"sv, "<b>|</b>hello"sv},
}};

// 打った後の本文（`|` はキャレット）。閉じタグはキャレットの後ろへ、補った名前はキャレットの前へ。
[[nodiscard]] std::string typed(core::Language language, std::optional<core::LexState> begin,
                                std::string_view before, std::string_view after)
{
    const auto insert =
        core::closing_tag_for(core::ClosingTagRequest{before, begin, after, language});
    std::string out{before};
    if (!insert.has_value())
    {
        return out + "|" + std::string{after};
    }
    if (const auto *close = std::get_if<core::ClosingTagClose>(&insert.value()))
    {
        return out + "|" + close->text + std::string{after};
    }
    return out + std::get<core::ClosingTagName>(insert.value()).text + "|" + std::string{after};
}

[[nodiscard]] std::string html(std::string_view before, std::string_view after = {})
{
    return typed(core::Language::html, line_head, before, after);
}

[[nodiscard]] std::string xml(std::string_view before, std::string_view after = {})
{
    return typed(core::Language::xml, line_head, before, after);
}

void verify_table()
{
    std::size_t matched = 0;
    for (const auto &[language, begin, before, after, expected] : table)
    {
        const std::string got = typed(language, begin, before, after);
        matched += got == expected ? 1U : 0U;
        if (got != expected)
        {
            std::printf("closing tag row %.*s -> %s\n", static_cast<int>(before.size()),
                        before.data(), got.c_str());
        }
    }
    expect(matched == table.size(), "every row of the adopted table (section 2) holds");
}

// 空要素の 13 個（大文字も）は入れず、表に無い名前（古い `param`）と XML は入れる。
void verify_void_elements()
{
    constexpr std::array names{"area"sv,   "base"sv,  "br"sv,    "col"sv,  "embed"sv,
                               "hr"sv,     "img"sv,   "input"sv, "link"sv, "meta"sv,
                               "source"sv, "track"sv, "wbr"sv};
    std::size_t kept = 0;
    for (const std::string_view name : names)
    {
        std::string upper{name};
        for (char &letter : upper)
        {
            letter = static_cast<char>(letter - 'a' + 'A');
        }
        const std::string lower_tag = "<" + std::string{name} + ">";
        const std::string upper_tag = "<" + upper + " a=\"1\">";
        kept += html(lower_tag) == lower_tag + "|" && html(upper_tag) == upper_tag + "|" &&
                        xml(lower_tag) == lower_tag + "|</" + std::string{name} + ">"
                    ? 1U
                    : 0U;
    }
    expect(kept == names.size() && core::markup_void_element("Wbr") &&
               !core::markup_void_element("param") && html("<param>") == "<param>|</param>",
           "the 13 void elements of HTML (any case) get no closing tag; XML closes them");
}

// 引用符・行をまたぐ開きタグ・自己終了・閉じタグの綴りの比べ。
void verify_open_tags()
{
    expect(html("<div title=\"a>b\">") == "<div title=\"a>b\">|</div>" &&
               html("<div title='a\"b'>") == "<div title='a\"b'>|</div>" &&
               html("<a href='x>") == "<a href='x>|",
           "a > inside a quoted value neither ends the tag nor gets a closing tag");
    expect(html("<div\n  class=\"a\"\n>") == "<div\n  class=\"a\"\n>|</div>" &&
               html("<my-card>") == "<my-card>|</my-card>" && html("<a:b.c>") == "<a:b.c>|</a:b.c>",
           "an open tag over lines and names with - : . are closed as typed");
    expect(html("<br/>") == "<br/>|" && xml("<item/>") == "<item/>|" &&
               xml("<item />") == "<item />|" && html("a >") == "a >|" && html("<>") == "<>|" &&
               html("\\<div>") == "\\<div>|",
           "self closing, a lone > and an escaped < get nothing");
    expect(html("<div>", "</DIV>") == "<div>|</DIV>" &&
               html("<div>", "</divx>") == "<div>|</div></divx>" &&
               xml("<a>", "</A>") == "<a>|</a></A>" && xml("<a>", "</a>") == "<a>|</a>",
           "the same closing tag right after the caret folds ASCII case in HTML only");
}

// `</` の積み下ろし。数えないもの（空要素・自己終了・コメント・引用符・宣言・処理命令）。
void verify_slash()
{
    expect(html("a/") == "a/|" && html("</") == "</|" && html("<div></div></") == "<div></div></|",
           "a slash not after < and nothing open complete nothing");
    expect(
        html("<div><br><img/><!-- <p> --><!DOCTYPE x><?pi <em> ?><span title=\"<em>\"></span></") ==
            "<div><br><img/><!-- <p> --><!DOCTYPE x><?pi <em> ?><span "
            "title=\"<em>\"></span></div>|",
        "void, self closing, comments, declarations, instructions and quotes are not counted");
    expect(html("<div><p>x</div></") == "<div><p>x</div></|" &&
               html("<div><P>x</p></") == "<div><P>x</p></div>|" &&
               xml("<Item><item></item></") == "<Item><item></item></Item>|" &&
               xml("<a><b></B></") == "<a><b></B></b>|",
           "a closing tag drops the innermost same name (HTML folds case, XML does not)");
    expect(html("<div><!-- </") == "<div><!-- </|" &&
               html("<div><style>p{}</") == "<div><style>p{}</style>|" &&
               typed(core::Language::php, line_head, "<div><?php $a </", "") == "<div><?php $a </|",
           "</ completes nothing in a comment or PHP code and only the element in style");
    expect(xml("<a><![CDATA[ <b> ]]></") == "<a><![CDATA[ <b> ]]></a>|" &&
               xml("<a><![CDATA[ </") == "<a><![CDATA[ </|" &&
               html("<a><![CDATA[ <b> ]]></") == "<a><![CDATA[ <b> ]]></a>|",
           "CDATA is skipped in XML and completes nothing inside");
}

// 窓の頭の字句の状態から読み始める（コメント・`<script>` の中身・PHP のコードの途中）。
void verify_window_begin()
{
    const core::LexState comment = core::lex_state(core::Language::html, {}, "<!--");
    const core::LexState script = core::lex_state(core::Language::html, {}, "<script>");
    const core::LexState php = core::lex_state(core::Language::php, {}, "<?php");
    expect(comment.kind == core::LexKind::block_comment && script.kind == core::LexKind::raw_string,
           "the states at the window head are a comment and the script contents");
    expect(typed(core::Language::html, comment, "<p> --> <div></", "") == "<p> --> <div></div>|" &&
               typed(core::Language::html, script, "<p></script><b></", "") ==
                   "<p></script><b></b>|" &&
               typed(core::Language::html, script, "<p></", "") == "<p></|" &&
               typed(core::Language::php, php, "$a = '<p>'; ?><div></", "") ==
                   "$a = '<p>'; ?><div></div>|",
           "a window that starts in a comment, script or PHP skips to their end");
    expect(core::markup_place(core::Language::html, {}, "<!--\n<div") ==
                   core::MarkupPlace::comment &&
               core::markup_place(core::Language::html, {}, "<!--\r\n-->\r\n<div") ==
                   core::MarkupPlace::text &&
               core::markup_place(core::Language::xml, {}, "<![CDATA[\n") ==
                   core::MarkupPlace::embedded &&
               core::markup_place(core::Language::php, {}, "<?php\n$a") == core::MarkupPlace::code,
           "the place walks the window line by line from its head state");
}

// 窓の上限の前後（`</` は手前 64 KiB の中だけ・行の頭に揃える）と言語の表。
void verify_limits()
{
    const auto completed = [](std::size_t filler)
    {
        const std::string text = "<section>\n" + std::string(filler, 'x') + "\n</";
        const std::size_t from = text.size() - std::min(text.size(), core::closing_tag_scan_limit);
        const std::string_view read = std::string_view{text}.substr(from);
        const auto head = core::closing_tag_window_head(read, from == 0 || text[from - 1] == '\n');
        if (!head.has_value())
        {
            return std::string{"no window"};
        }
        return typed(core::Language::html, line_head, read.substr(head.value()), "");
    };
    const std::size_t inside = core::closing_tag_scan_limit - 13U;
    expect(completed(inside).ends_with("</section>|") && completed(inside + 1U).ends_with("\n</|"),
           "</ sees an open tag just inside the 64 KiB window and not one just outside");
    expect(core::closing_tag_window_head("ab\ncd", false) == 3U &&
               core::closing_tag_window_head("abcd", true) == 0U &&
               !core::closing_tag_window_head("abcd", false).has_value() &&
               core::closing_tag_open_limit == 4'096U && core::closing_tag_scan_limit == 65'536U,
           "the window starts at a line head");
    expect(core::closing_tag_syntax(core::Language::html) == core::EmmetSyntax::html &&
               core::closing_tag_syntax(core::Language::php) == core::EmmetSyntax::html &&
               core::closing_tag_syntax(core::Language::xml) == core::EmmetSyntax::xml &&
               !core::closing_tag_syntax(core::Language::markdown).has_value() &&
               !core::closing_tag_syntax(core::Language::vue).has_value(),
           "HTML, PHP and XML only (Markdown is off)");
}

// 表の外で安い断りに掛かる窓（引用符の中・閉じタグの頭・自己終了・開きタグの外）。
constexpr std::array refused_windows{"<a href='x>"sv, "<a href=\"x>"sv, "<div></div>"sv,
                                     "</div>"sv,      "<br/>"sv,        "<item />"sv,
                                     "a >"sv,         "<>"sv,           "\\<div>"sv};

// 安い断り（段 3）は必要な条件だけ: 表の全行で「安い断りが偽なら closing_tag_for も値なし」が
// 成り立ち（偽 → 偽の向きだけ）、入れる行はどれも通る。開きタグの外の `>`・`</` でない
// `/`・引用符の 中・閉じタグの頭・自己終了は字句器の前で断る。
void verify_possible()
{
    const bool kept = std::ranges::all_of(
        table,
        [](const Row &row)
        {
            const auto &[language, begin, before, after, expected] = row;
            return core::closing_tag_possible(before) ||
                   !core::closing_tag_for(core::ClosingTagRequest{before, begin, after, language})
                        .has_value();
        });
    expect(kept && core::closing_tag_possible("<div>") && core::closing_tag_possible("x</"),
           "the cheap refusal never drops a row that closes");
    expect(!core::closing_tag_possible("") && !core::closing_tag_possible("<?php $a->") &&
               !core::closing_tag_possible("<p>a >") && !core::closing_tag_possible("a/") &&
               !core::closing_tag_possible("<div"),
           "a > outside a tag and a / without < are refused by the text alone");
    const bool refused = std::ranges::none_of(
        refused_windows,
        [](std::string_view before)
        {
            return core::closing_tag_possible(before) ||
                   core::closing_tag_for(
                       core::ClosingTagRequest{before, line_head, "", core::Language::html})
                       .has_value();
        });
    expect(refused,
           "a quoted >, a closing tag and a self closing tag are refused before the lexer");
}
} // namespace

void verify_closing_tag_contracts()
{
    verify_table();
    verify_void_elements();
    verify_open_tags();
    verify_slash();
    verify_window_begin();
    verify_limits();
    verify_possible();
    verify_closing_tag_ordinary();
    verify_closing_tag_vim();
}
} // namespace nenenib::tests
