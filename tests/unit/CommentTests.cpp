// scope `--comment` の契約（#2150・#1000・ADR 0165 の決定 1〜4・11 と 2026-12-10
// の追補）。行コメント の切り替えは core の comment_tokens の表と comment_toggled の 1
// 本で、通常モードの Ctrl+/（操作 toggle_comment・意図 ToggleComment）と Vim の `gc`
// が同じ物を読む。`gc` は本物の Vim の本体に無い （vim-commentary・Neovim の組み込み）ので oracle
// の fixture は作れず、ここの明示の例で縛る: 記号の後 ろに空白 1
// つ・空の行は飛ばす・全部の行がコメントなら外す・字下げの最小に揃える。
#include "CommentToggle.hpp"
#include "CommentTokens.hpp"
#include "Editing.hpp"
#include "EditsFit.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "Language.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OpenDocument.hpp"
#include "PaneFrame.hpp"
#include "PlaceCaret.hpp"
#include "SaveDocument.hpp"
#include "Scopes.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "Selection.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "ToggleComment.hpp"
#include "VimBlockEdit.hpp"
#include "VimEditorView.hpp"
#include "VimKey.hpp"
#include "VimNoEffect.hpp"
#include "VimRepeatFailure.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"
#include "VimTestSupport.hpp"
#include "VimViewport.hpp"
#include "VisibleLines.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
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
               tokens_of(core::Language::visual_basic).line == "'" &&
               tokens_of(core::Language::html).block_open == "<!--" &&
               tokens_of(core::Language::html).block_close == "-->" &&
               tokens_of(core::Language::css).block_open == "/*" &&
               tokens_of(core::Language::css).block_close == "*/",
           "the table names each language's marks");
}

// 判定の 1 例（本文の行を改行で繋いだ物・言語・答えの行・何を縛るか）。追補 A2 の明示の例
// （vim-commentary と Neovim の組み込みの `gc` の形）。
using ToggleCase = std::tuple<std::string_view, core::Language, std::string_view, const char *>;

