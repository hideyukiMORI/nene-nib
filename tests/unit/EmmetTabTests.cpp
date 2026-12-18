// scope `--emmet` の通常モードの Tab と Ctrl+E（#2366・#2321 の段 2b・D133・D177・ADR 0201 の
// 2026-12-18 の追補）。設計の文書 `docs/design/2026-12-17-emmet-keys.md` の §2 の例の表を、既定
// （VS Code の `emmet.triggerExpansionOnTab` と同じ）と厳しい線（`features=emmetstrict`）の 2
// 通りで 試す。広げる行は F1 の展開と同じ本文、広げない行は `features=no_emmettab` の Tab
// と同じ本文（ 1 バイトも変えない）を期待値にする。順（面 → 穴埋め → prefix → Emmet →
// 字下げ）・undo 1 回・ IME の変換中・格子表示・選択・複数行・スイッチと Ctrl+E も見る。
#include "AbbreviationAsk.hpp"
#include "Column.hpp"
#include "CompletionCommitKey.hpp"
#include "ComposeText.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "EmmetSyntax.hpp"
#include "EmmetTab.hpp"
#include "EmmetTabClaim.hpp"
#include "EmmetTabPlace.hpp"
#include "EmmetTabRequest.hpp"
#include "ExpandAbbreviation.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentShift.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "OpenCompletion.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "Scopes.hpp"
#include "SelectAll.hpp"
#include "SelectionAnchoring.hpp"
#include "ShiftIndent.hpp"
#include "TestSupport.hpp"
#include "TextPosition.hpp"
#include "UserSnippetBook.hpp"
#include "UserSnippetRead.hpp"
#include "UserSnippetSource.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

constexpr std::string_view html_path = "C:\\work\\page.html";
constexpr std::string_view php_path = "C:\\work\\page.php";
constexpr std::string_view xml_path = "C:\\work\\data.xml";
constexpr std::string_view markdown_path = "C:\\work\\note.md";
constexpr std::string_view text_path = "C:\\work\\note.txt";

// Tab の結果。expand は F1 と同じ本文、tab はスイッチ emmettab を切った Tab と同じ本文。
enum class TabOutcome : std::uint8_t
{
    expand,
    tab
};

// 表の 1 行（`|` がキャレット・設計の §2 の番号）。
using TabCase = std::tuple<int, std::string_view, std::string_view, TabOutcome, TabOutcome>;

constexpr TabOutcome expand = TabOutcome::expand;
constexpr TabOutcome indent = TabOutcome::tab;

// 設計の文書 §2 の誤爆の線引きの表（JSX の 25・26 は段 2f・選択の 15 は verify_quiet_states）。
// 4 つ目の欄が既定（VS Code）、5 つ目が厳しい線。
constexpr std::array table_cases{
    TabCase{1, html_path, "div|\n", expand, expand},
    TabCase{2, html_path, "    ul>li*3|\n", expand, expand},
    TabCase{3, html_path, ".box|\n", expand, expand},
    TabCase{4, html_path, "<li>a|\n", expand, expand},
    TabCase{5, html_path, "<p>Use a|\n", expand, indent},
    TabCase{6, html_path, "Hello world|\n", expand, indent},
    TabCase{7, html_path, "hello|\n", expand, indent},
    TabCase{8, html_path, "my-card|\n", expand, expand},
    TabCase{9, html_path, "see foo.bar|\n", expand, indent},
    TabCase{10, html_path, "div |\n", indent, indent},
    TabCase{11, html_path, "<div clas|\n", indent, indent},
    TabCase{12, html_path, "<a href=\"ul|\n", indent, indent},
    TabCase{13, html_path, "<!-- ul>li|\n", indent, indent},
    TabCase{14, html_path, "    |\n", indent, indent},
    TabCase{16, html_path, "di|v\n", expand, indent},
    TabCase{17, php_path, "<?php if ($a) { echo|\n", expand, indent},
    TabCase{18, php_path, "<?php header|\n", expand, indent},
    TabCase{19, php_path, "<?php $a = 1; ?>\nul>li|\n", expand, expand},
    TabCase{20, xml_path, "item|\n", expand, expand},
    TabCase{21, xml_path, "<name>value|\n", expand, indent},
    TabCase{22, xml_path, "<list>entry*2|\n", expand, expand},
    TabCase{23, markdown_path, "div|\n", indent, indent},
    // 表の外: `<script>` の中・コメントの次の行・XML の CDATA・isAbbreviationValid が断る記法・
    // 文書の言語でない。
    TabCase{101, html_path, "<script>\nul>li|\n", indent, indent},
    TabCase{102, html_path, "<!--\nul>li|\n", indent, indent},
    TabCase{103, xml_path, "<![CDATA[\nitem|\n", indent, indent},
    TabCase{104, html_path, "(foo)|\n", indent, indent},
    TabCase{105, html_path, "123|\n", indent, indent},
    TabCase{106, html_path, "<p>{{ title|\n", expand, indent},
    TabCase{108, text_path, "div|\n", indent, indent},
    TabCase{109, html_path, "<div>\n\tp|\n</div>\n", expand, expand},
    TabCase{110, html_path, "a => b|\n", expand, indent},
};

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
[[nodiscard]] core::TextPosition caret_of(std::string_view marked)
{
    const std::size_t at = marked.find('|');
    const std::string_view head = marked.substr(0, at);
    const std::size_t line_start = head.rfind('\n');
    const std::size_t lines = static_cast<std::size_t>(std::ranges::count(head, '\n')) + 1U;
    const std::size_t column =
        at - (line_start == std::string_view::npos ? 0U : line_start + 1U) + 1U;
    return core::TextPosition{core::LineNumber{lines}, core::Column{column}};
}

