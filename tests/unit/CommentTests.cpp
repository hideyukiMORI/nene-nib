// scope `--comment` の契約（#2150・#1000・ADR 0165 の決定 1〜4・11 と 2026-12-10
// の追補）。行コメント の切り替えは core の comment_tokens の表と comment_toggled の 1
// 本で、通常モードの Ctrl+/（操作 toggle_comment・意図 ToggleComment）と Vim の `gc`
// が同じ物を読む。`gc` は本物の Vim の本体に無い （vim-commentary・Neovim の組み込み）ので oracle
// の fixture は作れず、ここの明示の例で縛る: 記号の後 ろに空白 1
// つ・空の行は飛ばす・全部の行がコメントなら外す・字下げの最小に揃える。
#include "CommentToggle.hpp"
#include "CommentTokens.hpp"
#include "Editing.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "Language.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "SaveDocument.hpp"
#include "Scopes.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "ToggleComment.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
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

using Lines = std::vector<std::string>;

// 判定の答えを行に当てた結果（編集は行の順・行の中は左から。後ろから当てて位置をずらさない）。
[[nodiscard]] Lines toggled(Lines lines, const core::CommentTokens &tokens)
{
    const std::vector<core::CommentEdit> edits = core::comment_toggled(lines, tokens);
    for (auto edit = edits.rbegin(); edit != edits.rend(); ++edit)
    {
        lines.at(edit->line).replace(edit->begin, edit->end - edit->begin, edit->text);
    }
    return lines;
}

[[nodiscard]] core::CommentTokens tokens_of(core::Language language)
{
    return core::comment_tokens(language).value_or(core::CommentTokens{});
}

// 決定 2・追補 A1: 記号の無い言語は plain と JSON だけ。ほかの言語はどれも行の記号かブロックの対の
// どちらか一方だけを持つ。
void verify_token_table()
{
    expect(!core::comment_tokens(core::Language::plain).has_value() &&
               !core::comment_tokens(core::Language::json).has_value(),
           "plain text and JSON have no comment marks");
    std::size_t marked = 0;
    for (std::size_t index = 0; index < core::language_count(); ++index)
    {
        const auto tokens = core::comment_tokens(static_cast<core::Language>(index));
        if (!tokens.has_value())
        {
            continue;
        }
        const core::CommentTokens &found = tokens.value();
        const bool line_only =
            !found.line.empty() && found.block_open.empty() && found.block_close.empty();
        const bool block_only =
            found.line.empty() && !found.block_open.empty() && !found.block_close.empty();
        expect(line_only || block_only, "a language has a line mark or a block pair, not both");
        ++marked;
    }
    expect(marked + 2 == core::language_count(), "every other language has comment marks");
    expect(tokens_of(core::Language::cpp).line == "//" &&
               tokens_of(core::Language::python).line == "#" &&
               tokens_of(core::Language::sql).line == "--" &&
               tokens_of(core::Language::dosini).line == ";" &&
               tokens_of(core::Language::batch).line == "REM" &&
               tokens_of(core::Language::html).block_open == "<!--" &&
               tokens_of(core::Language::html).block_close == "-->" &&
               tokens_of(core::Language::css).block_open == "/*" &&
               tokens_of(core::Language::css).block_close == "*/",
           "the table names each language's marks");
}

// 判定の 1 例（本文の行を改行で繋いだ物・言語・答えの行・何を縛るか）。追補 A2 の明示の例
// （vim-commentary と Neovim の組み込みの `gc` の形）。
using ToggleCase = std::tuple<std::string_view, core::Language, std::string_view, const char *>;

