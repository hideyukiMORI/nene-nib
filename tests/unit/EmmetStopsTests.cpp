// scope `--emmet` の跳び先の契約（#2321 の段 2a・ADR 0201 の 2026-12-17 の追補）。core の
// emmet_expanded は跳び先の列（上流の番号の順・最後は本文の終わり）を返し、期待値は上流の emmet
// 2.4.11 の出力の `${N}` の位置を写した物（EmmetStopCases.hpp）。controller は F1
// の展開の後、跳び先 が 2 つ以上ならスニペットの穴埋め（ADR 0200 の 2026-12-11
// の追補・D168）を始め、Tab / Shift+Tab で 巡る。跳び先が上限を越える・スイッチ snippets
// がオフ・録画中は段 1 のまま。
#include "CancelSelection.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "EmmetExpand.hpp"
#include "EmmetRequest.hpp"
#include "EmmetStopCases.hpp"
#include "EmmetSyntax.hpp"
#include "ExpandAbbreviation.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentShift.hpp"
#include "InsertText.hpp"
#include "LineView.hpp"
#include "LspSnippet.hpp"
#include "LspSnippetStop.hpp"
#include "OpenDocument.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionPresence.hpp"
#include "ShiftIndent.hpp"
#include "TestSupport.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimNamedRegisters.hpp"
#include "VimRegister.hpp"
#include "VimState.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

constexpr std::string_view html_path = "C:\\work\\page.html";

[[nodiscard]] std::optional<core::EmmetExpansion> expansion_of(std::string_view abbreviation,
                                                               core::EmmetSyntax syntax)
{
    auto expansion = core::emmet_expanded(core::EmmetRequest{abbreviation, syntax, "\t", "", "\n"});
    return expansion.has_value() ? std::optional{std::move(expansion).value()} : std::nullopt;
}

// 跳び先を ‹N›・‹N:仮の値› で印した本文（位置の後ろから入れる・同じ位置は書いた順）。
[[nodiscard]] std::string stops_marked(const core::EmmetExpansion &expansion)
{
    std::vector<core::LspSnippetStop> by_place = expansion.stops;
    std::ranges::sort(by_place,
                      [](const core::LspSnippetStop &left, const core::LspSnippetStop &right)
                      {
                          return left.begin != right.begin ? left.begin > right.begin
                                                           : left.order > right.order;
                      });
    std::string text = expansion.text;
    for (const core::LspSnippetStop &stop : by_place)
    {
        const std::string placeholder = text.substr(stop.begin, stop.end - stop.begin);
        text.replace(stop.begin, stop.end - stop.begin,
                     "\u2039" + std::to_string(stop.number) +
                         (placeholder.empty() ? std::string{} : ":" + placeholder) + "\u203a");
    }
    return text;
}

// 列は回る順（番号の小さい順・最後は本文の終わりの 0）で、最初の 1 つは段 1 の跳び先と同じ。
[[nodiscard]] bool cycled(const core::EmmetExpansion &expansion)
{
    const auto &stops = expansion.stops;
    const auto numbered = stops | std::views::take(stops.size() - 1U);
    return !stops.empty() && stops.front().begin == expansion.jump_begin &&
           stops.front().end == expansion.jump_end && stops.back().number == 0 &&
           stops.back().begin == expansion.text.size() &&
           std::ranges::is_sorted(numbered, {}, &core::LspSnippetStop::number) &&
           std::ranges::none_of(numbered,
                                [](const core::LspSnippetStop &stop) { return stop.number == 0; });
}

void verify_upstream_stops()
{
    for (const auto &[abbreviation, syntax, expected] : emmet_stop_cases)
    {
        const auto expansion = expansion_of(abbreviation, syntax);
        expect(expansion.has_value() && cycled(expansion.value()) &&
                   stops_marked(expansion.value()) == expected,
               "the tab stops follow the upstream emmet fields in their order, ending at the end");
    }
}

