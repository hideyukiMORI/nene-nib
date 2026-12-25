// scope `--vim-search` の続き（#2469）。検索の行の字面（vim_search_command）と、oracle の fixture
// に できない物（報せの文言・打っている間の見え方・Ctrl-G
// の起点・履歴の区切り）を確かめる。着く位置と 本文の正本は fixture（`search-delimiter-`
// `search-offset-` `search-chain-`）。
#include "CommandText.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "HistoryWalk.hpp"
#include "InputHistory.hpp"
#include "InputText.hpp"
#include "LineView.hpp"
#include "Scopes.hpp"
#include "SearchHop.hpp"
#include "TestSupport.hpp"
#include "VimSearchCommand.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchOffset.hpp"
#include "VimTestSupport.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
using nenenib::core::VimSearchDirection;
using nenenib::core::VimSearchOffset;
using nenenib::core::VimSearchOffsetKind;

[[nodiscard]] core::VimSearchCommand forward(std::string_view text)
{
    return core::vim_search_command(text, VimSearchDirection::forward);
}

[[nodiscard]] bool offset_is(std::string_view text, VimSearchOffsetKind kind, std::int64_t amount)
{
    return forward(text).offset == std::optional{VimSearchOffset{kind, amount}};
}

void verify_search_command_pattern()
{
    expect(forward("foo").pattern == "foo" && !forward("foo").closed && forward("/").closed &&
               forward("/").pattern.empty() && !forward("").closed,
           "a closing separator is told apart from the lack of one");
    expect(forward("a\\/b/e").pattern == "a\\/b" && forward("a[/]b/e").pattern == "a[/]b" &&
               forward("a[]/]b/e").pattern == "a[]/]b" &&
               forward("a[[:punct:]/]b/e").pattern == "a[[:punct:]/]b",
           "an escaped separator and one inside [] belong to the pattern");
    expect(forward("a[/e").pattern == "a[/e" && !forward("a[/e").closed,
           "nothing closes the pattern after an open [");
    const auto backward = core::vim_search_command("a/b?e", VimSearchDirection::backward);
    expect(backward.pattern == "a/b" && backward.offset.has_value(),
           "? closes a backward pattern and / does not");
}

void verify_search_command_offset()
{
    expect(offset_is("a/+1", VimSearchOffsetKind::line, 1) &&
               offset_is("a/-", VimSearchOffsetKind::line, -1) &&
               offset_is("a/0", VimSearchOffsetKind::line, 0) &&
               offset_is("a/e", VimSearchOffsetKind::end, 0) &&
               offset_is("a/e-2", VimSearchOffsetKind::end, -2) &&
               offset_is("a/s3", VimSearchOffsetKind::begin, 3) &&
               offset_is("a/b-", VimSearchOffsetKind::begin, -1),
           "lines, the end and the start each keep their own count");
    expect(!forward("a/s").offset.has_value() && !forward("a/ e").offset.has_value() &&
               !forward("a/x").offset.has_value(),
           "s alone and unknown text are no offset");
    expect(forward("a/e;/b/").next == std::optional<std::string_view>{"/b/"} &&
               forward("a/;").next == std::optional<std::string_view>{""} &&
               !forward("a/ex;/b/").next.has_value() && !forward("a;/b").next.has_value(),
           "only ; right after the offset chains");
}