constexpr std::array<ToggleCase, 14> toggle_cases{{
    {"int a;", core::Language::cpp, "// int a;", "a mark and one space go at the line start"},
    {"// int a;", core::Language::cpp, "int a;", "an all-comment range loses the mark and space"},
    {"//int a;", core::Language::cpp, "int a;", "a mark without a following space comes off"},
    {"    a\n  b", core::Language::cpp, "  //   a\n  // b",
     "the mark goes at the shallowest indent of the lines"},
    {"// a\nb", core::Language::cpp, "// // a\n// b", "one plain line comments every line"},
    {"  // a\n  //b", core::Language::cpp, "  a\n  b", "indented comments come off in place"},
    {"a\n\n  \nb", core::Language::python, "# a\n\n  \n# b",
     "blank lines are not marked and not counted"},
    {"# a\n\n# b", core::Language::python, "a\n\nb", "blank lines do not stop uncommenting"},
    {"\n \t", core::Language::python, "\n \t", "only blank lines change nothing"},
    {"\tif\n\t\tx", core::Language::c, "\t// if\n\t// \tx",
     "the shallowest indent is counted in bytes of spaces and tabs"},
    {"<p>\n  x", core::Language::html, "<!-- <p> -->\n<!--   x -->",
     "block languages wrap each line on its own"},
    {"  /* a */\n  /*b*/", core::Language::css, "  a\n  b", "block marks come off each line"},
    {"REM x\nREMARK", core::Language::batch, "REM REM x\nREM REMARK",
     "REM is a mark only before a space, a tab or the line end"},
    {"REM x\nREM", core::Language::batch, "x\n", "REM alone on a line is a comment"},
}};

// 改行で繋いだ行を行の列にする（空の行も 1 行）。
[[nodiscard]] Lines lines_of(std::string_view joined)
{
    Lines lines(1);
    for (const char value : joined)
    {
        if (value == '\n')
        {
            lines.emplace_back();
            continue;
        }
        lines.back().push_back(value);
    }
    return lines;
}

void verify_toggle_cases()
{
    for (const auto &[lines, language, expected, label] : toggle_cases)
    {
        expect(toggled(lines_of(lines), tokens_of(language)) == lines_of(expected), label);
    }
}

// 固定の種の擬似乱数（時計を読まない）。
[[nodiscard]] std::uint32_t next_random(std::uint32_t &seed) noexcept
{
    seed = seed * 1664525U + 1013904223U;
    return seed >> 8U;
}

// 空白・Tab・記号の欠片・全角の字を混ぜた行。
[[nodiscard]] std::string random_line(std::uint32_t &seed)
{
    constexpr std::array<std::string_view, 12> pieces{
        {" ", "\t", "a", "/", "//", "#", "<!--", "-->", "/*", "*/", "\xE3\x81\x82", "REM"}};
    std::string line;
    const std::uint32_t length = next_random(seed) % 6U;
    for (std::uint32_t index = 0; index < length; ++index)
    {
        line += pieces.at(next_random(seed) % pieces.size());
    }
    return line;
}

// 追補 A2-6: 付けたら、もう一度の切り替えで元のバイト列に戻る（ランダムな行・4 種の記号）。
void verify_round_trip_property()
{
    constexpr std::array<core::Language, 4> languages{
        {core::Language::cpp, core::Language::python, core::Language::html, core::Language::batch}};
    std::uint32_t seed = 2150;
    std::size_t added = 0;
    for (std::size_t round = 0; round < 4000; ++round)
    {
        const core::CommentTokens tokens = tokens_of(languages.at(round % languages.size()));
        Lines lines;
        const std::uint32_t count = 1U + next_random(seed) % 4U;
        for (std::uint32_t index = 0; index < count; ++index)
        {
            lines.push_back(random_line(seed));
        }
        const std::vector<core::CommentEdit> edits = core::comment_toggled(lines, tokens);
        if (edits.empty() || edits.front().text.empty())
        {
            continue;
        }
        ++added;
        if (toggled(toggled(lines, tokens), tokens) != lines)
        {
            expect(false, "commenting and toggling again gives the original lines back");
            return;
        }
    }
    expect(added > 1000, "the property saw enough commented ranges");
}

constexpr std::string_view cpp_path = "C:\\work\\main.cpp";
constexpr std::string_view html_path = "C:\\work\\index.html";
constexpr std::string_view python_path = "C:\\work\\tool.py";
constexpr std::string_view text_path = "C:\\work\\note.txt";
constexpr std::string_view json_path = "C:\\work\\data.json";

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

