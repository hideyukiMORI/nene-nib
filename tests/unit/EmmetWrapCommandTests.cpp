// scope `--emmet` の、操作「Emmet で包む」の controller の契約（#2473・#2321 の段 2d・ADR 0201 の
// 2026-12-25 の追補と、選択なしで今の行を包む 2026-12-27 の追補 2）。入力行
// 「包む省略記法: 」を開き、Enter で 1 回の編集で包む。Esc・読めない省略記法・包めない選択・全面の
// プレビューの間は本文を変えない。
#include "CancelCommand.hpp"
#include "CaretMotion.hpp"
#include "Column.hpp"
#include "CommandText.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "FilePath.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InputLinePrompt.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "MoveCaret.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "PreviewPlacement.hpp"
#include "SaveDocument.hpp"
#include "Scopes.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "SetPreviewPlacement.hpp"
#include "SubmitCommand.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "VimMode.hpp"
#include "VimState.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WrapAbbreviation.hpp"

#include <array>
#include <cstddef>
#include <iostream>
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

constexpr std::string_view html_path = "C:\\work\\page.html";
constexpr std::string_view text_path = "C:\\work\\note.txt";
constexpr std::string_view markdown_path = "C:\\work\\note.md";

void open_at(Editing &editing, std::string_view path, std::string_view body)
{
    editing.files().hold_at(std::string(path), Bytes{std::string(body)});
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(path).value()});
}

[[nodiscard]] std::string saved(Editing &editing, std::string_view path = html_path)
{
    applied(editing.controller(),
            app::SaveDocument{core::FilePath::parse(path).value(), core::TextEncoding::utf8});
    return editing.files().written();
}

