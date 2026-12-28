// scope `--ex-lines` の続き（#2084 #2343）。検索の番地の字面（parsed_ex_range）と、oracle の
// fixture に できない物（報せの文言・検索の履歴・`:\/`
// が探す最後の検索の持ち方）を確かめる。行の答えと本文と キャレットの正本は
// fixture（`ex-address-search-` `ex-address-semicolon-`）。
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "ExAddress.hpp"
#include "ExAddressBase.hpp"
#include "ExAddressSearch.hpp"
#include "ExAddressSearchKind.hpp"
#include "ExRange.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "VimPatternCase.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchSnapshot.hpp"
#include "VimSmartcase.hpp"
#include "VimTestSupport.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
using nenenib::core::ExAddressSearchKind;
using nenenib::core::VimSearchSnapshot;

// text の先頭から範囲として読むバイト数。
[[nodiscard]] std::size_t read_length(std::string_view text)
{
    return core::parsed_ex_range(text).second;
}

// 番地 1 つの text の最初の検索。
[[nodiscard]] core::ExAddressSearch first_search(std::string_view text)
{
    const core::ExRange range = core::parsed_ex_range(text).first;
    const bool one = range.addresses.size() == 1 && !range.addresses.front().searches.empty();
    return one ? range.addresses.front().searches.front()
               : core::ExAddressSearch{ExAddressSearchKind::substitute, "none", false, 99, 99};
}

void verify_search_address_length()
{
    expect(read_length("/a,b;c|d%/d") == 10 && read_length("?a/b?s/x/y/") == 5 &&
               read_length("/a\\/b/d") == 6 && read_length("/b[/]r/d") == 7,
           "the separators inside a pattern belong to the pattern");
    expect(read_length("/foo") == 4 && read_length("/foo ") == 5,
           "an unclosed pattern runs to the end of the line with its blanks");
    expect(read_length("\\/d") == 2 && read_length("\\?+1d") == 4 && read_length("\\&d") == 2 &&
               read_length("\\xd") == 0 && read_length("\\") == 0,
           "\\/ \\? \\& are addresses and other escapes are not");
    expect(read_length("/a/,/b/d") == 7 && read_length("/a/;?b?-2d") == 9 &&
               read_length("%/a/d") == 4,
           "searches join with , and ; and % ends the addresses");
}

void verify_search_address_values()
{
    const auto typed = first_search("/foo/+2+3");
    expect(typed.kind == ExAddressSearchKind::forward && typed.pattern == "foo" && typed.closed &&
               typed.line_offset == std::optional<std::int64_t>{2} && typed.offset == 3,
           "only the offset right after the pattern belongs to the search");
    const auto apart = first_search("?foo? -1");
    expect(apart.kind == ExAddressSearchKind::backward && !apart.line_offset.has_value() &&
               apart.offset == -1,
           "an offset after a blank belongs to the address");
    expect(first_search("/foo/+0").line_offset == std::optional<std::int64_t>{0},
           "+0 is an offset and not the lack of one");
    expect(!first_search("/").closed && first_search("//").closed &&
               first_search("//").pattern.empty(),
           "/ and // are told apart");
    const core::ExRange chained = core::parsed_ex_range("5/a//b/").first;
    expect(chained.addresses.size() == 1 && chained.addresses.front().number == 5 &&
               chained.addresses.front().searches.size() == 2,
           "searches after a base stay in one address");
}

void verify_walking_ranges()
{
    expect(!core::ex_range_walks(core::parsed_ex_range("1,$").first) &&
               !core::ex_range_walks(core::parsed_ex_range("%").first) &&
               !core::ex_range_walks(core::parsed_ex_range("'a,.+3").first),
           "a range without a search or ; does not walk the text");
    expect(core::ex_range_walks(core::parsed_ex_range("1,/a/").first) &&
               core::ex_range_walks(core::parsed_ex_range("2;+1").first),
           "a search and ; walk");
}