[[nodiscard]] std::string unmarked(std::string_view marked)
{
    std::string text(marked);
    text.erase(text.find('|'), 1);
    return text;
}

// path の文書を marked（`|` がキャレット）で開く。
void opened(Editing &editing, std::string_view path, std::string_view marked)
{
    editing.files().hold_at(std::string(path), Bytes{unmarked(marked)});
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(path).value()});
    applied(editing.controller(),
            app::PlaceCaret{caret_of(marked), core::SelectionAnchoring::collapse});
}

void tab(Editing &editing)
{
    applied(editing.controller(), app::ShiftIndent{core::IndentShift::deeper});
}

[[nodiscard]] std::string body(Editing &editing)
{
    return vim_body(editing.controller().frame());
}

// features の設定で marked を開いて Tab を 1 回押した本文。
[[nodiscard]] std::string tabbed(std::initializer_list<std::string_view> features,
                                 std::string_view path, std::string_view marked)
{
    Editing editing(with_features(features));
    opened(editing, path, marked);
    tab(editing);
    return body(editing);
}

// F1 の一覧の展開の本文（Markdown の行は F1 で広げる・F1 はスイッチに依らない）。
[[nodiscard]] std::string listed(std::string_view path, std::string_view marked)
{
    Editing editing;
    opened(editing, path, marked);
    applied(editing.controller(), app::ExpandAbbreviation{app::AbbreviationAsk::listed});
    return body(editing);
}

[[nodiscard]] std::string expected_of(TabOutcome outcome, std::string_view path,
                                      std::string_view marked)
{
    return outcome == TabOutcome::expand ? listed(path, marked)
                                         : tabbed({"no_emmettab"}, path, marked);
}

// §2 の表を既定と厳しい線で。広げない行は Tab の本文が emmettab を切った Tab と 1
// バイトも違わない。
void verify_table()
{
    for (const auto &[number, path, marked, vscode, strict] : table_cases)
    {
        const std::string label = "row " + std::to_string(number) + " " + std::string(marked);
        expect(tabbed({}, path, marked) == expected_of(vscode, path, marked),
               ("the default Tab follows VS Code: " + label).c_str());
        expect(tabbed({"emmetstrict"}, path, marked) == expected_of(strict, path, marked),
               ("emmetstrict Tab follows the strict line: " + label).c_str());
        expect(tabbed({"no_emmettab"}, path, marked) == tabbed({"no_emmet"}, path, marked),
               ("with the Tab switch or Emmet off the Tab is plain: " + label).c_str());
    }
    // 表の本文の見本（F1 の展開と比べるだけでは見えない形）。
    expect(tabbed({}, html_path, "div|\n") == "<div></div>\n" &&
               tabbed({}, html_path, "<li>a|\n") == "<li><a href=\"\"></a>\n" &&
               tabbed({}, html_path, "di|v\n") == "<di></di>v\n" &&
               tabbed({}, html_path, "div |\n") == "div \t\n",
           "the table rows give the VS Code text");
}

