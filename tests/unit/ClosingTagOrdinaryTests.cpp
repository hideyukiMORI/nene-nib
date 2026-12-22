// scope `--closing-tag` の通常モードの筋（#2128 の段 3・#2419・ADR 0209 の決定 3・4・7〜9 と段 3 の
// 追補）。採用案 `docs/design/2026-12-19-closing-tag.md` の §2 の表の 28 行を、文書を開いて最後の
// 1 字だけを打つ道で通す。ほかに undo と redo・スイッチ・IME の確定と貼り付けと複数の字・選択の
// 置き換え・言語サーバーの面との順・穴埋めの中・巨大な行・窓の上限・`:syntax off`・2 枠・Vim の
// fixture の再生の口で変わらない事・字句器を通した回数。OS
// のクリップボードには触らない（替え玉だけ）。
#include "CaretMotion.hpp"
#include "ClipboardAction.hpp"
#include "ClipboardOperation.hpp"
#include "Column.hpp"
#include "CommitText.hpp"
#include "DisplayForm.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "GiantLine.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentShift.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "MoveCaret.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "Scopes.hpp"
#include "SelectDisplay.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "ShiftIndent.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextPosition.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <optional>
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
using namespace std::string_view_literals;

constexpr std::string_view html_path = "C:\\work\\page.html";
constexpr std::string_view php_path = "C:\\work\\page.php";
constexpr std::string_view xml_path = "C:\\work\\data.xml";
constexpr std::string_view markdown_path = "C:\\work\\note.md";

// 文書・打つ前（`|` はキャレット）・打つ 1 字・打った後（`|` はキャレット）。
using Row = std::tuple<std::string_view, std::string_view, std::string_view, std::string_view>;

// 採用案 §2 の表の 1〜28 の順（27 の巨大な行は verify_giant_line）。
constexpr std::array<Row, 27> table{{
    {html_path, "<div|"sv, ">"sv, "<div>|</div>"sv},
    {html_path, "<div class=\"a\"|"sv, ">"sv, "<div class=\"a\">|</div>"sv},
    {html_path, "<a href=\"x|"sv, ">"sv, "<a href=\"x>|"sv},
    {html_path, "<br|"sv, ">"sv, "<br>|"sv},
    {html_path, "<BR|"sv, ">"sv, "<BR>|"sv},
    {html_path, "<img src=\"a\" /|"sv, ">"sv, "<img src=\"a\" />|"sv},
    {html_path, "<div|</div>"sv, ">"sv, "<div>|</div>"sv},
    {html_path, "<!-- <div| -->"sv, ">"sv, "<!-- <div>| -->"sv},
    {html_path, "<DIV|"sv, ">"sv, "<DIV>|</DIV>"sv},
    {html_path, "<script|"sv, ">"sv, "<script>|</script>"sv},
    {html_path, "<script>\nif (a <b|\n"sv, ">"sv, "<script>\nif (a <b>|\n"sv},
    {html_path, "<!DOCTYPE html|"sv, ">"sv, "<!DOCTYPE html>|"sv},
    {html_path, "<div></div|"sv, ">"sv, "<div></div>|"sv},
    {html_path, "<ul>\n  <li>a</li>\n  <|\n"sv, "/"sv, "<ul>\n  <li>a</li>\n  </ul>|\n"sv},
    {html_path, "<p><b>x<|"sv, "/"sv, "<p><b>x</b>|"sv},
    {html_path, "<div><|>"sv, "/"sv, "<div></div|>"sv},
    {html_path, "<script>\nvar a = 1;\n<|"sv, "/"sv, "<script>\nvar a = 1;\n</script>|"sv},
    {xml_path, "<item|"sv, ">"sv, "<item>|</item>"sv},
    {xml_path, "<a:b|"sv, ">"sv, "<a:b>|</a:b>"sv},
    {xml_path, "<Foo.Bar|"sv, ">"sv, "<Foo.Bar>|</Foo.Bar>"sv},
    {xml_path, "<br|"sv, ">"sv, "<br>|</br>"sv},
    {xml_path, "<?xml version=\"1.0\"?|"sv, ">"sv, "<?xml version=\"1.0\"?>|"sv},
    {php_path, "<?php echo 1; ?>\n<div|"sv, ">"sv, "<?php echo 1; ?>\n<div>|</div>"sv},
    {php_path, "<?php if ($a <b|"sv, ">"sv, "<?php if ($a <b>|"sv},
    {php_path, "<?php echo \"<div|"sv, ">"sv, "<?php echo \"<div>|"sv},
    {markdown_path, "<div|"sv, ">"sv, "<div>|"sv},
    {html_path, "<b|hello"sv, ">"sv, "<b>|</b>hello"sv},
}};