// `*N` の写しは写しごとに別の番号（上流の state.field）。1 つの値の中の同じ番号は最初の 1 つだけ。
// 本文の終わりを含めて lsp_snippet_stop_limit を越える列は空（段 1 の最初の跳び先だけ）。
void verify_repeats_and_limit()
{
    const auto repeated = expansion_of("p{${1}x${1}}*2", core::EmmetSyntax::html);
    expect(repeated.has_value() && stops_marked(repeated.value()) ==
                                       "<p>\u20392\u203ax</p>\n<p>\u20394\u203ax</p>"
                                       "\u20390\u203a",
           "each repeat numbers its fields anew and a number repeated in one value stops once");
    const std::string most = "ul>li*" + std::to_string(core::lsp_snippet_stop_limit - 1U);
    const auto fitting = expansion_of(most, core::EmmetSyntax::html);
    expect(fitting.has_value() && fitting.value().stops.size() == core::lsp_snippet_stop_limit,
           "stops up to the limit, the end included, are all kept");
    const auto over = expansion_of("ul>li*" + std::to_string(core::lsp_snippet_stop_limit),
                                   core::EmmetSyntax::html);
    const auto many = expansion_of("span*10000", core::EmmetSyntax::html);
    expect(over.has_value() && over.value().stops.empty() && many.has_value() &&
               many.value().stops.empty(),
           "more stops than the limit leave the list empty");
}

[[nodiscard]] SettingsReading snippet_settings(bool snippets)
{
    return SettingsReading{std::optional<core::EditorSettings>{core::feature_set(
        core::default_editor_settings(), core::EditorFeature::snippets, snippets)}};
}

void open_html(Editing &editing, std::string body)
{
    editing.files().hold_at(std::string(html_path), Bytes{std::move(body)});
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(html_path).value()});
}

void typed(Editing &editing, std::string_view text)
{
    applied(editing.controller(), app::InsertText{std::string(text)});
}

// 窓が送る形（VimKeyPress）で鍵を打つ（穴埋めと `map` の入口を通る）。
void pressed(Editing &editing, std::string_view keys)
{
    for (const core::VimKey &key : vim_keys_of(keys))
    {
        static_cast<void>(editing.controller().apply_frame(app::VimKeyPress{key}));
    }
}

void expand(Editing &editing)
{
    applied(editing.controller(), app::ExpandAbbreviation{});
}

void tab(Editing &editing, bool back)
{
    applied(editing.controller(),
            app::ShiftIndent{back ? core::IndentShift::shallower : core::IndentShift::deeper});
}

[[nodiscard]] bool active(Editing &editing)
{
    return editing.controller().snippet_active();
}

[[nodiscard]] std::string body(Editing &editing)
{
    return vim_body(editing.controller().frame());
}

// frame に選択の面の色で描く字（行をまたがない選択だけ・無ければ空）。
[[nodiscard]] std::string drawn(Editing &editing)
{
    std::string text;
    for (const app::LineView &line : editing.controller().frame().lines)
    {
        if (line.selection.presence == core::SelectionPresence::present)
        {
            const std::size_t begin = line.selection.begin.value - 1U;
            text += line.text.substr(begin, line.selection.end.value - 1U - begin);
        }
    }
    return text;
}

// 通常モード: F1 の展開の後、Tab で次の跳び先・Shift+Tab で前へ巡り、最後の場所（本文の終わり）に
// 着くと穴埋めが終わる。
void verify_ordinary_walk()
{
    Editing editing;
    open_html(editing, "\n");
    typed(editing, "ul>li*3");
    expand(editing);
    expect(active(editing), "an expansion with several stops starts the snippet");
    typed(editing, "a");
    tab(editing, false);
    typed(editing, "b");
    tab(editing, true);
    expect(drawn(editing) == "a" && active(editing), "Shift+Tab goes back to the previous stop");
    tab(editing, false);
    tab(editing, false);
    typed(editing, "c");
    tab(editing, false);
    expect(!active(editing), "the stop at the end of the expansion ends the snippet");
    typed(editing, "!");
    expect(body(editing) == "<ul>\n\t<li>a</li>\n\t<li>b</li>\n\t<li>c</li>\n</ul>!\n",
           "Tab walks the three items and then the end of the expansion");
}

// 仮の値は選んだ形で、Tab で空の値へ移る。Esc（CancelSelection）は穴埋めを終える。
void verify_ordinary_placeholders()
{
    Editing editing;
    open_html(editing, "\n");
    typed(editing, "inp");
    expand(editing);
    expect(drawn(editing) == "text", "the first stop selects its placeholder as in stage 1");
    tab(editing, false);
    typed(editing, "n");
    tab(editing, false);
    typed(editing, "i");
    tab(editing, true);
    tab(editing, true);
    expect(drawn(editing) == "text", "Shift+Tab comes back to the placeholder and selects it");
    applied(editing.controller(), app::CancelSelection{});
    expect(!active(editing) && body(editing) == "<input type=\"text\" name=\"n\" id=\"i\">\n",
           "Esc ends the snippet");
}