// `<div|` は `<` から置き換える（VS Code の `<(\w+)$`・`<<div></div>` にしない）。Markdown は
// emmetmarkdown をオンにすると Tab で広げる（設計の §2 の 24 は既定が VS Code と同じく広げ、
// 厳しい線は行の最初の字が `-` なので広げない）。
void verify_angle_and_markdown()
{
    expect(tabbed({}, html_path, "<div|\n") == "<div></div>\n" &&
               tabbed({"emmetstrict"}, html_path, "<div|\n") == "<div></div>\n",
           "<div then Tab expands from the angle bracket");
    expect(tabbed({"emmetmarkdown"}, markdown_path, "div|\n") == "<div></div>\n" &&
               tabbed({"emmetmarkdown"}, markdown_path, "- item|\n") == "- <item></item>\n" &&
               tabbed({"emmetmarkdown", "emmetstrict"}, markdown_path, "- item|\n") ==
                   tabbed({"no_emmettab"}, markdown_path, "- item|\n") &&
               tabbed({"emmetmarkdown", "no_emmet"}, markdown_path, "div|\n") ==
                   tabbed({}, markdown_path, "div|\n"),
           "Markdown expands with Tab only with emmetmarkdown (and emmet) on");
}

// 広げた後: undo 1 回で戻る・穴埋めが始まり次の Tab は跳び先へ（穴埋めが Emmet より先）。
void verify_undo_and_fields()
{
    Editing editing;
    opened(editing, html_path, "ul>li*2|\n");
    tab(editing);
    applied(editing.controller(), app::InsertText{"a"});
    tab(editing);
    applied(editing.controller(), app::InsertText{"b"});
    expect(body(editing) == "<ul>\n\t<li>a</li>\n\t<li>b</li>\n</ul>\n",
           "after the expansion Tab walks the fields before Emmet (a is not expanded)");
    Editing undone;
    opened(undone, html_path, "ul>li|\n");
    tab(undone);
    applied(undone.controller(), app::HistoryAction{core::HistoryDirection::undo});
    expect(body(undone) == "ul>li\n", "one undo brings back the abbreviation expanded with Tab");
}

// Tab が Emmet を見ない状態（どれも emmettab を切った Tab と同じ本文）: IME の変換中・格子表示・
// 選択（1 行の中と複数行）・Shift+Tab。
void verify_quiet_states()
{
    const auto composing = [](std::initializer_list<std::string_view> features)
    {
        Editing editing(with_features(features));
        opened(editing, html_path, "div|\n");
        applied(editing.controller(), app::ComposeText{composed_of("あ", {}, 0)});
        tab(editing);
        return body(editing);
    };
    expect(composing({}) == composing({"no_emmettab"}), "an IME composition keeps Tab as before");
    const auto ex_then_tab = [](std::initializer_list<std::string_view> features,
                                std::string_view marked, std::string_view ex)
    {
        Editing editing(with_features(features));
        opened(editing, html_path, marked);
        static_cast<void>(run_ex(editing.controller(), std::string(ex)));
        applied(editing.controller(),
                app::PlaceCaret{caret_of(marked), core::SelectionAnchoring::collapse});
        tab(editing);
        return body(editing);
    };
    expect(ex_then_tab({}, "div|\n", "set display=grid") ==
               ex_then_tab({"no_emmettab"}, "div|\n", "set display=grid"),
           "the grid display keeps Tab as before");
    const auto selected = [](std::initializer_list<std::string_view> features,
                             std::string_view marked, core::TextPosition from)
    {
        Editing editing(with_features(features));
        opened(editing, html_path, marked);
        applied(editing.controller(), app::PlaceCaret{from, core::SelectionAnchoring::extend});
        tab(editing);
        return body(editing);
    };
    const core::TextPosition line_head{core::LineNumber{1}, core::Column{1}};
    expect(selected({}, "div|\n", line_head) == selected({"no_emmettab"}, "div|\n", line_head) &&
               selected({}, "ul\nli|\n", line_head) ==
                   selected({"no_emmettab"}, "ul\nli|\n", line_head),
           "a selection in one line or over lines keeps Tab as indent (D144)");
    Editing back(with_features({}));
    opened(back, html_path, "div|\n");
    applied(back.controller(), app::ShiftIndent{core::IndentShift::shallower});
    expect(body(back) == "div\n", "Shift+Tab does not expand");
}