// 表の外: 行をまたぐ開きタグ・属性の値の中の `>`・閉じていないタグの無い `</`・コメントの中の
// `</`・`</` でない `/`・PHP の `</`・CRLF の文書・日本語の前後。
constexpr std::array<Row, 9> more_rows{{
    {html_path, "<div\n  class=\"a\"|\n"sv, ">"sv, "<div\n  class=\"a\">|</div>\n"sv},
    {html_path, "<div v-if=\"n > 0\"|"sv, ">"sv, "<div v-if=\"n > 0\">|</div>"sv},
    {html_path, "<p>a</p><|"sv, "/"sv, "<p>a</p></|"sv},
    {html_path, "<p><!-- <|"sv, "/"sv, "<p><!-- </|"sv},
    {html_path, "<p>a |"sv, "/"sv, "<p>a /|"sv},
    {php_path, "<ul>\n<?php f('<b>'); ?>\n<|"sv, "/"sv, "<ul>\n<?php f('<b>'); ?>\n</ul>|"sv},
    {html_path, "<ul>\r\n<li|\r\n"sv, ">"sv, "<ul>\r\n<li>|</li>\r\n"sv},
    {html_path, "<p>日本語<b|日本"sv, ">"sv, "<p>日本語<b>|</b>日本"sv},
    {html_path, "a > b|"sv, ">"sv, "a > b>|"sv},
}};

[[nodiscard]] SettingsReading with_close_tag(bool on)
{
    return SettingsReading{std::optional<core::EditorSettings>{
        core::feature_set(core::default_editor_settings(), core::EditorFeature::close_tag, on)}};
}

void type(Editing &editing, std::string_view text)
{
    applied(editing.controller(), app::InsertText{std::string(text)});
}

[[nodiscard]] std::string body(Editing &editing)
{
    const core::TextBuffer &text = editing.controller().text();
    return text.text_range(core::Offset{0}, core::Offset{text.size_bytes()});
}

// 本文とキャレット（`|` を打って見る・見た後の本文は使わない）。
[[nodiscard]] std::string marked_body(Editing &editing)
{
    type(editing, "|");
    return body(editing);
}

void place(Editing &editing, std::string_view before, core::SelectionAnchoring anchoring)
{
    const std::size_t line_start = before.rfind('\n');
    const std::string_view line =
        line_start == std::string_view::npos ? before : before.substr(line_start + 1U);
    const auto lines = static_cast<std::size_t>(std::ranges::count(before, '\n')) + 1U;
    const auto columns = static_cast<std::size_t>(std::ranges::count_if(
        line, [](char byte) { return (static_cast<unsigned char>(byte) & 0xC0U) != 0x80U; }));
    applied(editing.controller(),
            app::PlaceCaret{core::TextPosition{core::LineNumber{lines}, core::Column{columns + 1U}},
                            anchoring});
}

// path の文書を marked（`|` がキャレット）で開く。
void open_at(Editing &editing, std::string_view path, std::string_view marked)
{
    const std::size_t caret = marked.find('|');
    std::string text{marked};
    text.erase(caret, 1);
    editing.files().hold_at(std::string(path), Bytes{text});
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(path).value()});
    place(editing, marked.substr(0, caret), core::SelectionAnchoring::collapse);
}

[[nodiscard]] std::string after_typing(bool on, const Row &row)
{
    const auto &[path, before, typed, expected] = row;
    Editing editing(with_close_tag(on));
    open_at(editing, path, before);
    type(editing, typed);
    return marked_body(editing);
}

// 打った字だけが入った本文（`|` の前に入る）。
[[nodiscard]] std::string plain_typing(const Row &row)
{
    std::string text{std::get<1>(row)};
    return text.insert(text.find('|'), std::get<2>(row));
}

void verify_rows()
{
    const auto check = [](const Row &row)
    {
        const std::string got = after_typing(true, row);
        if (got != std::get<3>(row))
        {
            std::printf("ordinary closing tag %s -> %s\n", std::string(std::get<1>(row)).c_str(),
                        got.c_str());
        }
        expect(got == std::get<3>(row), "ordinary mode follows the adopted table (section 2)");
        expect(after_typing(false, row) == plain_typing(row),
               "with no_closetag the typed character is the only change");
    };
    std::ranges::for_each(table, check);
    std::ranges::for_each(more_rows, check);
}

