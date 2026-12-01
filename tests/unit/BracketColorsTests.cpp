// scope `--bracket-colors` の単体テスト（ADR 0193 の決定 3・6・11・14 の段 3 の前半・#2093）。core
// の 深さの数え（開きは今の深さ・閉じは浅くしてから・負は
// 0・文字列とコメントの中は数えない・区間の無い 行は全部）、固定 seed
// のランダムな括弧の列で素朴な全文の走査と frame の窓の中が一致すること（200
// 行の遡りの外で開いた括弧は限界として期待値に書く）、覚えの続きと編集での捨て、`:set
// bracketcolors` と Ctrl+P の候補・設定の画面の行・機能の表の行、application の frame
// の欄（オフで空・split の両枠・ 巨大な行と差し込み行で付けない・`:syntax off` は全部数える）。
#include "Appearance.hpp"
#include "BracketDepth.hpp"
#include "BracketDepthMark.hpp"
#include "Column.hpp"
#include "ComposeText.hpp"
#include "DisplayForm.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExResult.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "GiantLine.hpp"
#include "InsertText.hpp"
#include "Language.hpp"
#include "LexState.hpp"
#include "Lexer.hpp"
#include "LineNumber.hpp"
#include "LineView.hpp"
#include "OpenDocument.hpp"
#include "PaneFrame.hpp"
#include "PlaceCaret.hpp"
#include "Scopes.hpp"
#include "ScrollLines.hpp"
#include "SelectDisplay.hpp"
#include "SelectionAnchoring.hpp"
#include "SettingsRow.hpp"
#include "SettingsRows.hpp"
#include "SettingsSection.hpp"
#include "SettingsSubject.hpp"
#include "SettingsValue.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "SyntaxRole.hpp"
#include "TestSupport.hpp"
#include "TextPosition.hpp"
#include "TextViewGeometry.hpp"
#include "VisibleLines.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
using core::BracketDepthMark;
using core::Column;
using Marks = std::vector<BracketDepthMark>;

constexpr std::size_t shown_lines = 10;
constexpr std::string_view code_path = "C:\\work\\brackets.cpp";
constexpr std::string_view text_path = "C:\\work\\brackets.txt";

[[nodiscard]] BracketDepthMark mark(std::size_t column, std::size_t depth)
{
    return BracketDepthMark{Column{column}, depth};
}

[[nodiscard]] Marks marks_of(std::string_view line, core::Language language, std::size_t depth = 0)
{
    const auto lexed = core::lex_line(language, core::LexState{}, line);
    Marks marks;
    static_cast<void>(core::bracket_depth_marks(line, lexed.spans, depth, marks));
    return marks;
}

// ---------------------------------------------------------------- core の数え（決定 11）

void verify_depths()
{
    expect(marks_of("a(b[c]{d})", core::Language::plain) ==
               Marks{mark(2, 0), mark(4, 1), mark(6, 1), mark(7, 1), mark(9, 1), mark(10, 0)},
           "an opening bracket takes the depth before it and a closing one the depth after it");
    Marks negative;
    const auto after = core::bracket_depth_marks("))(", {}, 0, negative);
    expect(negative == Marks{mark(1, 0), mark(2, 0), mark(3, 0)} && after == 1,
           "too many closing brackets stay at depth 0");
    expect(marks_of("\xE3\x81\x82(\xE3\x81\x84)", core::Language::plain) ==
               Marks{mark(2, 0), mark(4, 0)},
           "the columns count code points");
    expect(core::bracket_depth_after("((", {}, 3) == 5 &&
               core::bracket_depth_after("x", {}, 2) == 2,
           "the depth after a line continues from the depth given");
    constexpr std::string_view code = "f(\"(\") /* { */ x[1] // )";
    expect(marks_of(code, core::Language::cpp) ==
               Marks{mark(2, 0), mark(6, 0), mark(17, 0), mark(19, 0)},
           "brackets in strings and comments are not counted");
    expect(marks_of(code, core::Language::plain) == Marks{mark(2, 0), mark(4, 1), mark(6, 1),
                                                          mark(11, 1), mark(17, 2), mark(19, 2),
                                                          mark(24, 1)},
           "a line without spans counts every bracket");
    expect(core::bracket_skipped_role(core::SyntaxRole::string) &&
               core::bracket_skipped_role(core::SyntaxRole::comment) &&
               !core::bracket_skipped_role(core::SyntaxRole::operators) &&
               !core::bracket_skipped_role(core::SyntaxRole::keyword),
           "only strings and comments hide their brackets, the same rule as matchparen");
}