// 端まで届く足しを `;` で重ねてもあふれない（サニタイザが見る）。
void verify_piled_offsets()
{
    Editing editing;
    open_vim_document(editing, "one\ntwo\nthree");
    auto &controller = editing.controller();
    const std::string far(20, '9');
    vim_normal(controller, ":-" + far + ";-" + far + ";-" + far + ";-" + far + "d<CR>");
    expect(vim_body(controller.frame()) == "one\ntwo\nthree", "piled negative offsets are refused");
    vim_normal(controller, ":+" + far + ";+" + far + ";+" + far + ";+" + far + "<CR>");
    expect(caret_at(controller.frame(), 3U, 1U), "piled positive offsets stay on the last line");
}

[[nodiscard]] std::string notice_of(app::EditorController &controller, std::string_view keys)
{
    vim_normal(controller, keys);
    const auto &message = controller.frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

void verify_search_address_notices()
{
    Editing editing;
    open_vim_document(editing, "one\ntwo\nthree\nfour");
    auto &controller = editing.controller();
    expect(notice_of(controller, ":/<CR>") == "E35: No previous regular expression" &&
               notice_of(controller, ":\\/d<CR>") == "E35: No previous regular expression" &&
               notice_of(controller, ":\\&d<CR>") ==
                   "E33: No previous substitute regular expression",
           "nothing to search for is E35 and E33");
    expect(notice_of(controller, ":/zz/d<CR>") == "E486: Pattern not found: zz",
           "no match is E486");
    expect(notice_of(controller, ":2m/zz/<CR>") == "E486: Pattern not found: zz" &&
               vim_body(controller.frame()) == "one\ntwo\nthree\nfour",
           "a destination without a match is E486 and moves nothing");
    expect(notice_of(controller, "3G:/one/<CR>") == "search hit BOTTOM, continuing at TOP" &&
               notice_of(controller, ":?four?<CR>") == "search hit TOP, continuing at BOTTOM" &&
               notice_of(controller, ":0;/one/<CR>").empty(),
           "a wrapped search says so, and :0; starts before the first line");
    vim_normal(controller, ":set nowrapscan<CR>");
    expect(
        notice_of(controller, "3G:/two/<CR>") == "E385: Search hit BOTTOM without match for: two" &&
            notice_of(controller, ":?four?<CR>") == "E384: Search hit TOP without match for: four",
        "nowrapscan names the end it stopped at");
}

// 断られた行も先に範囲を歩く（#2343・報せの順は本物の Vim で測った）。キャレットの正本は fixture
// `ex-address-semicolon-refused-`。
void verify_refused_line_walks()
{
    Editing editing;
    open_vim_document(editing, "a foo\nb\nc bar\nd foo\ne bar");
    auto &controller = editing.controller();
    expect(notice_of(controller, ":/bar/bogus<CR>") == "Unknown command" &&
               caret_at(controller.frame(), 1U, 1U),
           "an unknown command after a search is refused and stays");
    vim_normal(controller, "n");
    expect(caret_at(controller.frame(), 3U, 3U), "the search of a refused line is remembered");
    expect(notice_of(controller, "gg:2;/zz/bogus<CR>") == "E486: Pattern not found: zz" &&
               caret_at(controller.frame(), 2U, 1U),
           "a range that cannot be walked is refused before the command");
    expect(notice_of(controller, "gg:4;+1set nu<CR>").starts_with("E481") &&
               caret_at(controller.frame(), 4U, 1U),
           "a command without a range is refused after the walk");
}

// 行を番地に取らない命令は、マークと検索の番地を探さずに断る（Vim の ADDR_*・#2343）。
void verify_refused_address_kinds()
{
    Editing editing;
    open_vim_document(editing, "a foo\nb\nc bar\nd foo\ne bar");
    auto &controller = editing.controller();
    vim_normal(controller, "/foo<CR>gg");
    for (const std::string_view command :
         {"/bar/noh", "/zz/noh", "/zz/set nu", "/bar/map x y", "/bar/tabfirst", "$;+1noh",
          "'x;+1set nu", "\\/;+1noh", "/zz/set nosuch"})
    {
        expect(notice_of(controller, ":" + std::string(command) + "<CR>") ==
                       "E481: No range allowed" &&
                   caret_at(controller.frame(), 1U, 1U),
               "a command without a range refuses line addresses with E481 before searching");
    }
    for (const std::string_view command :
         {"/bar/tabnext", "/zz/q", "'x;+1only", "%;+1tabclose", "/bar/bn", "/zz/sp", "/bar/b",
          "/zz/;5go", "$;+1tabprevious"})
    {
        expect(notice_of(controller, ":" + std::string(command) + "<CR>") == "E16: Invalid range" &&
                   caret_at(controller.frame(), 1U, 1U),
               "a command that counts places refuses line addresses with E16 before searching");
    }
    vim_normal(controller, "n");
    expect(caret_at(controller.frame(), 1U, 3U), "the refused addresses kept the last search");
    expect(notice_of(controller, ":2;/bar/;8go zz<CR>") == "E16: Invalid range" &&
               caret_at(controller.frame(), 2U, 1U),
           ":go refuses the search before its trailing characters");
    expect(notice_of(controller, ":4;+1;+1noh<CR>").starts_with("E481") &&
               caret_at(controller.frame(), 1U, 1U),
           "an omitted base counts from zero for a command without a range");
}

// 断られた行の `;` は欲しい列を変えない（Vim の curswant・#2343）。
void verify_refused_line_keeps_the_column()
{
    Editing editing;
    open_vim_document(editing, "a\nbb\nccc ccc\nd");
    auto &controller = editing.controller();
    vim_normal(controller, "2G$:1;+1bogus<CR>");
    vim_normal(controller, "jj");
    expect(caret_at(controller.frame(), 3U, 7U), "$ still wants the line end after a refusal");
}

// 検索の行を開いて上を ups だけ押したときの入力（履歴の新しい方から）。
[[nodiscard]] std::string recalled(app::EditorController &controller, std::string_view ups)
{
    vim_replay(controller, "/" + std::string(ups));
    const auto frame = controller.frame();
    vim_replay(controller, "<Esc>");
    return frame.command_line.has_value() ? std::string(frame.command_line.value().text)
                                          : std::string{};
}

void verify_search_address_history()
{
    Editing editing;
    open_vim_document(editing, "one\ntwo\nthree\nfour");
    auto &controller = editing.controller();
    vim_normal(controller, ":/two/,/four/y<CR>");
    expect(recalled(controller, "<Up>") == "four" && recalled(controller, "<Up><Up>") == "two",
           "typed patterns enter the search history in order");
    vim_normal(controller, ":\\/<CR>:/<CR>");
    expect(recalled(controller, "<Up><Up>") == "two", "a remembered pattern adds nothing");
    vim_normal(controller, ":/zz/<CR>");
    expect(recalled(controller, "<Up>") == "zz" && recalled(controller, "<Up><Up>") == "four",
           "a pattern without a match is still typed");
}

void verify_searched_and_substituted()
{
    const auto of = [](std::string_view text)
    {
        return VimSearchSnapshot::from(text, core::VimSearchDirection::forward,
                                       core::VimPatternCase::sensitive,
                                       core::VimSmartcase::honored);
    };
    const auto searched = of("a").with_line_offset(1);
    const auto first = of("b").as_substitute(searched.searched());
    const auto second = of("c").as_substitute(first.searched());
    const auto behind = second.searched().value_or(of("none"));
    expect(behind.text() == "a" && behind.line_offset() == std::optional<std::int64_t>{1},
           "substitutes in a row keep the one search before them");
    const auto repeated = second.as_search().searched().value_or(of("none"));
    expect(repeated.text() == "c", "n turns the substitute pattern into the last search");
    expect(!of("b").as_substitute(std::nullopt).searched().has_value(),
           "a substitute alone leaves no last search");
    const auto recased = second.recased(core::VimPatternCase::ignore);
    const auto kept = recased.searched();
    const bool matches = kept.has_value() && kept.value().parsed().has_value() &&
                         kept.value().parsed().value().matched("A", 0U).has_value();
    expect(matches && recased.text() == "c", ":set ignorecase reaches the search kept behind");
}
} // namespace

void verify_ex_address_search()
{
    verify_search_address_length();
    verify_search_address_values();
    verify_walking_ranges();
    verify_piled_offsets();
    verify_search_address_notices();
    verify_refused_line_walks();
    verify_refused_address_kinds();
    verify_refused_line_keeps_the_column();
    verify_search_address_history();
    verify_searched_and_substituted();
}
} // namespace nenenib::tests