[[nodiscard]] std::string notice(Editing &editing)
{
    const auto &message = editing.controller().frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

[[nodiscard]] bool asking(Editing &editing)
{
    const auto line = editing.controller().frame().command_line;
    return line.has_value() && line.value().prompt == core::InputLinePrompt::wrap_abbreviation;
}

void wrap(Editing &editing, std::string_view abbreviation)
{
    applied(editing.controller(), app::WrapAbbreviation{});
    expect(asking(editing), "the operation asks for the abbreviation in the input line");
    applied(editing.controller(), app::CommandText{std::string(abbreviation)});
    applied(editing.controller(), app::SubmitCommand{});
}

using Place = std::tuple<std::size_t, std::size_t>;

void select(Editing &editing, const Place &anchor, const Place &caret)
{
    const auto position = [](const Place &at)
    {
        return core::TextPosition{core::LineNumber{std::get<0>(at)}, core::Column{std::get<1>(at)}};
    };
    applied(editing.controller(),
            app::PlaceCaret{position(anchor), core::SelectionAnchoring::collapse});
    applied(editing.controller(),
            app::PlaceCaret{position(caret), core::SelectionAnchoring::extend});
}

// 通常モード: 選択（起点とキャレット・1 から数えた行と桁）・省略記法・包んだ後の本文。改行の形・複
// 数行の字下げ・行の途中で始まる選択・逆向きの選択・次の行頭で終わる選択。
void verify_ordinary_wraps()
{
    using Row = std::tuple<std::string_view, Place, Place, std::string_view, std::string_view>;
    constexpr std::array<Row, 9> rows{{
        {"one\ntwo\n", {1, 1}, {2, 4}, "ul>li*", "<ul>\n\t<li>one</li>\n\t<li>two</li>\n</ul>\n"},
        {"one\r\ntwo\r\n",
         {1, 1},
         {2, 4},
         "ul>li*",
         "<ul>\r\n\t<li>one</li>\r\n\t<li>two</li>\r\n</ul>\r\n"},
        {"\tone\n\t\ttwo\n\n\tthree\n",
         {1, 1},
         {4, 7},
         "div",
         "\t<div>\n\t\tone\n\t\t\ttwo\n\t\t\n\t\tthree\n\t</div>\n"},
        {"\tone\n\t\ttwo\n\n\tthree\n",
         {1, 1},
         {4, 7},
         "ul>li*",
         "\t<ul>\n\t\t<li>one</li>\n\t\t<li>\ttwo</li>\n\t\t<li>three</li>\n\t</ul>\n"},
        {"say hello now\n", {1, 5}, {1, 10}, "b", "say <b>hello</b> now\n"},
        {"say hello now\n", {1, 10}, {1, 5}, " b ", "say <b>hello</b> now\n"},
        {"  a one\n  two b\n", {1, 5}, {2, 6}, "p", "  a <p>\n  \tone\n  \ttwo\n  </p> b\n"},
        {"one\ntwo\nthree\n", {1, 1}, {3, 1}, "p*", "<p>one</p>\n<p>two</p>\nthree\n"},
        {"see www.x.com\n",
         {1, 5},
         {1, 14},
         "a",
         "see <a href=\"http://www.x.com\">www.x.com</a>\n"},
    }};
    for (const auto &[body, anchor, caret, abbreviation, expected] : rows)
    {
        Editing editing;
        open_at(editing, html_path, body);
        select(editing, anchor, caret);
        wrap(editing, abbreviation);
        const std::string got = saved(editing);
        if (got != expected)
        {
            std::cerr << abbreviation << "\n got: " << got << "\nwant: " << expected << '\n';
        }
        expect(got == expected && !asking(editing), "the selection is wrapped in one edit");
        applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
        expect(saved(editing) == body, "one undo brings the selection's text back");
    }
}

// Vim: VISUAL の字と行で包み、NORMAL に戻る。`u` 1 回で戻る。INSERT ではなく NORMAL
// なので、跳び先が 2 つ以上でも穴埋めを始めない。溜めた回数は捨てる。
void verify_vim_wraps()
{
    using Row = std::tuple<std::string_view, std::string_view, std::string_view, std::string_view>;
    constexpr std::array<Row, 5> rows{{
        {"say hello now\n", "wve", "b", "say <b>hello</b> now\n"},
        {"  one\n  two\nx\n", "Vj", "ul>li*",
         "  <ul>\n  \t<li>one</li>\n  \t<li>two</li>\n  </ul>\nx\n"},
        {"one\r\ntwo\r\n", "Vj", "div", "<div>\r\n\tone\r\n\ttwo\r\n</div>\r\n"},
        {"one\ntwo", "vj$", "p*", "<p>one</p>\n<p>two</p>"},
        {"one\ntwo\n", "Vj3", "li*>a",
         "<li>\n\t<a href=\"\">one</a>\n</li>\n<li>\n\t<a "
         "href=\"\">two</a>\n</li>\n"},
    }};
    for (const auto &[body, keys, abbreviation, expected] : rows)
    {
        Editing editing;
        open_at(editing, html_path, body);
        applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
        vim_replay(editing.controller(), keys);
        wrap(editing, abbreviation);
        const auto &vim = editing.controller().vim_state();
        expect(vim.mode == core::VimMode::normal && !vim.pending.has_value(),
               "wrapping leaves VISUAL for NORMAL");
        const std::string got = saved(editing);
        if (got != expected)
        {
            std::cerr << abbreviation << "\n got: " << got << "\nwant: " << expected << '\n';
        }
        expect(got == expected, "VISUAL wraps the characters or the lines it shows");
        vim_replay(editing.controller(), "u");
        expect(saved(editing) == body, "one u brings the text back");
    }
}

// 跳び先: 通常モードは最初の空の href に止まり、打った字が入る。
void verify_caret_after_wrap()
{
    Editing editing;
    open_at(editing, html_path, "one\ntwo\n");
    select(editing, {1, 1}, {2, 4});
    wrap(editing, "li*>a");
    applied(editing.controller(), app::InsertText{"x"});
    expect(saved(editing) == "<li>\n\t<a href=\"x\">one</a>\n</li>\n<li>\n\t<a "
                             "href=\"\">two</a>\n</li>\n",
           "the caret stops in the first empty attribute");
}

// Esc・空の省略記法・読めない省略記法は本文と選択を変えない。
void verify_nothing_changes()
{
    for (const bool vim : {false, true})
    {
        Editing editing;
        open_at(editing, html_path, "one\n");
        auto &controller = editing.controller();
        if (vim)
        {
            applied(controller, app::SelectEditMode{core::EditMode::vim});
            vim_replay(controller, "ve");
        }
        else
        {
            select(editing, {1, 1}, {1, 4});
        }
        applied(controller, app::WrapAbbreviation{});
        applied(controller, app::CommandText{"div"});
        applied(controller, app::CancelCommand{});
        expect(!asking(editing) && notice(editing).empty(), "Esc closes the line in silence");
        wrap(editing, "  ");
        expect(!asking(editing) && notice(editing).empty(), "an empty abbreviation does nothing");
        wrap(editing, "div)");
        expect(notice(editing) == "省略記法を読めないか、包んだ結果が大きすぎます",
               "an unreadable abbreviation is refused in one line");
        expect(!vim || controller.vim_state().mode == core::VimMode::visual,
               "the refusals keep VISUAL");
        wrap(editing, "b");
        expect(saved(editing) == "<b>one</b>\n",
               "the selection survives Esc and the refusals, so it can still be wrapped");
    }
}

[[nodiscard]] bool refused(Editing &editing, std::string_view message)
{
    applied(editing.controller(), app::WrapAbbreviation{});
    return !asking(editing) && notice(editing) == message;
}

// 包めない所では入力行を開かずに 1 行知らせる。
void verify_wrap_refusals()
{
    Editing indent;
    open_at(indent, html_path, "\tone\n");
    select(indent, {1, 1}, {1, 2});
    expect(refused(indent, "包む文字を選択してから選んでください"),
           "a selection of the indent alone has nothing to wrap");
    Editing unselected;
    open_at(unselected, text_path, "one\n");
    expect(refused(unselected, "この言語では Emmet の省略記法を展開できません"),
           "without a selection the language is still checked");
    Editing plain;
    open_at(plain, text_path, "one\n");
    applied(plain.controller(), app::SelectAll{});
    expect(refused(plain, "この言語では Emmet の省略記法を展開できません"),
           "a language outside the table is refused");
    Editing block;
    open_at(block, html_path, "one\ntwo\n");
    applied(block.controller(), app::SelectEditMode{core::EditMode::vim});
    vim_replay(block.controller(), "<C-v>j");
    expect(refused(block, "矩形の選択は包めません") &&
               vim_body(block.controller().frame()) == "one\ntwo\n",
           "a block selection is not wrapped");
}

// 選択なし（#2509・D188）はキャレットの行の中身だけを包む。行頭の字下げと改行は残る。空の行は空の
// タグ、空白だけの行も字下げを残して空のタグ（VS Code
// は空白をタグの中に入れる）。キャレットがタグの中に あっても要素へは広げない（ここも VS Code
// と違う）。改行の無い文書は
// CRLF。全角の空白は字下げでなく中身。{本文・キャレット・省略記法・包んだ後}。
using LineRow = std::tuple<std::string_view, Place, std::string_view, std::string_view>;
constexpr std::array<LineRow, 14> line_rows{{
    {"one\n\ttwo words\nthree\n", {2, 5}, "div", "one\n\t<div>two words</div>\nthree\n"},
    {"one\n\ttwo\nthree\n", {2, 1}, "ul>li", "one\n\t<ul>\n\t\t<li>two</li>\n\t</ul>\nthree\n"},
    {"  one\r\ntwo\r\n", {1, 3}, "ul>li*", "  <ul>\r\n  \t<li>one</li>\r\n  </ul>\r\ntwo\r\n"},
    {"one  \n", {1, 1}, "b", "<b>one  </b>\n"},
    {"one", {1, 4}, "b", "<b>one</b>"},
    {"one\n\ntwo\n", {2, 1}, "div", "one\n<div></div>\ntwo\n"},
    {"", {1, 1}, "ul>li", "<ul>\r\n\t<li></li>\r\n</ul>"},
    {"\t\n", {1, 2}, "div", "\t<div></div>\n"},
    {"  \r\none\r\n", {1, 1}, "p", "  <p></p>\r\none\r\n"},
    {"\t\n", {1, 1}, "ul>li", "\t<ul>\n\t\t<li></li>\n\t</ul>\n"},
    {"\t日本語の行 x\n次\n", {1, 4}, "div", "\t<div>日本語の行 x</div>\n次\n"},
    {"  　全角\n", {1, 1}, "b", "  <b>　全角</b>\n"},
    {"see www.x.com\n", {1, 1}, "p", "<p>see www.x.com</p>\n"},
    {"<ul>\n\t<li>x</li>\n</ul>\n", {1, 2}, "div", "<div>\n\t<ul>\n</div>\n\t<li>x</li>\n</ul>\n"},
}};

void verify_line_wraps()
{
    for (const auto &[body, caret, abbreviation, expected] : line_rows)
    {
        Editing editing;
        open_at(editing, html_path, body);
        select(editing, caret, caret);
        wrap(editing, abbreviation);
        const std::string got = saved(editing);
        if (got != expected)
        {
            std::cerr << abbreviation << "\n got: " << got << "\nwant: " << expected << '\n';
        }
        expect(got == expected, "without a selection the caret's line is wrapped");
        applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
        expect(saved(editing) == body, "one undo brings the line back");
    }
}

// 包む字の無い行で結果が空になる形（`li*`）は、VS Code と同じく本文を変えない。
void verify_line_without_content()
{
    for (const std::string_view body : {"\n", "  \n"})
    {
        Editing editing;
        open_at(editing, html_path, body);
        wrap(editing, "li*");
        expect(notice(editing) == "省略記法を読めないか、包んだ結果が大きすぎます" &&
                   saved(editing) == body,
               "a blank line is not replaced with nothing");
    }
}

// 空の行と空白だけの行を包んだ後のキャレットは、開きタグと閉じタグの間（hide の決め・2026-12-27）。
// Vim の NORMAL は字の上に乗るので閉じタグの `<` の上で、`i`
// で中に打てる。中身のある行は終わりのまま。
void verify_caret_after_blank_line()
{
    using Row = std::tuple<std::string_view, std::string_view, std::string_view>;
    constexpr std::array<Row, 11> rows{{
        {"\n", "div", "<div>x</div>\n"},
        {"\t\n", "div", "\t<div>x</div>\n"},
        {"\t\n", "ul>li", "\t<ul>\n\t\t<li>x</li>\n\t</ul>\n"},
        {"one\n", "div", "<div>one</div>x\n"},
        {"\n", "p{$#}+p", "<p>x</p>\n<p></p>\n"},
        {"\n", "p*2", "<p>x</p>\n<p></p>\n"},
        {"\t\n", "p*2", "\t<p>x</p>\n\t<p></p>\n"},
        {"\n", "ul>li*2", "<ul>\n\t<li>x</li>\n\t<li></li>\n</ul>\n"},
        {"\n", "p{$#}*2", "<p>x</p>\n<p></p>\n"},
        {"\t\n", "p{$#}*2", "\t<p>x</p>\n\t<p></p>\n"},
        {"\n", "ul>li{$#}*2", "<ul>\n\t<li>x</li>\n\t<li></li>\n</ul>\n"},
    }};
    for (const auto &[body, abbreviation, expected] : rows)
    {
        Editing editing;
        open_at(editing, html_path, body);
        wrap(editing, abbreviation);
        applied(editing.controller(), app::InsertText{"x"});
        expect(saved(editing) == expected, "the caret goes between the empty tags");
    }
    for (const std::string_view keys : {"", "A"})
    {
        Editing editing;
        open_at(editing, html_path, "\t\n");
        auto &controller = editing.controller();
        applied(controller, app::SelectEditMode{core::EditMode::vim});
        vim_replay(controller, keys);
        wrap(editing, "div");
        expect(controller.frame().caret.position.column.value == 7U,
               "Vim's caret is on the < of the closing tag");
        vim_replay(controller, keys.empty() ? "ix<Esc>" : "x<Esc>");
        expect(saved(editing) == "\t<div>x</div>\n", "Vim types between the empty tags");
        vim_replay(controller, "uu");
        expect(saved(editing) == "\t\n", "undo brings the blank line back");
    }
}

// 空の要素が 2 つできる形（#2551）も、包みは通常モードの Ctrl+Z と Vim の `u` の 1 回で戻る。
void verify_undo_after_blank_wrap()
{
    for (const auto mode : {core::EditMode::ordinary, core::EditMode::vim})
    {
        Editing editing;
        open_at(editing, html_path, "\t\n");
        auto &controller = editing.controller();
        applied(controller, app::SelectEditMode{mode});
        wrap(editing, "p{$#}*2");
        if (mode == core::EditMode::vim)
        {
            vim_replay(controller, "u");
        }
        else
        {
            applied(controller, app::HistoryAction{core::HistoryDirection::undo});
        }
        expect(saved(editing) == "\t\n", "one undo takes both empty elements back");
    }
}

// Vim の NORMAL と INSERT も今の行。NORMAL は NORMAL のまま（`d` の待ちは取り消す）、INSERT は
// INSERT のまま最初の跳び先で打てる。`u` 1 回で戻る。
void verify_vim_line_wraps()
{
    for (const std::string_view keys : {"jw", "jd", "j3"})
    {
        Editing editing;
        open_at(editing, html_path, "one\n\ttwo x\n");
        applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
        vim_replay(editing.controller(), keys);
        wrap(editing, "a");
        const auto &vim = editing.controller().vim_state();
        expect(saved(editing) == "one\n\t<a href=\"\">two x</a>\n" &&
                   vim.mode == core::VimMode::normal && !vim.pending.has_value() &&
                   !vim.count.has_value(),
               "NORMAL wraps the caret's line and stays in NORMAL");
        vim_replay(editing.controller(), "u");
        expect(saved(editing) == "one\n\ttwo x\n", "one u brings the line back");
    }
    Editing typing;
    open_at(typing, html_path, "one\n\ttwo\n");
    applied(typing.controller(), app::SelectEditMode{core::EditMode::vim});
    vim_replay(typing.controller(), "jA");
    wrap(typing, "p[title]");
    expect(typing.controller().vim_state().mode == core::VimMode::insert, "INSERT stays INSERT");
    vim_replay(typing.controller(), "x<Esc>");
    expect(saved(typing) == "one\n\t<p title=\"x\">two</p>\n",
           "INSERT wraps the caret's line and types at the first stop");
    vim_replay(typing.controller(), "uu");
    expect(saved(typing) == "one\n\ttwo\n", "undo brings the line back after the typed text");
    Editing typed;
    open_at(typed, html_path, "one\n");
    applied(typed.controller(), app::SelectEditMode{core::EditMode::vim});
    vim_replay(typed.controller(), "A two");
    wrap(typed, "b");
    vim_replay(typed.controller(), "<Esc>u");
    expect(saved(typed) == "one two\n", "one u takes back the tags and keeps the typed text");
}

// マクロの録画中は `Ctrl+Y ,` と同じく 1 行知らせて断る（録った鍵の再生と食い違わない・#2479 のレ
// ビュー L2）。録画が終われば包める。
void verify_wrap_while_recording()
{
    Editing editing;
    open_at(editing, html_path, "one\n");
    auto &controller = editing.controller();
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    vim_replay(controller, "qave");
    expect(refused(editing, "マクロの記録中は Emmet の省略記法を展開しません") &&
               controller.vim_state().mode == core::VimMode::visual &&
               controller.vim_state().macro_recording.has_value(),
           "wrapping is refused while a macro is recorded");
    vim_replay(controller, "<Esc>");
    expect(refused(editing, "マクロの記録中は Emmet の省略記法を展開しません"),
           "wrapping the line in NORMAL is refused too");
    vim_replay(controller, "0veq");
    wrap(editing, "b");
    expect(saved(editing) == "<b>one</b>\n", "the same selection wraps after the recording");
}

// 全面のプレビューの間は、開くのも、開いた後に全面へ入った確定も本文を変えない。
void verify_full_preview()
{
    constexpr std::string_view read_only = "プレビュー中は編集できません。Esc で戻る";
    Editing before;
    open_at(before, markdown_path, "one\n");
    applied(before.controller(), app::SelectAll{});
    applied(before.controller(), app::SetPreviewPlacement{app::PreviewPlacement::full});
    expect(refused(before, read_only), "the full preview does not open the line");
    Editing during;
    open_at(during, markdown_path, "one\n");
    applied(during.controller(), app::SelectAll{});
    applied(during.controller(), app::WrapAbbreviation{});
    applied(during.controller(), app::CommandText{"b"});
    applied(during.controller(), app::SetPreviewPlacement{app::PreviewPlacement::full});
    applied(during.controller(), app::SubmitCommand{});
    expect(saved(during, markdown_path) == "one\n",
           "a line opened before the full preview wraps nothing in it");
}
} // namespace

void verify_emmet_wrap_command()
{
    verify_ordinary_wraps();
    verify_vim_wraps();
    verify_line_wraps();
    verify_line_without_content();
    verify_caret_after_blank_line();
    verify_undo_after_blank_wrap();
    verify_vim_line_wraps();
    verify_caret_after_wrap();
    verify_nothing_changes();
    verify_wrap_refusals();
    verify_wrap_while_recording();
    verify_full_preview();
}
} // namespace nenenib::tests