[[nodiscard]] core::TextPosition at(std::size_t line, std::size_t column)
{
    return core::TextPosition{core::LineNumber{line}, core::Column{column}};
}

void select(app::EditorController &controller, core::TextPosition anchor, core::TextPosition caret)
{
    applied(controller, app::PlaceCaret{anchor, core::SelectionAnchoring::collapse});
    applied(controller, app::PlaceCaret{caret, core::SelectionAnchoring::extend});
}

// 追補 A3・A4: キャレットの行だけを切り替え、CRLF を保ち、undo 1 回で戻る。
void verify_ordinary_caret_line()
{
    Editing editing;
    open_at(editing, cpp_path, "int a;\r\n  int b;\r\n");
    auto &controller = editing.controller();
    applied(controller, app::PlaceCaret{at(2, 3), core::SelectionAnchoring::collapse});
    applied(controller, app::ToggleComment{});
    expect(saved(editing, cpp_path) == "int a;\r\n  // int b;\r\n",
           "Ctrl+/ comments the caret line and keeps CRLF");
    expect(controller.frame().caret.position == at(2, 6),
           "the caret stays on the same character after the inserted mark");
    applied(controller, app::ToggleComment{});
    expect(saved(editing, cpp_path) == "int a;\r\n  int b;\r\n",
           "Ctrl+/ again takes the comment off");
    applied(controller, app::ToggleComment{});
    applied(controller, app::HistoryAction{core::HistoryDirection::undo});
    expect(saved(editing, cpp_path) == "int a;\r\n  int b;\r\n", "one undo takes back one toggle");
}

// 追補 A4-1・A4-2: 選択の掛かる行の全部。行頭で終わる選択はその行を含めず、操作の後も同じ行を
// 選んだまま（もう一度で外れる）。
void verify_ordinary_selection()
{
    Editing editing;
    open_at(editing, python_path, "a\n  b\nc\n");
    auto &controller = editing.controller();
    select(controller, at(1, 1), at(3, 1));
    applied(controller, app::ToggleComment{});
    expect(saved(editing, python_path) == "# a\n#   b\nc\n",
           "a selection ending at a line start leaves that line out");
    const auto &lines = controller.frame().lines;
    expect(lines.at(0).selection.presence == core::SelectionPresence::present &&
               lines.at(0).selection.begin == core::Column{1} &&
               lines.at(1).selection.presence == core::SelectionPresence::present &&
               controller.frame().caret.position == at(3, 1),
           "the same lines stay selected after the toggle");
    applied(controller, app::ToggleComment{});
    expect(saved(editing, python_path) == "a\n  b\nc\n", "the kept selection toggles back");
}

// 追補 A2-6: Tab の字下げ・全角の字・CRLF の行も、付けて外すと元のバイト列に戻る。ブロックの言語
// は 1 行ずつ囲む。
void verify_ordinary_round_trip()
{
    const std::string body = "\t\xE3\x81\x82\xE3\x81\x84\r\n\r\n\t\t\xE3\x81\x86 x\r\n";
    Editing editing;
    open_at(editing, html_path, body);
    auto &controller = editing.controller();
    applied(controller, app::SelectAll{});
    applied(controller, app::ToggleComment{});
    expect(saved(editing, html_path) ==
               "\t<!-- \xE3\x81\x82\xE3\x81\x84 -->\r\n\r\n\t<!-- \t\xE3\x81\x86 x -->\r\n",
           "HTML wraps every non-blank line on its own at the shallowest indent");
    applied(controller, app::ToggleComment{});
    expect(saved(editing, html_path) == body, "toggling twice gives back the same bytes");
}

// 追補 A4-3: 記号の無い言語は本文を変えずに 1 行知らせる（保存は知らせを置き換えるので先に読む）。
// Vim のモードでは何もしない（Vim は `gc`）。
void verify_ordinary_refusals()
{
    for (const std::string_view path : {text_path, json_path})
    {
        Editing editing;
        open_at(editing, path, "a\n");
        applied(editing.controller(), app::ToggleComment{});
        expect(notice(editing) == "この言語にはコメントの記号がありません" &&
                   saved(editing, path) == "a\n",
               "plain text and JSON are left as they are with a one-line notice");
    }
    Editing vim;
    open_at(vim, cpp_path, "a\n");
    applied(vim.controller(), app::SelectEditMode{core::EditMode::vim});
    applied(vim.controller(), app::ToggleComment{});
    expect(vim_body(vim.controller().frame()) == "a\n", "the operation does nothing in Vim mode");
}