void undo(Editing &editing)
{
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
}

// Ctrl+Z の 1 回目で閉じタグだけ、2 回目で打った字（D180 の (5)・採用案 §4.3）。
void verify_undo()
{
    const auto opened_typing = [](Editing &editing)
    {
        open_at(editing, html_path, "|\n");
        for (const std::string_view key : {"<"sv, "d"sv, "i"sv, "v"sv, ">"sv})
        {
            type(editing, key);
        }
    };
    Editing once;
    opened_typing(once);
    expect(body(once) == "<div></div>\n", "typing <div> key by key closes the tag");
    undo(once);
    expect(body(once) == "<div>\n", "the first undo takes only the closing tag");
    applied(once.controller(), app::HistoryAction{core::HistoryDirection::redo});
    expect(body(once) == "<div></div>\n", "redo brings the closing tag back without another one");
    undo(once);
    expect(marked_body(once) == "<div>|\n", "after the undo the caret is after the typed >");
    Editing twice;
    opened_typing(twice);
    type(twice, "h");
    type(twice, "i");
    expect(body(twice) == "<div>hi</div>\n", "typing goes on between the tags");
    undo(twice);
    expect(body(twice) == "<div></div>\n", "the text after the tag is its own undo unit");
    undo(twice);
    undo(twice);
    expect(body(twice) == "\n", "then the closing tag and the typed tag, one undo each");
    Editing name;
    open_at(name, html_path, "<ul><|\n");
    type(name, "/");
    undo(name);
    expect(marked_body(name) == "<ul></|\n", "undo after </ takes only the filled name");
}

// 打った字の道だけ: IME の確定・複数の字・貼り付けでは入れない。選択を `>` で置き換えたら入れる。
void verify_typed_only()
{
    Editing ime;
    open_at(ime, html_path, "<div|\n");
    applied(ime.controller(), app::CommitText{">"});
    expect(body(ime) == "<div>\n", "an IME commit of > adds no closing tag");
    Editing ime_tag;
    open_at(ime_tag, html_path, "|\n");
    applied(ime_tag.controller(), app::CommitText{"<div>"});
    expect(body(ime_tag) == "<div>\n", "an IME commit of a whole tag adds no closing tag");
    Editing several;
    open_at(several, html_path, "|\n");
    type(several, "<div>");
    expect(body(several) == "<div>\n", "an insertion of several characters adds no closing tag");
    Editing pasted;
    open_at(pasted, html_path, "<div|\n");
    pasted.clipboard().hold(std::string(">"));
    applied(pasted.controller(), app::ClipboardAction{app::ClipboardOperation::paste});
    expect(body(pasted) == "<div>\n", "a paste adds no closing tag");
    Editing selected;
    open_at(selected, html_path, "<div|XY\n");
    place(selected, "<divXY", core::SelectionAnchoring::extend);
    type(selected, ">");
    expect(marked_body(selected) == "<div>|</div>\n", "> typed over a selection closes the tag");
}

// 字句器を通すのは、`>` か `/` の 1 字で安い断りを全部通った打鍵の 1 回だけ（採用案 §5 の速さ）。
void verify_cost()
{
    const auto lexes = [](bool on, const Row &row)
    {
        const auto &[path, before, typed, expected] = row;
        Editing editing(with_close_tag(on));
        open_at(editing, path, before);
        const std::size_t first = editing.controller().markup_place_lexes();
        type(editing, typed);
        return editing.controller().markup_place_lexes() - first;
    };
    expect(lexes(true, {html_path, "<div|", ">", {}}) == 1U &&
               lexes(true, {html_path, "<ul><|", "/", {}}) == 1U,
           "a tag typed to its end reads the lexer once");
    expect(lexes(true, {html_path, "<div|", "a", {}}) == 0U &&
               lexes(true, {html_path, "<div|", " ", {}}) == 0U &&
               lexes(true, {html_path, "<div|", "=>", {}}) == 0U,
           "the other characters never read the lexer");
    expect(lexes(false, {html_path, "<div|", ">", {}}) == 0U &&
               lexes(true, {markdown_path, "<div|", ">", {}}) == 0U,
           "the switch off and another language refuse before the lexer");
    expect(lexes(true, {html_path, "a b|", ">", {}}) == 0U &&
               lexes(true, {html_path, "<p>a |", "/", {}}) == 0U &&
               lexes(true, {php_path, "<?php\n$a-|", ">", {}}) == 0U,
           "a > outside an open tag and a / without < refuse before the lexer");
}