// ---------------------------------------------------------------- frame の窓と素朴な走査（決定
// 11）

// 固定 seed の線形合同法（実時刻も乱数の既定の種も読まない）。
class Lcg final
{
  public:
    explicit Lcg(std::uint64_t seed) : state_(seed) {}

    [[nodiscard]] std::size_t below(std::size_t bound)
    {
        constexpr std::uint64_t multiplier = 6364136223846793005ULL;
        constexpr std::uint64_t increment = 1442695040888963407ULL;
        constexpr unsigned shift = 33;
        state_ = state_ * multiplier + increment;
        return static_cast<std::size_t>((state_ >> shift) % bound);
    }

  private:
    std::uint64_t state_;
};

// 括弧の多い C++ の 1 行。文字列は同じ行で閉じ、コメントは行末の `//` だけ（行をまたぐ字句の状態を
// 作らない・どの行も LexState{} から字句器へ通せる）。
[[nodiscard]] std::string random_line(Lcg &random)
{
    constexpr std::array<std::string_view, 11> pieces{"(", ")", "[", "]",      "{",           "}",
                                                      "a", " ", "b", "\"(]\"", "\xE3\x81\x82"};
    std::string line;
    const std::size_t length = random.below(12);
    for (std::size_t index = 0; index < length; ++index)
    {
        line += pieces.at(random.below(pieces.size()));
    }
    if (random.below(5) == 0)
    {
        line += " // {(";
    }
    return line;
}

[[nodiscard]] std::vector<std::string> random_lines(std::size_t count)
{
    Lcg random(20261201);
    std::vector<std::string> lines;
    for (std::size_t index = 0; index < count; ++index)
    {
        lines.push_back(random_line(random));
    }
    return lines;
}

// 桁 column が文字列かコメントの区間の中か（全部の区間を確かめる）。
[[nodiscard]] bool naive_hidden(const std::vector<core::ColorSpan> &spans, std::size_t column)
{
    return std::ranges::any_of(spans,
                               [column](const core::ColorSpan &span)
                               {
                                   return span.begin.value <= column && column < span.end.value &&
                                          (span.role == core::SyntaxRole::string ||
                                           span.role == core::SyntaxRole::comment);
                               });
}

// 括弧の向き（開き 1・閉じ -1・括弧でない 0）。括弧の文字を名前で比べる。
[[nodiscard]] int naive_direction(char byte)
{
    constexpr std::string_view opening = "([{";
    constexpr std::string_view closing = ")]}";
    if (opening.find(byte) != std::string_view::npos)
    {
        return 1;
    }
    return closing.find(byte) != std::string_view::npos ? -1 : 0;
}

// 塗る深さ（開きは今の深さ、閉じは 1 浅くした深さ・負は 0）。
[[nodiscard]] std::size_t naive_painted(std::size_t depth, int direction)
{
    return direction < 0 && depth > 0 ? depth - 1 : depth;
}