// 跳び先が 1 つ（本文の終わりだけ）・上限を越える・スイッチがオフなら穴埋めを始めない。undo 1 回で
// 省略記法に戻る。
void verify_ordinary_without_snippet()
{
    Editing single;
    open_html(single, "\n");
    typed(single, "p{hi}");
    expand(single);
    expect(!active(single) && body(single) == "<p>hi</p>\n",
           "an expansion with only the end stop starts no snippet");
    Editing over;
    open_html(over, "\n");
    typed(over, "ul>li*" + std::to_string(core::lsp_snippet_stop_limit));
    expand(over);
    expect(!active(over), "more stops than the limit start no snippet");
    Editing off(snippet_settings(false));
    open_html(off, "\n");
    typed(off, "ul>li*3");
    expand(off);
    expect(!active(off), "with the snippets switch off the expansion starts no snippet");
    Editing undone;
    open_html(undone, "\n");
    typed(undone, "ul>li*3");
    expand(undone);
    applied(undone.controller(), app::HistoryAction{core::HistoryDirection::undo});
    expect(body(undone) == "ul>li*3\n" && !active(undone),
           "one undo brings the abbreviation back and ends the snippet");
}

// Vim の INSERT: Tab で次の跳び先、Esc で穴埋めを終えて NORMAL へ。
void verify_vim_walk()
{
    Editing editing;
    open_html(editing, "ul>li*3\n");
    auto &controller = editing.controller();
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    pressed(editing, "A");
    expand(editing);
    expect(active(editing), "Vim INSERT starts the snippet too");
    pressed(editing, "a<Tab>b<Tab>c<Tab>!<Esc>");
    expect(!active(editing) &&
               body(editing) == "<ul>\n\t<li>a</li>\n\t<li>b</li>\n\t<li>c</li>\n</ul>!\n",
           "Tab walks the items in Vim INSERT and then the end of the expansion");
    Editing escaped;
    open_html(escaped, "ul>li*2\n");
    applied(escaped.controller(), app::SelectEditMode{core::EditMode::vim});
    pressed(escaped, "A");
    expand(escaped);
    pressed(escaped, "x<Esc>");
    expect(!active(escaped) && escaped.controller().vim_state().mode == core::VimMode::normal &&
               body(escaped) == "<ul>\n\t<li>x</li>\n\t<li></li>\n</ul>\n",
           "Esc ends the snippet and leaves INSERT");
}

// 穴埋めがあっても、展開の直後の打鍵と `.`・`u` は段 1（スイッチ snippets がオフ）と同じ。
[[nodiscard]] std::pair<std::string, std::string> vim_repeated(bool snippets)
{
    Editing editing(snippet_settings(snippets));
    open_html(editing, "ul>li*2\n");
    auto &controller = editing.controller();
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    pressed(editing, "A");
    expand(editing);
    pressed(editing, "x<Esc>.");
    std::string repeated = body(editing);
    pressed(editing, "uu");
    return {std::move(repeated), body(editing)};
}

// 録画中は穴埋めを始めず（段 1 のまま）、録った鍵と再生も段 1 と同じ。
[[nodiscard]] std::pair<std::string, std::string> vim_recorded(bool snippets, bool &started)
{
    Editing editing(snippet_settings(snippets));
    open_html(editing, "ul>li*2\n");
    auto &controller = editing.controller();
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    pressed(editing, "qaA");
    expand(editing);
    started = active(editing);
    pressed(editing, "x<Esc>q@a");
    const core::VimState &vim = controller.vim_state();
    return {vim.registers.registers.at(core::vim_register_index(U'a').value_or(0)).value().text,
            body(editing)};
}

void verify_vim_repeat_and_recording()
{
    expect(vim_repeated(true) == vim_repeated(false),
           "with several stops . and u after the expansion do what stage 1 does");
    bool started_on = true;
    bool started_off = true;
    const auto on = vim_recorded(true, started_on);
    const auto off = vim_recorded(false, started_off);
    expect(!started_on && !started_off && on == off,
           "while recording the expansion starts no snippet and the macro is the same as stage 1");
}
} // namespace

void verify_emmet_stops()
{
    verify_upstream_stops();
    verify_repeats_and_limit();
    verify_ordinary_walk();
    verify_ordinary_placeholders();
    verify_ordinary_without_snippet();
    verify_vim_walk();
    verify_vim_repeat_and_recording();
}
} // namespace nenenib::tests
