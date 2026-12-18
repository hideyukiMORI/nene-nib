// scope `--emmet` の跳び先の契約（#2321 の段 2a・ADR 0201 の 2026-12-17 の追補）。core の
// emmet_expanded は跳び先の列（上流の番号の順・最後は番号 0 の最後の場所）を返し、期待値は上流の
// emmet 2.4.11 の出力の `${N}` の位置を写した物（EmmetStopCases.hpp・最後の場所は VS Code の
// addFinalTabStop と同じ）。controller は F1 の展開の後、跳び先が 2 つ以上ならスニペットの穴埋め
// （ADR 0200 の 2026-12-11 の追補・D168）を始め、Tab / Shift+Tab で巡る。跳び先が最後の場所だけ・
// 上限を越える・スイッチ snippets がオフ・録画中は段 1 のまま。
#include "CancelSelection.hpp"
#include "CaretMotion.hpp"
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
#include "MoveCaret.hpp"
#include "NewLine.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenDocument.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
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
#include <initializer_list>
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

// 列は回る順（番号の小さい順・最後は番号 0 の最後の場所）で、最初の 1 つは段 1 の跳び先と同じ。
[[nodiscard]] bool cycled(const core::EmmetExpansion &expansion)
{
    const auto &stops = expansion.stops;
    const auto numbered = stops | std::views::take(stops.size() - 1U);
    return !stops.empty() && stops.front().begin == expansion.jump_begin &&
           stops.front().end == expansion.jump_end && stops.back().number == 0 &&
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
               "the tab stops follow the upstream emmet fields in their order and final stop");
    }
}