// 素朴な 1 行: 深さ depth を進めて印を marks に足す。
void naive_line(const std::string &line, std::size_t &depth, Marks &marks)
{
    const auto spans = core::lex_line(core::Language::cpp, core::LexState{}, line).spans;
    std::size_t column = 0;
    for (const char byte : line)
    {
        column += (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U ? 0 : 1;
        const int direction = naive_direction(byte);
        if (direction == 0 || naive_hidden(spans, column))
        {
            continue;
        }
        depth = naive_painted(depth, direction);
        marks.push_back(mark(column, depth));
        depth += direction > 0 ? 1 : 0;
    }
}

// 素朴な走査: 行 from（1 始まり）から深さ 0 で、行ごとに区間を作り直して桁ごとに区間の中かを
// 全部の区間で確かめる（core の歩きと別の書き方）。返す列の添字は行の番号 − 1（from より前は
// 空）。
[[nodiscard]] std::vector<Marks> naive_marks(const std::vector<std::string> &lines,
                                             std::size_t from)
{
    std::vector<Marks> result(lines.size());
    std::size_t depth = 0;
    for (std::size_t number = from; number <= lines.size(); ++number)
    {
        naive_line(lines.at(number - 1), depth, result.at(number - 1));
    }
    return result;
}

[[nodiscard]] std::string joined(const std::vector<std::string> &lines)
{
    std::string text;
    for (const auto &line : lines)
    {
        text += line;
        text += '\n';
    }
    return text;
}

// 意図を送るだけで frame を作らない（frame を作ると覚えが動くので、覚えの試験は frame を
// 作る所を決めて呼ぶ）。
template <typename Intent> void sent(app::EditorController &controller, const Intent &intent)
{
    static_cast<void>(controller.apply(intent));
}

[[nodiscard]] core::EditorSettings colors_on()
{
    return core::feature_set(core::default_editor_settings(), core::EditorFeature::bracket_colors,
                             true);
}

void open_text(Editing &editing, std::string_view path, std::string text)
{
    editing.files().hold_at(std::string(path), Bytes{std::move(text)});
    sent(editing.controller(), app::OpenDocument{core::FilePath::parse(path).value()});
}

void scrolled(app::EditorController &controller, std::int32_t lines)
{
    sent(controller, app::ScrollLines{lines});
}

// frame の見えている行が expected（添字は行の番号 − 1）と一致するか。
[[nodiscard]] bool frame_matches(const app::EditorFrame &frame, const std::vector<Marks> &expected)
{
    return !frame.lines.empty() &&
           std::ranges::all_of(frame.lines,
                               [&expected](const app::LineView &line)
                               {
                                   return line.number.value <= expected.size() &&
                                          line.bracket_depths == expected.at(line.number.value - 1);
                               });
}

void verify_random_window()
{
    const auto lines = random_lines(700);
    const auto full = naive_marks(lines, 1);
    Editing editing(std::optional<core::EditorSettings>{colors_on()});
    auto &controller = editing.controller();
    sent(controller, app::VisibleLines{shown_lines});
    open_text(editing, code_path, joined(lines));
    scrolled(controller, 149);
    const auto near = controller.frame();
    expect(near.first_visible.value == 150 && frame_matches(near, full),
           "a window whose backfill reaches the first line matches the full scan");
    scrolled(controller, 100);
    const auto continued = controller.frame();
    expect(continued.first_visible.value == 250 && frame_matches(continued, full) &&
               continued.syntax_lexed == 100 + shown_lines,
           "scrolling down continues the depth from the cache and matches the full scan");
    Editing fresh(std::optional<core::EditorSettings>{colors_on()});
    sent(fresh.controller(), app::VisibleLines{shown_lines});
    open_text(fresh, code_path, joined(lines));
    scrolled(fresh.controller(), 599);
    const auto far = fresh.controller().frame();
    expect(core::bracket_anchor(600) == 257 && far.first_visible.value == 600 &&
               frame_matches(far, naive_marks(lines, 257)) &&
               far.syntax_lexed == (600 - 257) + shown_lines,
           "a fresh window far down counts from its anchor in one walk (the limit)");
}

// frame の行 number の括弧の印（見えていなければ番兵の 1 つ）。
[[nodiscard]] Marks depths_at(const app::EditorFrame &frame, std::size_t number)
{
    const auto found = std::ranges::find_if(frame.lines, [number](const app::LineView &line)
                                            { return line.number.value == number; });
    return found == frame.lines.end() ? Marks{mark(0, 999)} : found->bracket_depths;
}

// 2026-12-01 の追補: 同じ本文・同じ見えている最初の行なら、下へ送る・上へ戻す・跳ぶ・split の
// どちらの枠でも同じ深さ（錨から数えた値）。
void verify_path_independence()
{
    expect(core::bracket_anchor(1) == 1 && core::bracket_anchor(201) == 1 &&
               core::bracket_anchor(202) == 1 && core::bracket_anchor(456) == 1 &&
               core::bracket_anchor(457) == 257 && core::bracket_anchor(713) == 513,
           "the anchor is 200 to 455 lines above the first visible line in steps of 256");
    const auto lines = random_lines(1200);
    Editing walking(std::optional<core::EditorSettings>{colors_on()});
    auto &down = walking.controller();
    sent(down, app::VisibleLines{shown_lines, core::TextViewGeometry{400, 20, 96}});
    open_text(walking, code_path, joined(lines));
    std::size_t first = 1;
    bool same = true;
    for (const std::size_t wanted : {300U, 456U, 457U, 458U, 712U, 713U, 980U})
    {
        const auto expected = naive_marks(lines, core::bracket_anchor(wanted));
        // 下へ 37 行ずつ送って着く（覚えの鎖が続く）。
        while (first + 37 < wanted)
        {
            scrolled(down, 37);
            first += 37;
            static_cast<void>(down.frame());
        }
        scrolled(down, static_cast<std::int32_t>(wanted - first));
        first = wanted;
        same = same && frame_matches(down.frame(), expected);
        // 下へ 5 行行ってから上へ戻す（覚えより上へ戻る）。
        scrolled(down, 5);
        static_cast<void>(down.frame());
        scrolled(down, -5);
        same = same && frame_matches(down.frame(), expected);
        // 新しい controller で跳ぶ。
        Editing jumping(std::optional<core::EditorSettings>{colors_on()});
        sent(jumping.controller(), app::VisibleLines{shown_lines});
        open_text(jumping, code_path, joined(lines));
        scrolled(jumping.controller(), static_cast<std::int32_t>(wanted - 1));
        same = same && frame_matches(jumping.controller().frame(), expected);
    }
    expect(same, "scrolling down, coming back up and jumping give the same depths");
    const auto both = down.apply_frame(app::SplitPane{core::SplitLayout::vertical});
    const auto *other =
        both.other.has_value() ? std::get_if<app::PaneFrame>(&both.other.value()) : nullptr;
    expect(other != nullptr && frame_matches(both, naive_marks(lines, core::bracket_anchor(980))) &&
               std::ranges::equal(other->lines, both.lines, {}, &app::LineView::bracket_depths,
                                  &app::LineView::bracket_depths),
           "the two split panes show the same depths for the same lines");
}

// 1 行目に `{`、305 行目に `(b)`、505 行目に `(a)`、ほかは `x` の 700 行。
[[nodiscard]] std::string anchor_document()
{
    std::string text;
    for (std::size_t line = 1; line <= 700; ++line)
    {
        if (line == 1)
        {
            text += "{\n";
            continue;
        }
        text += line == 305 ? "(b)\n" : (line == 505 ? "(a)\n" : "x\n");
    }
    return text;
}

// 錨より前で開いた括弧は数えない（限界）。どう来ても同じ答え。
void verify_anchor_limit()
{
    const std::string text = anchor_document();
    Editing near(std::optional<core::EditorSettings>{colors_on()});
    sent(near.controller(), app::VisibleLines{shown_lines});
    open_text(near, code_path, text);
    scrolled(near.controller(), 299);
    expect(depths_at(near.controller().frame(), 305) == Marks{mark(1, 1), mark(3, 1)},
           "a bracket opened after the anchor counts");
    Editing jumped(std::optional<core::EditorSettings>{colors_on()});
    sent(jumped.controller(), app::VisibleLines{shown_lines});
    open_text(jumped, code_path, text);
    scrolled(jumped.controller(), 499);
    const auto far = jumped.controller().frame();
    Editing walked(std::optional<core::EditorSettings>{colors_on()});
    auto &steps = walked.controller();
    sent(steps, app::VisibleLines{shown_lines});
    open_text(walked, code_path, text);
    for (std::size_t step = 0; step < 9; ++step)
    {
        scrolled(steps, 50);
        static_cast<void>(steps.frame());
    }
    scrolled(steps, 49);
    const auto down = steps.frame();
    scrolled(steps, 100);
    static_cast<void>(steps.frame());
    scrolled(steps, -100);
    const auto back = steps.frame();
    const Marks limited{mark(1, 0), mark(3, 0)};
    expect(far.first_visible.value == 500 && down.first_visible.value == 500 &&
               back.first_visible.value == 500 && core::bracket_anchor(500) == 257 &&
               depths_at(far, 505) == limited && depths_at(down, 505) == limited &&
               depths_at(back, 505) == limited,
           "a bracket opened before the anchor does not count, whichever way the window came "
           "(limit)");
}

// 推奨 2: 字句器の遡りが 200 より短い文書（plain・`:syntax off`・JSON）も、錨から数える。
void verify_short_backfill_languages()
{
    std::string text = "{\n";
    for (std::size_t index = 2; index < 300; ++index)
    {
        text += index == 260 ? "(a)\n" : "x\n";
    }
    const auto check = [&text](std::string_view path, bool syntax_off, const char *what)
    {
        Editing editing(std::optional<core::EditorSettings>{colors_on()});
        sent(editing.controller(), app::VisibleLines{shown_lines});
        open_text(editing, path, text);
        if (syntax_off)
        {
            static_cast<void>(run_ex(editing.controller(), "syntax off"));
        }
        scrolled(editing.controller(), 254);
        const auto frame = editing.controller().frame();
        expect(frame.first_visible.value == 255 &&
                   depths_at(frame, 260) == Marks{mark(1, 1), mark(3, 1)} &&
                   (syntax_off || path.ends_with(".json") || frame.syntax_lexed == 0),
               what);
    };
    check(text_path, false, "a plain document counts from the anchor without lexing");
    check(code_path, true, ":syntax off counts from the anchor");
    check("C:\\work\\brackets.json", false,
          "JSON counts from the anchor, not its one line backfill");
}

// 決定 11: 覚えの捨ては構文の色と同じ所（見えている最初の行より前の編集）。
void verify_edit_forgets()
{
    std::string text;
    for (std::size_t index = 0; index < 200; ++index)
    {
        text += index == 154 ? "[z]\n" : "q\n";
    }
    Editing editing(std::optional<core::EditorSettings>{colors_on()});
    auto &controller = editing.controller();
    sent(controller, app::VisibleLines{shown_lines});
    open_text(editing, code_path, text);
    scrolled(controller, 149);
    expect(controller.frame().lines.at(5).bracket_depths == Marks{mark(1, 0), mark(3, 0)},
           "the bracket starts at depth 0");
    sent(controller, app::PlaceCaret{core::TextPosition{core::LineNumber{1}, Column{1}},
                                     core::SelectionAnchoring::collapse});
    sent(controller, app::InsertText{"{"});
    scrolled(controller, 149);
    const auto typed = controller.frame();
    expect(typed.first_visible.value == 150 &&
               typed.lines.at(5).bracket_depths == Marks{mark(1, 1), mark(3, 1)},
           "typing a bracket above the cached line forgets the cache and deepens the window");
}

// ---------------------------------------------------------------- frame の欄（決定 6・14）

void verify_frame_off_and_kinds()
{
    constexpr std::string_view code = "f(\"(\") /* { */ x[1] // )\n";
    Editing off;
    sent(off.controller(), app::VisibleLines{shown_lines});
    open_text(off, code_path, std::string(code));
    const auto quiet = off.controller().frame();
    expect(std::ranges::all_of(quiet.lines, [](const app::LineView &line)
                               { return line.bracket_depths.empty(); }) &&
               quiet.syntax_lexed == quiet.lines.size(),
           "with the feature off the frame has no bracket marks and lexes as before");
    Editing on(std::optional<core::EditorSettings>{colors_on()});
    sent(on.controller(), app::VisibleLines{shown_lines});
    open_text(on, code_path, std::string(code));
    expect(on.controller().frame().lines.front().bracket_depths ==
               Marks{mark(2, 0), mark(6, 0), mark(17, 0), mark(19, 0)},
           "the code skips the brackets in its string and comments");
    const auto syntax_off = run_ex(on.controller(), "syntax off");
    const Marks every{mark(2, 0),  mark(4, 1),  mark(6, 1), mark(11, 1),
                      mark(17, 2), mark(19, 2), mark(24, 1)};
    expect(syntax_off.lines.front().bracket_depths == every && syntax_off.syntax_lexed == 0 &&
               syntax_off.lines.front().colors.empty(),
           ":syntax off counts every bracket without lexing");
    Editing plain(std::optional<core::EditorSettings>{colors_on()});
    sent(plain.controller(), app::VisibleLines{shown_lines});
    open_text(plain, text_path, std::string(code));
    const auto text = plain.controller().frame();
    expect(text.lines.front().bracket_depths == every && text.syntax_lexed == 0,
           "a plain document counts every bracket without lexing");
}

void verify_frame_split()
{
    Editing split(std::optional<core::EditorSettings>{colors_on()});
    sent(split.controller(), app::VisibleLines{shown_lines, core::TextViewGeometry{400, 20, 96}});
    open_text(split, code_path, "(a\n[b]\n)\n");
    const auto both = split.controller().apply_frame(app::SplitPane{core::SplitLayout::vertical});
    const auto *other =
        both.other.has_value() ? std::get_if<app::PaneFrame>(&both.other.value()) : nullptr;
    expect(other != nullptr && other->lines.size() == both.lines.size() &&
               std::ranges::equal(other->lines, both.lines, {}, &app::LineView::bracket_depths,
                                  &app::LineView::bracket_depths) &&
               both.lines.at(1).bracket_depths == Marks{mark(1, 1), mark(3, 1)},
           "both panes carry the bracket marks");
}

void verify_frame_skipped_rows()
{
    Editing giant(std::optional<core::EditorSettings>{colors_on()});
    sent(giant.controller(), app::VisibleLines{shown_lines, core::TextViewGeometry{400, 20, 96}});
    open_text(giant, text_path,
              "(\n" + std::string(core::giant_line_threshold + 1, 'x') + "(\n)\n");
    sent(giant.controller(), app::SelectDisplay{core::DisplayForm::text});
    const auto windowed = giant.controller().frame();
    expect(windowed.lines.size() >= 3 && windowed.lines.at(1).window.active &&
               windowed.lines.at(1).bracket_depths.empty() &&
               windowed.lines.at(2).bracket_depths == Marks{mark(1, 0)},
           "a giant line's window has no marks and does not count its brackets (limit)");
    Editing composing(std::optional<core::EditorSettings>{colors_on()});
    sent(composing.controller(), app::VisibleLines{shown_lines});
    open_text(composing, text_path, "(\n(\n)\n");
    sent(composing.controller(), app::PlaceCaret{core::TextPosition{core::LineNumber{2}, Column{1}},
                                                 core::SelectionAnchoring::collapse});
    const auto composed =
        composing.controller().apply_frame(app::ComposeText{composed_of("\xE3\x81\x82", {}, 3)});
    expect(composed.lines.at(1).composed.has_value() &&
               composed.lines.at(1).bracket_depths.empty() &&
               composed.lines.at(0).bracket_depths == Marks{mark(1, 0)} &&
               composed.lines.at(2).bracket_depths == Marks{mark(1, 1)},
           "the IME composed line has no marks but its brackets still count");
}

// ---------------------------------------------------------------- `:set` と設定の画面（決定 3）

[[nodiscard]] std::optional<core::EditorSettings> set_by(std::string_view text,
                                                         const core::EditorSettings &settings)
{
    const auto result = core::evaluate_ex(text, settings, core::Appearance::dark);
    if (!result.has_value())
    {
        return std::nullopt;
    }
    return result.value().settings;
}

[[nodiscard]] std::string answer_of(std::string_view text, const core::EditorSettings &settings)
{
    const auto result = core::evaluate_ex(text, settings, core::Appearance::dark);
    if (!result.has_value() || result.value().settings.has_value())
    {
        return {};
    }
    return std::string(result.value().message.text());
}

[[nodiscard]] bool colored(const core::EditorSettings &settings)
{
    return core::feature_enabled(settings, core::EditorFeature::bracket_colors);
}

void verify_switch()
{
    const auto settings = core::default_editor_settings();
    const auto on = set_by("set bracketcolors", settings).value_or(settings);
    expect(colored(on) && on.features == std::vector<std::string>{"bracketcolors"},
           ":set bracketcolors writes the name into features");
    expect(!colored(set_by("set nobracketcolors", on).value_or(on)),
           ":set nobracketcolors takes it out");
    expect(answer_of("set bracketcolors?", settings) == "bracketcolors=off" &&
               answer_of("set bracketcolors?", on) == "bracketcolors=on",
           ":set bracketcolors? answers the switch");
    expect(colored(set_by("set bracketcolors!", settings).value_or(settings)) &&
               !colored(set_by("set invbracketcolors", on).value_or(on)) &&
               !colored(set_by("set bracketcolors&", on).value_or(on)),
           "the switch toggles with ! and inv and resets to off");
    const auto candidates = core::ex_command_candidates();
    const auto has = [&candidates](std::string_view name)
    { return std::ranges::find(candidates, name) != candidates.end(); };
    expect(has("set bracketcolors") && has("set nobracketcolors"),
           "Ctrl+P lists the switch from the feature table");
    const auto found = std::ranges::find_if(
        core::settings_rows, [](const core::SettingsRow &row)
        { return row.subject == core::SettingsSubject{core::EditorFeature::bracket_colors}; });
    expect(found != core::settings_rows.end() && found != core::settings_rows.begin() &&
               found->section == core::SettingsSection::display &&
               std::prev(found)->subject == core::SettingsSubject{core::SettingsValue::list_space},
           "the switch sits in the display section after the invisible character rows");
    expect(core::feature_switchable(core::EditorFeature::bracket_colors) &&
               !core::feature_cost(core::EditorFeature::bracket_colors).default_on &&
               !core::feature_tier(core::EditorFeature::bracket_colors).has_value() &&
               core::feature_name_of(core::EditorFeature::bracket_colors) == "bracketcolors",
           "the feature is listed, off by default and has no tier until measured");
}
} // namespace

void verify_bracket_colors_scope()
{
    verify_depths();
    verify_random_window();
    verify_path_independence();
    verify_anchor_limit();
    verify_short_backfill_languages();
    verify_edit_forgets();
    verify_frame_off_and_kinds();
    verify_frame_split();
    verify_frame_skipped_rows();
    verify_switch();
}
} // namespace nenenib::tests