// 巨大な行では入れず字句器も通さない（採用案 §2 の 27）。巨大な行の下のふつうの行では入れる。
void verify_giant_line()
{
    const std::string line(core::giant_line_threshold + 10U, 'q');
    const auto tail = [](std::string_view text, std::string_view before)
    {
        Editing editing;
        editing.files().hold_at(std::string(html_path), Bytes{std::string(text)});
        applied(editing.controller(), app::VisibleLines{vim_visible_lines});
        applied(editing.controller(), app::OpenDocument{core::FilePath::parse(html_path).value()});
        static_cast<void>(editing.controller().apply(app::SelectDisplay{core::DisplayForm::text}));
        place(editing, before, core::SelectionAnchoring::collapse);
        const std::size_t first = editing.controller().markup_place_lexes();
        type(editing, ">");
        const std::string out = body(editing);
        return std::pair{out.substr(out.size() - std::min<std::size_t>(out.size(), 11U)),
                         editing.controller().markup_place_lexes() - first};
    };
    const std::string giant = line + " <div";
    expect(tail(giant, giant) == std::pair{std::string("qqqqq <div>"), std::size_t{0}},
           "a giant line gets no closing tag and no lexer");
    const std::string below = line + "\n<div";
    expect(tail(below, below) == std::pair{std::string("<div></div>"), std::size_t{1}},
           "the line below a giant line closes the tag");
    const std::string long_line = "<!-- -->" + std::string(6'000U, 'q') + "<div";
    expect(tail(long_line, long_line).first == "<div></div>",
           "a line longer than the > window is read from its head");
}

// `</` の窓（手前 64 KiB）の中と外・遠くの開きタグ。
void verify_slash_window()
{
    const auto filled = [](std::size_t lines)
    {
        std::string text = "<section>\n";
        for (std::size_t line = 0; line < lines; ++line)
        {
            text += std::string(99U, 'x') + "\n";
        }
        text += "<";
        Editing editing;
        editing.files().hold_at(std::string(html_path), Bytes{text});
        applied(editing.controller(), app::VisibleLines{vim_visible_lines});
        applied(editing.controller(), app::OpenDocument{core::FilePath::parse(html_path).value()});
        applied(editing.controller(), app::MoveCaret{core::CaretMotion::document_end,
                                                     core::SelectionAnchoring::collapse});
        type(editing, "/");
        return body(editing).ends_with("\n</section>");
    };
    expect(filled(600U) && !filled(700U), "</ looks back 64 KiB and no further");
}

// `</` の窓の頭の行が巨大なら頭を次の行へ進める（1 行目が 16,385 字の minified HTML でも、その後の
// 64 KiB の中の `<section>` は補う）。巨大な行の中の開きタグは数えない（採用案 §9）。
void verify_giant_window_head()
{
    const std::string giant = "<html>" + std::string(core::giant_line_threshold + 10U, 'q');
    const auto slashed = [](const std::string &text)
    {
        Editing editing;
        editing.files().hold_at(std::string(html_path), Bytes{text});
        applied(editing.controller(), app::VisibleLines{vim_visible_lines});
        applied(editing.controller(), app::OpenDocument{core::FilePath::parse(html_path).value()});
        static_cast<void>(editing.controller().apply(app::SelectDisplay{core::DisplayForm::text}));
        applied(editing.controller(), app::MoveCaret{core::CaretMotion::document_end,
                                                     core::SelectionAnchoring::collapse});
        type(editing, "/");
        return body(editing);
    };
    expect(slashed(giant + "\n<section>\n  <p>a</p>\n<").ends_with("\n</section>") &&
               slashed(giant + "\n<section><").ends_with("\n<section></section>"),
           "</ past a giant first line completes the tag below it");
    expect(slashed(giant + "\n<p>a</p>\n<").ends_with("\n</"),
           "an open tag inside the giant line is not counted");
}

// `:syntax off` でも入る・2 枠で同じ文書を見ていても操作中の枠の打鍵だけ。
void verify_views()
{
    Editing colorless;
    open_at(colorless, html_path, "<div|\n");
    static_cast<void>(run_ex(colorless.controller(), "syntax off"));
    place(colorless, "<div", core::SelectionAnchoring::collapse);
    type(colorless, ">");
    expect(body(colorless) == "<div></div>\n", "closing tags do not depend on the syntax colors");
    Editing split;
    open_at(split, html_path, "<div|\n");
    applied(split.controller(), app::SplitPane{core::SplitLayout::vertical});
    type(split, ">");
    expect(marked_body(split) == "<div>|</div>\n", "a split view adds one closing tag");
}

// 穴埋めの場所の中の `>`: 閉じタグは場所の中の編集で、穴埋めは続く（採用案 §4.2）。
void verify_snippet()
{
    Editing editing;
    open_at(editing, html_path, "|\n");
    editing.controller().insert_snippet(core::OffsetRange{core::Offset{0}, core::Offset{0}},
                                        "${1:a} ${2:b}");
    type(editing, "<i");
    type(editing, ">");
    expect(editing.controller().snippet_active() && body(editing) == "<i></i> b\n",
           "a closing tag inside a field keeps the snippet going");
    type(editing, "x");
    applied(editing.controller(), app::ShiftIndent{core::IndentShift::deeper});
    type(editing, "y");
    expect(body(editing) == "<i>x</i> y\n", "Tab goes on to the next field after the closing tag");
}

// fixture の再生の口（press_vim_key・`vim_replay`）は打った鍵の入口（VimKeyPress）を通らないので、
// Vim の INSERT でも閉じタグは入らない（oracle の fixture の本文を変えない・Vim の INSERT の筋は
// ClosingTagVimTests.cpp・段 4）。
void verify_vim_unchanged()
{
    const auto typed = [](bool on)
    {
        Editing editing(with_close_tag(on));
        open_at(editing, html_path, "|\n");
        applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
        const std::size_t first = editing.controller().markup_place_lexes();
        vim_replay(editing.controller(), "i<div></<Esc>");
        expect(editing.controller().markup_place_lexes() == first, "Vim INSERT reads no lexer");
        return body(editing);
    };
    expect(typed(true) == "<div></\n" && typed(false) == typed(true),
           "Vim INSERT types > and / as before");
}

constexpr std::string_view slash_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["<","/",">"]}}}})";