// `*N` の写しは写しごとに別の番号（上流の state.field）。1 つの値の中の同じ番号は最初の 1 つだけ。
// 最後の場所を含めて lsp_snippet_stop_limit を越える列は空（段 1 の最初の跳び先だけ）。
void verify_repeats_and_limit()
{
    const auto repeated = expansion_of("p{${1}x${1}}*2", core::EmmetSyntax::html);
    expect(repeated.has_value() &&
               stops_marked(repeated.value()) == "<p>\u20392\u203ax</p>\n<p>\u20390\u203ax</p>",
           "each repeat numbers its fields anew and a number repeated in one value stops once");
    const std::string most = "ul>li*" + std::to_string(core::lsp_snippet_stop_limit);
    const auto fitting = expansion_of(most, core::EmmetSyntax::html);
    expect(fitting.has_value() && fitting.value().stops.size() == core::lsp_snippet_stop_limit,
           "stops up to the limit, the final one included, are all kept");
    const auto over = expansion_of("ul>li*" + std::to_string(core::lsp_snippet_stop_limit + 1U),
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
    applied(editing.controller(), app::ExpandAbbreviation{app::AbbreviationAsk::listed});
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

// 通常モード: F1 の展開の後、Tab で次の跳び先・Shift+Tab で前へ巡り、最後の場所（3 つ目の li）に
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
    expect(!active(editing), "the final stop in the last item ends the snippet");
    typed(editing, "c");
    expect(body(editing) == "<ul>\n\t<li>a</li>\n\t<li>b</li>\n\t<li>c</li>\n</ul>\n",
           "Tab walks the three items");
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
    tab(editing, true);
    expect(drawn(editing) == "text", "Shift+Tab comes back to the placeholder and selects it");
    tab(editing, false);
    tab(editing, false);
    expect(!active(editing), "the empty id, the largest number, is the final stop");
    typed(editing, "i");
    expect(body(editing) == "<input type=\"text\" name=\"n\" id=\"i\">\n",
           "Tab walks the placeholder, the name and the id");
    Editing escaped;
    open_html(escaped, "\n");
    typed(escaped, "inp");
    expand(escaped);
    applied(escaped.controller(), app::CancelSelection{});
    expect(!active(escaped) && drawn(escaped) == "text", "Esc ends the snippet");
}

// 跳び先が 1 つ（最後の場所だけ）・上限を越える・スイッチがオフなら穴埋めを始めない。undo 1 回で
// 省略記法に戻る。
void verify_ordinary_without_snippet()
{
    Editing single;
    open_html(single, "\n");
    typed(single, "p{hi}");
    expand(single);
    expect(!active(single) && body(single) == "<p>hi</p>\n",
           "an expansion with only the final stop starts no snippet");
    Editing over;
    open_html(over, "\n");
    typed(over, "ul>li*" + std::to_string(core::lsp_snippet_stop_limit + 1U));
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
    pressed(editing, "a<Tab>b<Tab>");
    expect(!active(editing), "the final stop in the last item ends the snippet in Vim INSERT");
    pressed(editing, "c<Esc>");
    expect(body(editing) == "<ul>\n\t<li>a</li>\n\t<li>b</li>\n\t<li>c</li>\n</ul>\n",
           "Tab walks the items in Vim INSERT");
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
// 通常モードの打鍵の列を、展開の後に流した本文（snippets のオン・オフで比べる）。
enum class Step
{
    tab,
    enter,
    leave,
};

[[nodiscard]] std::string ordinary_after(bool snippets, std::string_view abbreviation,
                                         std::initializer_list<Step> steps)
{
    Editing editing(snippet_settings(snippets));
    open_html(editing, "\n");
    typed(editing, abbreviation);
    expand(editing);
    for (const Step step : steps)
    {
        switch (step)
        {
        case Step::tab:
            tab(editing, false);
            break;
        case Step::enter:
            applied(editing.controller(), app::NewLine{});
            break;
        case Step::leave:
            applied(editing.controller(), app::MoveCaret{core::CaretMotion::document_start,
                                                         core::SelectionAnchoring::collapse});
            break;
        }
    }
    return body(editing) + (active(editing) ? "|active" : "");
}

// 跳び先が最後の場所 1 つだけの展開（`p` `ul>li`）は穴埋めを始めず、中での Tab と「Enter → Tab」は
// 段 1 と同じ字下げ。場所の外へ出た後の Tab も字下げ（上流の addFinalTabStop と同じ・#2353 の
// レビュー 1）。
void verify_tab_indents_without_stops()
{
    for (const std::string_view abbreviation : {"p", "ul>li", "div", "li"})
    {
        expect(ordinary_after(true, abbreviation, {Step::tab}) ==
                       ordinary_after(false, abbreviation, {Step::tab}) &&
                   ordinary_after(true, abbreviation, {Step::enter, Step::tab}) ==
                       ordinary_after(false, abbreviation, {Step::enter, Step::tab}),
               "an expansion whose only stop is the final one leaves Tab to indent as in stage 1");
    }
    expect(ordinary_after(true, "ul>li*3", {Step::leave, Step::tab}) ==
               ordinary_after(false, "ul>li*3", {Step::leave, Step::tab}),
           "after the caret leaves every stop Tab indents as in stage 1");
    expect(ordinary_after(true, "ul>li*3", {Step::tab, Step::tab}) ==
               "<ul>\n\t<li></li>\n\t<li></li>\n\t<li></li>\n</ul>\n",
           "the third item is the final stop, so the walk ends there");
    expect(ordinary_after(true, "ul>li*3", {Step::tab, Step::tab, Step::tab}) ==
               "<ul>\n\t<li></li>\n\t<li></li>\n\t<li>\t</li>\n</ul>\n",
           "Tab in the third item then indents");
}

// Vim の INSERT で打った鍵の後、u を何回で省略記法に戻るか（戻らなければ 0）。
[[nodiscard]] std::pair<std::string, std::size_t> vim_typed_undos(bool snippets)
{
    Editing editing(snippet_settings(snippets));
    open_html(editing, "inp\n");
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    pressed(editing, "A");
    expand(editing);
    pressed(editing, "x<Esc>");
    std::string typed_body = body(editing);
    for (std::size_t count = 1; count <= 4U; ++count)
    {
        pressed(editing, "u");
        if (body(editing) == "inp\n")
        {
            return {std::move(typed_body), count};
        }
    }
    return {std::move(typed_body), 0U};
}

// 仮の値は Vim の INSERT でも打てば置き換わり、u の段の数は段 1（スイッチ snippets がオフ）と同じ。
void verify_vim_placeholder_and_undo()
{
    const auto on = vim_typed_undos(true);
    const auto off = vim_typed_undos(false);
    expect(on.first == "<input type=\"x\" name=\"\" id=\"\">\n" && on.second != 0U &&
               on.second == off.second,
           "typing replaces the placeholder in Vim INSERT and undo takes as many steps as stage 1");
}

// 入れ子: 外側の穴埋めの場所の中で、跳び先が 2 つ以上の Emmet を広げると外側は捨てる（限界）。最後
// の場所 1 つだけの展開は外側の穴埋めの中の編集で、外側が続く。
void verify_nested()
{
    Editing replaced;
    open_html(replaced, "\n");
    replaced.controller().insert_snippet(core::OffsetRange{core::Offset{0}, core::Offset{0}},
                                         "${1:a} ${2:b}");
    typed(replaced, "ul>li*2");
    expand(replaced);
    tab(replaced, false);
    expect(!active(replaced) && drawn(replaced).empty(),
           "an Emmet snippet inside an outer field replaces the outer one");
    Editing kept;
    open_html(kept, "\n");
    kept.controller().insert_snippet(core::OffsetRange{core::Offset{0}, core::Offset{0}},
                                     "${1:a} ${2:b}");
    typed(kept, "p");
    expand(kept);
    tab(kept, false);
    expect(active(kept) && drawn(kept) == "b" && body(kept) == "<p></p> b\n",
           "an expansion with only the final stop keeps the outer snippet going");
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
    verify_tab_indents_without_stops();
    verify_vim_placeholder_and_undo();
    verify_nested();
}
} // namespace nenenib::tests