[[nodiscard]] std::string notice_after(app::EditorController &controller, std::string_view keys)
{
    vim_replay(controller, keys);
    const auto &message = controller.frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

void verify_search_offset_notices()
{
    Editing editing;
    open_vim_document(editing, "foo one\ntwo foo\nthree");
    auto &controller = editing.controller();
    expect(notice_after(controller, "//<CR>") == "E35: No previous regular expression",
           "// without a search before it is E35");
    expect(notice_after(controller, "/foo/;<CR>") == "E386: Expected '?' or '/' after ';'" &&
               caret_at(controller.frame(), 1U, 1U),
           "a chain that ends with ; is E386 and moves nothing");
    expect(notice_after(controller, "/foo/;/zork/e<CR>") == "E486: Pattern not found: zork",
           "the failed pattern of a chain is named without its offset");
    expect(notice_after(controller, "G/foo/e<CR>") == "search hit BOTTOM, continuing at TOP" &&
               caret_at(controller.frame(), 1U, 3U),
           "an offset search still says that it wrapped");
    vim_replay(controller, "gg/foo/e<CR>");
    // fixture には `??` の後ろに `<` を書けない（C++ の三連字）ので、足しの無い `??` はここで守る。
    vim_replay(controller, std::string{"G$?"} + "?<CR>");
    expect(caret_at(controller.frame(), 2U, 5U), "?? searches backward without the offset");
    const std::string far(30, '9');
    vim_replay(controller, "gg/foo/" + far + "<CR>");
    expect(caret_at(controller.frame(), 3U, 1U),
           "an offset too large for a number stops on the last line");
    vim_replay(controller, "/foo/-" + far + "<CR>");
    expect(caret_at(controller.frame(), 1U, 1U), "and a negative one on the first");
}

void type(app::EditorController &controller, std::string_view text)
{
    static_cast<void>(controller.apply_frame(app::CommandText{std::string{text}}));
}

// 今の当たりの行と桁（0 は無し）。
[[nodiscard]] std::pair<std::size_t, std::size_t> shown(app::EditorController &controller)
{
    const auto frame = controller.frame();
    for (const app::LineView &line : frame.lines)
    {
        if (line.current_match.has_value())
        {
            return {line.number.value, line.current_match.value().begin.value};
        }
    }
    return {0U, 0U};
}

[[nodiscard]] std::size_t painted(app::EditorController &controller)
{
    std::size_t count = 0;
    for (const app::LineView &line : controller.frame().lines)
    {
        count += line.matches.size();
    }
    return count;
}

using Place = std::pair<std::size_t, std::size_t>;

// 区切りと足しを 1 字ずつ打っても、見せている当たりと塗りは変わらない。
void verify_search_offset_typing()
{
    Editing editing;
    open_vim_document(editing, "a foo b foo\nx foo y bar");
    auto &controller = editing.controller();
    vim_replay(controller, "/foo");
    for (const std::string_view more : {"/", "e", "+", "1"})
    {
        type(controller, more);
        expect(shown(controller) == Place{1U, 3U} && painted(controller) == 3U,
               "the separator and the offset leave the preview alone");
    }
    type(controller, ";");
    expect(shown(controller) == Place{0U, 0U} && painted(controller) == 0U,
           "a chain without its next search shows nothing");
    type(controller, "/bar");
    expect(shown(controller) == Place{2U, 9U} && painted(controller) == 1U,
           "a chain shows the match of its last pattern");
    type(controller, "/e");
    expect(shown(controller) == Place{2U, 9U}, "and its offset does not move it");
    vim_replay(controller, "<Esc>");
    expect(caret_at(controller.frame(), 1U, 1U) && !controller.vim_state().last_search.has_value(),
           "nothing is remembered until Enter");
    vim_replay(controller, "/foo<CR>/");
    type(controller, "/");
    expect(shown(controller) == Place{1U, 9U} && painted(controller) == 3U,
           "// previews the previous search");
    vim_replay(controller, "<Esc>gg04l/");
    type(controller, "foo/e");
    expect(shown(controller) == Place{1U, 9U}, "from the last character e goes to the next match");
    vim_replay(controller, "<Esc>gg03l/");
    type(controller, "foo/e");
    expect(shown(controller) == Place{1U, 3U}, "inside a match e shows the match it ends");
    vim_replay(controller, "<CR>");
    expect(caret_at(controller.frame(), 1U, 5U), "and Enter lands on its end");
}

// Ctrl-G で動かした当たりに、足しのある Enter も着く。
void verify_hop_lands(std::string_view typed, std::size_t line, std::size_t column)
{
    Editing editing;
    open_vim_document(editing, "a foo b foo c foo d\nx foo y\nz");
    auto &controller = editing.controller();
    vim_replay(controller, "/");
    type(controller, typed);
    static_cast<void>(controller.apply_frame(app::SearchHop{VimSearchDirection::forward}));
    static_cast<void>(controller.apply_frame(app::SearchHop{VimSearchDirection::forward}));
    expect(shown(controller) == Place{1U, 15U}, "two hops show the third match");
    vim_replay(controller, "<CR>");
    expect(caret_at(controller.frame(), line, column),
           "Enter lands on the hopped match with its offset");
}

// 足しが本文の端を越える当たりでも、Enter は見せた当たりに足しを当てた所へ着く。
void verify_hop_across_edges()
{
    Editing editing;
    open_vim_document(editing, "oooo oo\n\noo o\nz");
    auto &controller = editing.controller();
    vim_replay(controller, "/");
    type(controller, "o/s-2");
    static_cast<void>(controller.apply_frame(app::SearchHop{VimSearchDirection::backward}));
    static_cast<void>(controller.apply_frame(app::SearchHop{VimSearchDirection::backward}));
    expect(shown(controller) == Place{1U, 2U}, "the hops show the second match");
    vim_replay(controller, "<CR>");
    expect(caret_at(controller.frame(), 1U, 1U), "Enter applies the offset to the shown match");
    vim_replay(controller, "gg0/");
    type(controller, "o");
    static_cast<void>(controller.apply_frame(app::SearchHop{VimSearchDirection::forward}));
    const Place kept = shown(controller);
    type(controller, "/e+1");
    expect(shown(controller) == kept, "an offset typed after a hop keeps the shown match");
    vim_replay(controller, "<CR>");
    expect(caret_at(controller.frame(), kept.first, kept.second + 1U), "and Enter adds to it");
}

void verify_search_offset_hop()
{
    verify_hop_lands("foo/", 1U, 15U);
    verify_hop_lands("foo/e", 1U, 17U);
    verify_hop_lands("foo/e-1", 1U, 16U);
    verify_hop_lands("foo/e+1", 1U, 18U);
    verify_hop_lands("foo/s+1", 1U, 16U);
    verify_hop_lands("foo/s-1", 1U, 14U);
    verify_hop_lands("foo/+1", 2U, 1U);
    verify_hop_across_edges();
    Editing editing;
    open_vim_document(editing, "a foo b foo c foo d\nx foo y\nz");
    auto &controller = editing.controller();
    vim_replay(controller, "/foo");
    static_cast<void>(controller.apply_frame(app::SearchHop{VimSearchDirection::forward}));
    type(controller, "/e");
    expect(shown(controller) == Place{1U, 9U}, "an offset typed after a hop keeps the match");
    vim_replay(controller, "<CR>");
    expect(caret_at(controller.frame(), 1U, 11U), "and Enter lands on its end");
}

[[nodiscard]] std::string turned(std::string_view entry, char from, char to)
{
    const auto history = core::InputHistory::empty().remembered(entry, from);
    return history.shown(core::HistoryWalk{core::InputText{}, 0U}, to).text;
}

void verify_search_history_separator()
{
    expect(turned("foo/e", '/', '?') == "foo?e" && turned("foo?e", '?', '/') == "foo/e" &&
               turned("foo/e", '/', '/') == "foo/e",
           "the separator of the other direction is turned");
    expect(turned("a?b", '/', '?') == "a\\?b" && turned("a\\?b?e", '?', '/') == "a\\?b/e" &&
               turned("a/b", '\0', '/') == "a\\/b",
           "a letter that would become a separator is escaped");
    expect(turned("a/b", '/', '\0') == "a/b", "the other input lines read the text as it is");
    const auto both =
        core::InputHistory::empty().remembered("a", '/').remembered("a", '/').remembered("a", '?');
    expect(both.size() == 2U, "the same text with another separator is another entry");
}
} // namespace

void verify_search_offset()
{
    verify_search_command_pattern();
    verify_search_command_offset();
    verify_search_offset_notices();
    verify_search_offset_typing();
    verify_search_offset_hop();
    verify_search_history_separator();
}
} // namespace nenenib::tests