// Vim の本文を開いて鍵を流した後の本文。
[[nodiscard]] std::string vim_after(std::string_view path, std::string body, std::string_view keys)
{
    Editing editing;
    open_at(editing, path, std::move(body));
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    vim_replay(editing.controller(), keys);
    return vim_body(editing.controller().frame());
}

// 追補 A5: `gcc`・回数・motion・テキストオブジェクト・`gcgc`・VISUAL の 3 種。
void verify_vim_keys()
{
    const std::string body = "a\n  b\nc\n\nd\n";
    expect(vim_after(python_path, body, "gcc") == "# a\n  b\nc\n\nd\n", "gcc comments one line");
    expect(vim_after(python_path, body, "3gcc") == "# a\n#   b\n# c\n\nd\n",
           "a count on gcc is a number of lines");
    expect(vim_after(python_path, body, "jgcj") == "a\n#   b\n# c\n\nd\n",
           "gc takes a motion and aligns to the shallowest indent");
    expect(vim_after(python_path, body, "gcip") == "# a\n#   b\n# c\n\nd\n",
           "gcip comments the paragraph");
    expect(vim_after(python_path, body, "gcgc") == "# a\n  b\nc\n\nd\n", "gcgc is gcc");
    expect(vim_after(python_path, body, "vjgc") == "# a\n#   b\nc\n\nd\n",
           "characterwise VISUAL gc works on every line it touches");
    expect(vim_after(python_path, body, "Vjjjjgc") == "# a\n#   b\n# c\n\n# d\n",
           "linewise VISUAL gc skips the blank line");
    expect(vim_after(python_path, body, "l<C-v>jgc") == "# a\n#   b\nc\n\nd\n",
           "blockwise VISUAL gc works on whole lines");
    expect(vim_after(python_path, "# a\n#   b\n", "gcj") == "a\n  b\n",
           "gc takes the comments off when every line is a comment");
}

// 追補 A5: キャレットは最初の行の最初の非空白・`.` で繰り返す・`u` 1 回で戻る・レジスタを書かない・
// 記号の無い言語は鍵の失敗（ADR 0153 で音は鳴らさない）で本文を変えない。
void verify_vim_effects()
{
    expect(vim_after(python_path, "a\n  b\n", "jgccx") == "a\n   b\n",
           "the caret lands on the first non-blank of the first line");
    expect(vim_after(python_path, "a\nb\nc\n", "gccj.") == "# a\n# b\nc\n", ". repeats gcc");
    expect(vim_after(python_path, "a\nb\nc\nd\n", "2gcc2j.") == "# a\n# b\n# c\n# d\n",
           ". repeats the count of lines");
    expect(vim_after(python_path, "a\n  b\nc\n", "3gccu") == "a\n  b\nc\n",
           "one u takes back the whole gc");
    expect(vim_after(python_path, "a\nb\n", "yyjgccp") == "a\n# b\na\n",
           "gc does not write the unnamed register");
    Editing plain;
    open_at(plain, text_path, "a\n");
    applied(plain.controller(), app::SelectEditMode{core::EditMode::vim});
    vim_replay(plain.controller(), "gcc");
    expect(vim_body(plain.controller().frame()) == "a\n" &&
               !plain.controller().vim_state().pending.has_value() && plain.bell().rings() == 0,
           "gcc in plain text fails like any refused key: no change, no pending operator, no bell");
}
} // namespace

void verify_comment_contracts()
{
    verify_token_table();
    verify_toggle_cases();
    verify_round_trip_property();
    verify_ordinary_caret_line();
    verify_ordinary_selection();
    verify_ordinary_round_trip();
    verify_ordinary_refusals();
    verify_vim_keys();
    verify_vim_effects();
}
} // namespace nenenib::tests