// 補完を `<` `/` `>` で頼む言語サーバーを動かして marked を開く。
void serve_html(Editing &editing, std::string_view marked)
{
    open_at(editing, html_path, marked);
    editing.language_server().serve(app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    editing.language_server().serve(app::ServerMessage{std::string{slash_answer}});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
}

[[nodiscard]] SettingsReading served_settings(bool on)
{
    auto settings =
        core::feature_set(core::default_editor_settings(), core::EditorFeature::close_tag, on);
    settings.lsp = true;
    settings.lsp_commands = {{"html", std::string{R"("C:\tools\html-ls.exe" --stdio)"}}};
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

// 順（採用案 §4.2）: 閉じタグ → 言語サーバー。`</` を補った打鍵の `/` は面を開かず、待っていた面も
// 閉じる。補わなかった `/` と `>` は今までどおり頼む。
void verify_language_server()
{
    const auto asked = [](bool on, std::string_view marked, std::string_view key)
    {
        Editing editing(served_settings(on));
        serve_html(editing, marked);
        const auto count = [&editing]
        { return editing.language_server().requests("textDocument/completion").size(); };
        const std::size_t first = count();
        type(editing, key);
        return std::pair{count() - first, editing.controller().completion_open()};
    };
    const std::pair quiet{std::size_t{0}, false};
    const std::pair opened{std::size_t{1}, true};
    expect(asked(true, "<ul><|\n", "/") == quiet, "a / that fills the name asks no completion");
    expect(asked(false, "<ul><|\n", "/") == opened && asked(true, "a<|\n", "/") == opened,
           "a / that fills nothing asks as before");
    expect(asked(true, "<div|\n", ">") == opened, "> still reaches the language server");
    Editing waiting(served_settings(true));
    serve_html(waiting, "<ul>|\n");
    type(waiting, "<");
    const bool was_open = waiting.controller().completion_open();
    type(waiting, "/");
    expect(was_open && !waiting.controller().completion_open() && body(waiting) == "<ul></ul>\n",
           "the face asked by < closes when </ fills the name");
}
} // namespace

void verify_closing_tag_ordinary()
{
    verify_rows();
    verify_undo();
    verify_typed_only();
    verify_cost();
    verify_giant_line();
    verify_slash_window();
    verify_giant_window_head();
    verify_views();
    verify_snippet();
    verify_vim_unchanged();
    verify_language_server();
}
} // namespace nenenib::tests