constexpr std::array<ToggleCase, 23> toggle_cases{{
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
    // レビュー m4-7: 行の途中に閉じの記号が在る行は重ねて囲む・閉じの後ろの空白はコメントと見ない。
    {"<!-- a --> b", core::Language::html, "<!-- <!-- a --> b -->",
     "a closing mark in the middle of the line is wrapped again"},
    {"<!-- a --> ", core::Language::html, "<!-- <!-- a -->  -->",
     "a space after the closing mark makes the line not a comment"},
    // レビュー m4-8: Tab と空白の混じった字下げは、バイト数の最小の位置に入れる。
    {"\ta\n    b", core::Language::cpp, "\t// a\n //    b",
     "mixed indents take the shallowest count of bytes"},
    // #2261: 囲む形の言語は、もう囲まれている行に足さない（入れ子を作らない）。行コメントの言語は
    // 今のまま重ねる（上の "// a\nb" と下の Python の行）。
    {"<!-- a -->\n<p>", core::Language::html, "<!-- a -->\n<!-- <p> -->",
     "a block language does not wrap a line that is already wrapped"},
    {"  /* a */\nb {}", core::Language::css, "  /* a */\n/* b {} */",
     "a wrapped line keeps its bytes while the others are wrapped at the shallowest indent"},
    {"# t\n<!-- x -->\n\ny", core::Language::markdown, "<!-- # t -->\n<!-- x -->\n\n<!-- y -->",
     "Markdown skips the wrapped line and the blank line"},
    {"# a\nb", core::Language::python, "# # a\n# b", "a line language still marks every line"},
    // #2263: Visual Basic の行コメントは `'`（`REM` は字句器だけが読む）。
    {"  Dim a\n  a = 1", core::Language::visual_basic, "  ' Dim a\n  ' a = 1",
     "visual basic lines take the apostrophe mark"},
    {"' Dim a\n'a = 1", core::Language::visual_basic, "Dim a\na = 1",
     "visual basic apostrophe comments come off"},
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

// 追補 A2-3 の語の境は記号の最後の字で決まる（表の外の記号で縛る）: 英小文字・数字・`_` で終わる
// 記号は直後が空白・Tab・行末のときだけ記号で、ほかの字（`~`）で終わる記号はそのまま記号。
void verify_word_mark_ends()
{
    const auto marked = [](std::string_view mark, Lines lines)
    { return toggled(std::move(lines), core::CommentTokens{mark, {}, {}}); };
    expect(marked("rem", Lines{"rem x", "remark"}) == Lines{"rem rem x", "rem remark"} &&
               marked("c9", Lines{"c9 a", "c9a"}) == Lines{"c9 c9 a", "c9 c9a"} &&
               marked("x_", Lines{"x_ y", "x_y"}) == Lines{"x_ x_ y", "x_ x_y"},
           "a mark ending in a lower-case letter, a digit or an underscore needs a space after it");
    expect(marked("rem", Lines{"rem x", "rem"}) == Lines{"x", ""} &&
               marked("~", Lines{"~x", "~ y"}) == Lines{"x", "y"},
           "a mark ending in another byte is a comment even when a letter follows it");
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

[[nodiscard]] std::size_t filled_lines(const Lines &lines)
{
    return static_cast<std::size_t>(
        std::ranges::count_if(lines, [](const std::string &line)
                              { return line.find_first_not_of(" \t") != std::string::npos; }));
}

// 付けた行の範囲の往復。囲む形の言語で、もう囲まれた行を飛ばした範囲（#2261）は元の混ざり方に
// 戻らない（ADR 0165 の追補の限界）ので、代わりに「飛ばした行のバイトは変えず、もう一度の切り替え
// は外すだけ（全部の行がコメント・入れ子を作らない）」を縛る。
[[nodiscard]] bool round_trips(const Lines &lines, const std::vector<core::CommentEdit> &edits,
                               const core::CommentTokens &tokens)
{
    const Lines once = toggled(lines, tokens);
    const std::size_t filled = filled_lines(lines);
    if (!tokens.line.empty() || edits.size() == 2 * filled)
    {
        return toggled(once, tokens) == lines;
    }
    const auto again = core::comment_toggled(once, tokens);
    const Lines twice = toggled(once, tokens);
    const auto indexes = std::views::iota(std::size_t{0}, lines.size());
    const auto kept = std::ranges::count_if(indexes, [&](std::size_t index)
                                            { return once.at(index) == lines.at(index); });
    // 囲んだ行は 2 回目で元のバイトへ戻る（レビュー n3）。
    const bool restored = std::ranges::all_of(
        indexes, [&](std::size_t index)
        { return once.at(index) == lines.at(index) || twice.at(index) == lines.at(index); });
    return std::ranges::all_of(again,
                               [](const core::CommentEdit &edit) { return edit.text.empty(); }) &&
           static_cast<std::size_t>(kept) == lines.size() - edits.size() / 2 && restored;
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
        if (!round_trips(lines, edits, tokens))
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

// Vim の本文を開いてVim のモードにする（本文と状態は後から読む）。
void open_vim(Editing &editing, std::string_view path, std::string body)
{
    open_at(editing, path, std::move(body));
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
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

// レビュー m2・m4-6: 逆向きの選択も同じ行を同じ区間で選んだまま・行の途中で終わる選択はその行を
// 含める・改行の無い最後の行。
void verify_ordinary_selection_shapes()
{
    for (const bool backward : {false, true})
    {
        Editing editing;
        open_at(editing, python_path, "a\n  b\nc\n");
        auto &controller = editing.controller();
        if (backward)
        {
            select(controller, at(3, 1), at(1, 1));
        }
        else
        {
            select(controller, at(1, 1), at(3, 1));
        }
        applied(controller, app::ToggleComment{});
        const auto frame = controller.frame();
        expect(frame.lines.at(0).selection.presence == core::SelectionPresence::present &&
                   frame.lines.at(0).selection.begin == core::Column{1},
               "forward and backward selections keep the same lines from the line start");
        expect(frame.caret.position == (backward ? at(1, 1) : at(3, 1)),
               "the caret stays at its end of the selection");
    }
    Editing middle;
    open_at(middle, python_path, "a\nbc\nd\n");
    select(middle.controller(), at(1, 1), at(2, 2));
    applied(middle.controller(), app::ToggleComment{});
    expect(saved(middle, python_path) == "# a\n# bc\nd\n",
           "a selection ending inside a line includes that line");
    Editing last;
    open_at(last, python_path, "a\nb");
    applied(last.controller(), app::SelectAll{});
    applied(last.controller(), app::ToggleComment{});
    expect(saved(last, python_path) == "# a\n# b", "the last line without a newline is commented");
}

// レビュー m4-2: Ctrl+Z は本文を戻し、Ctrl+Y はもう一度付ける。
void verify_ordinary_undo_caret()
{
    Editing editing;
    open_at(editing, python_path, "a\nb\nc\n");
    auto &controller = editing.controller();
    select(controller, at(1, 1), at(2, 2));
    applied(controller, app::ToggleComment{});
    const auto undone = controller.apply_frame(app::HistoryAction{core::HistoryDirection::undo});
    // 通常モードの Ctrl+Z はどの編集でも戻した区間の終わりにキャレットを置く（Windows の標準・
    // D82）。区間は最後の行の記号の位置（2 行目の行頭）で終わる。
    expect(vim_body(undone) == "a\nb\nc\n" && undone.caret.position == at(2, 1),
           "Ctrl+Z takes the toggle back and puts the caret at the end of the undone range");
    const auto redone = controller.apply_frame(app::HistoryAction{core::HistoryDirection::redo});
    expect(vim_body(redone) == "# a\n# b\nc\n", "Ctrl+Y toggles again");
}

[[nodiscard]] const app::PaneFrame *other_pane(const app::EditorFrame &frame)
{
    return frame.other.has_value() ? std::get_if<app::PaneFrame>(&frame.other.value()) : nullptr;
}

// もう 1 つの枠のキャレットが line 行 column 桁で、先頭行が top か。
[[nodiscard]] bool other_at(const app::EditorFrame &frame, core::TextPosition caret,
                            std::size_t top)
{
    const auto *other = other_pane(frame);
    return other != nullptr && other->caret.position == caret && other->first_visible.value == top;
}

// 5 行目の 2 桁目にキャレットを置いたもう 1 つの枠を作り、操作中の枠は先頭へ戻す。もう 1 つの枠の
// 先頭行を返す（0 なら作れなかった）。
[[nodiscard]] std::size_t split_on_line_five(Editing &editing)
{
    auto &controller = editing.controller();
    static_cast<void>(controller.apply(app::VisibleLines{3}));
    applied(controller, app::PlaceCaret{at(5, 2), core::SelectionAnchoring::collapse});
    static_cast<void>(controller.apply(app::SplitPane{core::SplitLayout::vertical}));
    applied(controller, app::PlaceCaret{at(1, 1), core::SelectionAnchoring::collapse});
    const app::EditorFrame frame = controller.frame();
    const auto *other = other_pane(frame);
    return other == nullptr ? 0 : other->first_visible.value;
}

constexpr std::string_view nine_lines = "aa\nbb\ncc\ndd\nee\nff\ngg\nhh\nii\n";

// レビュー m3: 行ごとの編集で、もう 1 つの枠のキャレットと先頭行は同じ字に残る（畳んだ 1 区間の端へ
// 寄らない・整形の道と同じ）。`u` と `Ctrl-r` の後も同じ。マークは Vim の mark_adjust と同じく
// 行の中へ字を足しても行と桁のまま。
void verify_vim_other_pane()
{
    Editing editing;
    open_vim(editing, python_path, std::string(nine_lines));
    vim_replay(editing.controller(), "5Glmc");
    const std::size_t top = split_on_line_five(editing);
    expect(top > 2 && top <= 5 && other_at(editing.controller().frame(), at(5, 2), top),
           "the other pane starts on line five");
    vim_replay(editing.controller(), "2GgcG");
    expect(other_at(editing.controller().frame(), at(5, 4), top),
           "gc keeps the other pane on its character after the inserted mark");
    vim_replay(editing.controller(), "gg`c");
    expect(editing.controller().frame().caret.position == at(5, 2),
           "a mark inside the commented lines keeps its line and column");
    vim_replay(editing.controller(), "u");
    expect(other_at(editing.controller().frame(), at(5, 2), top),
           "u keeps the other pane on its character");
    vim_replay(editing.controller(), "gg`c");
    expect(editing.controller().frame().caret.position == at(5, 2),
           "after u the mark keeps its line and column");
    vim_replay(editing.controller(), "<C-r>");
    expect(other_at(editing.controller().frame(), at(5, 4), top),
           "Ctrl-r keeps the other pane on its character");
}

// レビュー m3: 通常モードの Ctrl+/ と Ctrl+Z / Ctrl+Y も、もう 1 つの枠を編集ごとに写す。
void verify_ordinary_other_pane()
{
    Editing editing;
    open_at(editing, python_path, std::string(nine_lines));
    auto &controller = editing.controller();
    const std::size_t top = split_on_line_five(editing);
    select(controller, at(2, 1), at(9, 2));
    applied(controller, app::ToggleComment{});
    expect(other_at(controller.frame(), at(5, 4), top),
           "Ctrl+/ keeps the other pane on its character");
    const auto undone = controller.apply_frame(app::HistoryAction{core::HistoryDirection::undo});
    expect(controller.text().text() == nine_lines && other_at(undone, at(5, 2), top),
           "Ctrl+Z keeps the other pane on its character");
    const auto redone = controller.apply_frame(app::HistoryAction{core::HistoryDirection::redo});
    expect(other_at(redone, at(5, 4), top), "Ctrl+Y keeps the other pane on its character");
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

// #2261: 囲む形の言語で囲まれた行と囲まれていない行を混ぜた選択は、囲まれていない行だけを囲む
// （入れ子を作らない）。もう一度で全部が外れる（元の混ざり方には戻らない・追補の限界）。行コメント
// の言語は今のまま全部の行に重ねる。
void verify_ordinary_mixed_selection()
{
    const std::string body = "<!-- <p>a</p> -->\r\n<p>b</p>\r\n";
    Editing editing;
    open_at(editing, html_path, body);
    auto &controller = editing.controller();
    applied(controller, app::SelectAll{});
    applied(controller, app::ToggleComment{});
    expect(saved(editing, html_path) == "<!-- <p>a</p> -->\r\n<!-- <p>b</p> -->\r\n",
           "Ctrl+/ on a mixed HTML selection wraps only the unwrapped line");
    applied(controller, app::ToggleComment{});
    expect(saved(editing, html_path) == "<p>a</p>\r\n<p>b</p>\r\n",
           "Ctrl+/ again unwraps every line");
    Editing python;
    open_at(python, python_path, "# a\r\nb\r\n");
    applied(python.controller(), app::SelectAll{});
    applied(python.controller(), app::ToggleComment{});
    expect(saved(python, python_path) == "# # a\r\n# b\r\n",
           "a line language still marks every line of a mixed selection");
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

// 追補 A5: `gcc`・回数・motion・テキストオブジェクト・VISUAL の 3 種。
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
    expect(vim_after(python_path, body, "vjgc") == "# a\n#   b\nc\n\nd\n",
           "characterwise VISUAL gc works on every line it touches");
    expect(vim_after(python_path, body, "Vjjjjgc") == "# a\n#   b\n# c\n\n# d\n",
           "linewise VISUAL gc skips the blank line");
    expect(vim_after(python_path, body, "l<C-v>jgc") == "# a\n#   b\nc\n\nd\n",
           "blockwise VISUAL gc works on whole lines");
    expect(vim_after(python_path, "# a\n#   b\n", "gcj") == "a\n  b\n",
           "gc takes the comments off when every line is a comment");
    // #2261: 囲む形の言語は、もう囲まれている行に足さない。行コメントの言語は全部に重ねる。
    expect(vim_after(html_path, "<!-- a -->\nb\n", "gcj") == "<!-- a -->\n<!-- b -->\n",
           "gc in HTML wraps only the line that is not wrapped yet");
    expect(vim_after(python_path, "# a\nb\n", "gcj") == "# # a\n# b\n",
           "gc in a line language still marks every line");
    // 最初の行を飛ばしてもキャレットは最初の行の最初の非空白（レビュー n2）。
    Editing skipped;
    open_vim(skipped, html_path, "  <!-- a -->\nb\n");
    vim_replay(skipped.controller(), "gcj");
    const auto &frame = skipped.controller().frame();
    expect(vim_body(frame) == "  <!-- a -->\n<!-- b -->\n" && frame.caret.position == at(1, 3),
           "gc that skips the first wrapped line leaves the caret on its first non-blank");
    // レビュー m4-9・m4-10: 回数は文書の終わりで切る・回数は動きにも前にも書ける。
    expect(vim_after(python_path, "a\nb\nc\n", "5gcc") == "# a\n# b\n# c\n",
           "a count past the last line stops at the last line");
    expect(vim_after(python_path, body, "2gcj") == "# a\n#   b\n# c\n\nd\n",
           "a count before gc multiplies the motion");
    expect(vim_after(python_path, body, "gc3j") == "# a\n#   b\n# c\n\nd\n",
           "a count on the motion counts lines");
}

// レビュー M1・m4-4・m4-10: この段に無い `gcgc` `gcgn`、保留の間の Esc と知らない鍵は、本文を
// 変えずに保留を解く（`gcc` の別名にしない・追補 A5）。
void verify_vim_refused_keys()
{
    const std::string body = "a\nb\n";
    for (const std::string_view keys : {"gcgc", "gc<Esc>", "gcK", "/b<CR>gggcgn"})
    {
        Editing editing;
        open_vim(editing, python_path, body);
        vim_replay(editing.controller(), keys);
        expect(vim_body(editing.controller().frame()) == body &&
                   !editing.controller().vim_state().pending.has_value(),
               "gcgc, gcgn, Esc and an unknown key after gc change nothing and end the operator");
    }
    expect(vim_after(python_path, body, "gc<Esc>x") == "\nb\n",
           "after Esc in the pending gc the next key is a plain command");
}

// レビュー m4-1・m4-11: VISUAL の `gc` と `gcip` も `.` で繰り返し、`.` を重ねると同じ行は外れる。
void verify_vim_repeats()
{
    expect(vim_after(python_path, "a\nb\nc\nd\ne\n", "Vjgc2j.") == "# a\n# b\n# c\n# d\ne\n",
           ". repeats a VISUAL gc over the same number of lines");
    expect(vim_after(python_path, "a\nb\n\nc\nd\n", "gcip3j.") == "# a\n# b\n\n# c\n# d\n",
           ". repeats gcip on the next paragraph");
    expect(vim_after(python_path, "a\nb\n", "gcc.") == "a\nb\n", ". on the same line uncomments");
    expect(vim_after(python_path, "a\nb\n", "gcc..") == "# a\nb\n",
           "a second . comments the line again");
}

// レビュー m4-3: 録画と再生・`:normal!` の意味の再生も同じ鍵の道を通る。
void verify_vim_recorded()
{
    expect(vim_after(python_path, "a\nb\nc\n", "qagccjq@a") == "# a\n# b\nc\n",
           "a recorded gcc replays on the next line");
    // Nib に Ex の `:normal` は無いので、fixture の再生と同じ `:normal!` の意味の道（鍵が失敗したら
    // 残りを流さない）で縛る。
    Editing normal;
    open_vim(normal, python_path, "a\nb\n");
    vim_normal(normal.controller(), "gccj.");
    expect(vim_body(normal.controller().frame()) == "# a\n# b\n",
           "gcc and . run on the :normal! path of the fixture replay");
}

// レビュー m4-2: `u` は本文と一緒にキャレットを編集の行へ戻し、`Ctrl-r` はもう一度付ける。
void verify_vim_undo_caret()
{
    Editing editing;
    open_vim(editing, python_path, "a\n  bc\nd\n");
    vim_replay(editing.controller(), "jllgcjG");
    vim_replay(editing.controller(), "u");
    const auto undone = editing.controller().frame();
    expect(vim_body(undone) == "a\n  bc\nd\n" && undone.caret.position.line.value == 2,
           "u takes the comment back and returns the caret to the first line of the change");
    vim_replay(editing.controller(), "<C-r>");
    expect(vim_body(editing.controller().frame()) == "a\n#   bc\n# d\n",
           "Ctrl-r puts the comment back");
}

// レビュー m4-5・m1: 付けた後の本文が文書の上限を越えるなら too_large で断る（core の
// edits_fit の 1 本・#2186 の落としと共用）。上限を小さな値に置いた core の vim_step で境を見る。
[[nodiscard]] std::optional<core::VimRepeatFailure> limited_gcc(std::size_t limit)
{
    const core::TextBuffer buffer = buffer_of("a\nb");
    const core::Selection selection = core::collapsed_at(core::Offset{0});
    core::VimEditorView view{buffer, selection,
                             core::VimViewport{core::LineNumber{1}, vim_visible_lines, 0}};
    view.document_limit = limit;
    view.language = core::Language::python;
    core::VimStep step{empty_vim_state(), core::VimNoEffect{}};
    for (const core::VimKey &key : vim_keys_of("gcc"))
    {
        step = core::vim_step(step.next, view, key);
    }
    return step.failure;
}

void verify_document_limit()
{
    expect(!limited_gcc(5).has_value() &&
               limited_gcc(4) == std::optional{core::VimRepeatFailure::too_large},
           "gcc fits exactly at the document limit and is refused one byte under it");
    const core::TextBuffer text = buffer_of("# a\nb");
    const auto python = tokens_of(core::Language::python);
    const auto off =
        core::comment_line_edits(text, core::LineNumber{1}, core::LineNumber{1}, python);
    const auto on =
        core::comment_line_edits(text, core::LineNumber{2}, core::LineNumber{2}, python);
    expect(core::edits_fit(text, off, 3) && core::edits_fit(text, on, 7) &&
               !core::edits_fit(text, on, 6),
           "taking a comment off always fits and adding one is measured against the limit");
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
    verify_word_mark_ends();
    verify_round_trip_property();
    verify_ordinary_caret_line();
    verify_ordinary_selection();
    verify_ordinary_selection_shapes();
    verify_ordinary_undo_caret();
    verify_ordinary_other_pane();
    verify_ordinary_round_trip();
    verify_ordinary_mixed_selection();
    verify_ordinary_refusals();
    verify_vim_keys();
    verify_vim_effects();
    verify_vim_refused_keys();
    verify_vim_repeats();
    verify_vim_recorded();
    verify_vim_undo_caret();
    verify_vim_other_pane();
    verify_document_limit();
}
} // namespace nenenib::tests