// 順: 自分で登録したスニペットの prefix は Emmet より先。補完の面は既定で面の確定（D110）、
// emmetfirst をオンにすると記号を含む省略記法だけ Emmet が先。
void verify_order()
{
    Editing editing;
    opened(editing, html_path, "|\n");
    static_cast<void>(editing.controller().apply_frame(app::OpenCompletion{}));
    std::vector<core::UserSnippetSource> sources;
    sources.push_back(core::UserSnippetSource{
        "html.json", std::string(R"j({"Div": {"prefix": "div", "body": "DIV"}})j")});
    editing.snippets().serve(core::user_snippet_book(sources));
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    applied(editing.controller(), app::InsertText{"div"});
    tab(editing);
    expect(body(editing) == "DIV\n", "a user snippet prefix wins over Emmet");
    const auto face_takes =
        [](std::initializer_list<std::string_view> features, std::string_view marked)
    {
        Editing face(with_features(features));
        opened(face, html_path, marked);
        static_cast<void>(face.controller().apply_frame(app::OpenCompletion{}));
        face.snippets().serve(core::user_snippet_book({}));
        static_cast<void>(face.controller().apply_frame(app::WorkCompleted{}));
        static_cast<void>(face.controller().apply_frame(app::OpenCompletion{}));
        return face.controller().completion_active() &&
               face.controller().completion_commits(app::CompletionCommitKey::tab);
    };
    expect(face_takes({}, "links\nul>li|\n"),
           "by default a shown completion list takes Tab before Emmet (D110)");
    expect(!face_takes({"emmetfirst"}, "links\nul>li|\n"),
           "with emmetfirst an abbreviation with symbols goes to Emmet");
    expect(face_takes({"emmetfirst"}, "links\nli|\n"),
           "with emmetfirst a plain word still commits the completion list");
}

// Ctrl+E（鍵の口）: 鍵で広げる言語でスイッチ emmet がオンのときだけ広げ、ほかは何もしない（知らせ
// も出さない）。F1 の一覧はスイッチに依らない。
void verify_control_e()
{
    const auto pressed = [](std::initializer_list<std::string_view> features, std::string_view path,
                            std::string_view marked, app::AbbreviationAsk ask)
    {
        Editing editing(with_features(features));
        opened(editing, path, marked);
        applied(editing.controller(), app::ExpandAbbreviation{ask});
        const auto &message = editing.controller().frame().command_message;
        return std::pair{body(editing), message.has_value()};
    };
    const auto key = app::AbbreviationAsk::key;
    expect(pressed({}, html_path, "<p>Use a|\n", key) ==
                   std::pair{std::string("<p>Use <a href=\"\"></a>\n"), false} &&
               pressed({"emmetstrict", "no_emmettab"}, html_path, "hello|\n", key).first ==
                   "<hello></hello>\n",
           "Ctrl+E expands without the Tab line and without the Tab switch");
    expect(pressed({}, text_path, "div|\n", key) == std::pair{std::string("div\n"), false} &&
               pressed({}, markdown_path, "div|\n", key) ==
                   std::pair{std::string("div\n"), false} &&
               pressed({"no_emmet"}, html_path, "div|\n", key) ==
                   std::pair{std::string("div\n"), false},
           "Ctrl+E outside the key languages or with emmet off does nothing and says nothing");
    expect(pressed({"no_emmet"}, html_path, "div|\n", app::AbbreviationAsk::listed).first ==
               "<div></div>\n",
           "the F1 command still expands with emmet off");
}

// 純関数の線の見本（controller を通さない・遡りの上限と `\` で逃がした `<`）。
void verify_pure_line()
{
    const auto claims = [](std::string_view earlier, std::string_view before)
    {
        return core::emmet_tab_claim(core::EmmetTabRequest{earlier, before, true, "",
                                                           core::EmmetSyntax::html,
                                                           core::EmmetTabPlace::text, false})
            .has_value();
    };
    const std::string far = "<p " + std::string(core::emmet_tab_backtrack_limit, 'x') + " ";
    expect(!claims("", "<p x a") && claims(far, "a") && claims("", "\\<p x a"),
           "the location check walks back to an unescaped < within the VS Code limit");
    expect(core::emmet_symbolic("ul>li") && core::emmet_symbolic(".a") &&
               !core::emmet_symbolic("my-card") && !core::emmet_symbolic("a:link"),
           "symbols are > + ^ * ( ) . # [ ] { } $ @ !");
}
} // namespace

void verify_emmet_tab()
{
    verify_table();
    verify_angle_and_markdown();
    verify_undo_and_fields();
    verify_quiet_states();
    verify_order();
    verify_control_e();
    verify_pure_line();
}
} // namespace nenenib::tests
