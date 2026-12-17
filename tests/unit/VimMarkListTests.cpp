// scope `--vim-marks` の契約のうち、マークの一覧（Ctrl+P の `'`・`:marks`）と `:delmarks`
// （#1932・ADR 0197 の決定 1〜5）。`:marks` の表そのものは画面の出力で oracle が測れないので、
// Vim 9.1 の実測（D:/NeNeNib/temp/a4-marks/results.txt・`:delmarks` の誤りは
// D:/NeNeNib/temp/marks-list/delmarks-results.txt）の並び・行の中身の切り方・E283・E471・E474・
// E475・E481 をここに写す。消した後の跳び先は oracle の fixture（`mark-delmarks-`）が縛る。
#include "ActivateCommandChoice.hpp"
#include "Appearance.hpp"
#include "CommandChoice.hpp"
#include "CommandChoiceKind.hpp"
#include "CommandEdit.hpp"
#include "CommandPaletteView.hpp"
#include "CommandText.hpp"
#include "DisplayLanguage.hpp"
#include "DisplayText.hpp"
#include "EditCommand.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExDelmarksRequest.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExFailure.hpp"
#include "ExResult.hpp"
#include "LineNumber.hpp"
#include "OpenCommandPalette.hpp"
#include "PaletteMarks.hpp"
#include "PaletteOrigin.hpp"
#include "PaletteQuery.hpp"
#include "PaletteScope.hpp"
#include "Scopes.hpp"
#include "ScriptedBookmarks.hpp"
#include "ScriptedPreview.hpp"
#include "TestSupport.hpp"
#include "ToggleBookmark.hpp"
#include "VimLastVisual.hpp"
#include "VimMarkEntry.hpp"
#include "VimMarkList.hpp"
#include "VimMarkPosition.hpp"
#include "VimMarks.hpp"
#include "VimMode.hpp"
#include "VimTestSupport.hpp"

#include <cstddef>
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
namespace core = nenenib::core;
using core::LineNumber;
using core::VimMarkPosition;
using core::VimMarks;

// 実測の本文（results.txt の 1〜5 行目と同じ並び・2 行目は Tab で字下げ）。
constexpr std::string_view marked_text =
    "first line alpha\n\tsecond line with tab\nthird line \xE6\x97\xA5\xE6\x9C\xAC "
    "text\nfourth line\nfifth line";

[[nodiscard]] std::string names_of(const std::vector<core::VimMarkEntry> &listed)
{
    std::string names;
    for (const core::VimMarkEntry &entry : listed)
    {
        names += entry.name;
    }
    return names;
}

[[nodiscard]] std::optional<core::ExResult> evaluated(std::string_view text)
{
    const auto result =
        core::evaluate_ex(text, core::default_editor_settings(), core::Appearance::dark);
    return result.has_value() ? std::optional{result.value()} : std::nullopt;
}

[[nodiscard]] std::optional<core::ExFailure> failure_of(std::string_view text)
{
    const auto result =
        core::evaluate_ex(text, core::default_editor_settings(), core::Appearance::dark);
    if (result.has_value())
    {
        return std::nullopt;
    }
    const auto *failure = std::get_if<core::ExFailure>(&result.error());
    return failure == nullptr ? std::nullopt : std::optional{*failure};
}

[[nodiscard]] std::optional<core::ExDelmarksRequest> delmarks_of(std::string_view text)
{
    const auto result = evaluated(text);
    return result.has_value() ? result.value().delmarks : std::nullopt;
}

[[nodiscard]] std::string named_of(const core::ExDelmarksRequest &request)
{
    std::string names;
    for (std::size_t index = 0; index < request.named.size(); ++index)
    {
        if (request.named.at(index))
        {
            names += static_cast<char>('a' + static_cast<int>(index));
        }
    }
    return names;
}

[[nodiscard]] std::string message_of(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string{};
}

[[nodiscard]] std::vector<std::string> labels_of(const app::EditorFrame &frame)
{
    std::vector<std::string> labels;
    if (!frame.command_palette.has_value())
    {
        return labels;
    }
    for (const core::CommandChoice &row : frame.command_palette.value().rows)
    {
        labels.emplace_back(row.label.text());
    }
    return labels;
}

// 実測の本文を開いて Vim のモードにし、`jmbggmaGmz`（a は 1 行目・b は 2 行目・z は 5 行目・`''` は
// 1 行目）を流す。
void marked(Editing &editing)
{
    open_vim_document(editing, std::string(marked_text));
    vim_replay(editing.controller(), "jmbggmaGmz");
}

// ---------------------------------------------------------------- core の純関数と表

void verify_listing_order()
{
    VimMarks marks;
    marks.previous_context = VimMarkPosition{LineNumber{8}, 0};
    marks.named.at(25) = VimMarkPosition{LineNumber{8}, 0};
    marks.named.at(1) = VimMarkPosition{LineNumber{2}, 0};
    marks.named.at(0) = VimMarkPosition{LineNumber{1}, 0};
    marks.last_change = VimMarkPosition{LineNumber{3}, 0};
    marks.last_insert = VimMarkPosition{LineNumber{3}, 3};
    expect(names_of(core::vim_marks_listed(marks)) == "'abz^.",
           "the list follows Vim's :marks order: ' then a-z then ^ then . (after-insert)");
    VimMarks same_line;
    same_line.named.at(0) = VimMarkPosition{LineNumber{3}, 0};
    same_line.named.at(1) = VimMarkPosition{LineNumber{3}, 0};
    expect(names_of(core::vim_marks_listed(same_line)) == "'ab",
           "two marks on one line are two rows (same-line-two)");
    expect(core::vim_mark_line_text("\tsecond line with tab") == "second line with tab" &&
               core::vim_mark_line_text("  \t x y ") == "x y " &&
               core::vim_mark_line_text(" \t").empty(),
           "the row text drops the leading blanks and Tabs like :marks (tab-line)");
    expect(core::vim_marks_match(marks, "abc") && core::vim_marks_match(marks, "'") &&
               !core::vim_marks_match(marks, "xy") && !core::vim_marks_match(marks, "0123456789"),
           ":marks {names} matches when any listed name is in the argument");
    expect(core::vim_marks_unmatched_message("abc").text() == "E283: No marks matching \"abc\"",
           "no match is Vim's E283 with the argument (no-marks)");
}

void verify_palette_mark()
{
    const auto query = core::palette_query_of("'abc");
    expect(query.scope == core::PaletteScope::marks && query.query == "abc" &&
               core::palette_input_for(core::PaletteQuery{core::PaletteScope::marks, ""}) == "'",
           "' opens the marks source of the Ctrl+P list");
    expect(std::string(core::palette_mark_hint(core::DisplayLanguage::japanese, false).text())
                   .ends_with("' \xE3\x83\x9E\xE3\x83\xBC\xE3\x82\xAF") &&
               std::string(core::palette_mark_hint(core::DisplayLanguage::english, false).text())
                   .ends_with("' Marks"),
           "the search hint names the marks source");
    const std::vector<core::CommandChoice> entries{
        core::CommandChoice{core::DisplayText::parse("a 1 x").value(),
                            "0",
                            core::CommandChoiceKind::land,
                            std::nullopt,
                            core::PaletteOrigin::mark,
                            std::nullopt,
                            {}}};
    expect(core::listed_positions(entries, core::PaletteScope::files, "").empty() &&
               core::listed_positions(entries, core::PaletteScope::marks, "") ==
                   std::vector<std::size_t>{0},
           "marks are not file candidates and show only under '");
}

void verify_deleted_values()
{
    VimMarks marks;
    marks.previous_context = VimMarkPosition{LineNumber{2}, 0};
    marks.named.at(0) = VimMarkPosition{LineNumber{1}, 0};
    marks.named.at(2) = VimMarkPosition{LineNumber{3}, 0};
    marks.last_change = VimMarkPosition{LineNumber{3}, 0};
    marks.last_insert = VimMarkPosition{LineNumber{3}, 1};
    marks.last_visual =
        core::VimLastVisual{core::VimMode::visual, VimMarkPosition{LineNumber{1}, 0},
                            VimMarkPosition{LineNumber{2}, 0}, std::nullopt};
    marks.changes.entries.at(0) = VimMarkPosition{LineNumber{3}, 0};
    marks.changes.count = 1;
    core::ExDelmarksRequest one;
    one.named.at(2) = true;
    one.last_insert = true;
    const VimMarks kept = core::vim_marks_deleted(marks, one);
    expect(kept.named.at(0).has_value() && !kept.named.at(2).has_value() &&
               kept.last_change.has_value() && !kept.last_insert.has_value() &&
               kept.changes.count == 1,
           ":delmarks c ^ deletes only those marks");
    core::ExDelmarksRequest every;
    every.every = true;
    const VimMarks cleared = core::vim_marks_deleted(marks, every);
    expect(
        !cleared.named.at(0).has_value() && !cleared.named.at(2).has_value() &&
            !cleared.last_change.has_value() && !cleared.last_insert.has_value() &&
            cleared.changes.count == 0 && cleared.previous_context == marks.previous_context &&
            cleared.last_visual == marks.last_visual,
        ":delmarks! clears a-z . ^ and the change list but keeps '' and gv (bang-gv bang-gsemi)");
}

// ---------------------------------------------------------------- Ex の字面

void verify_delmarks_words()
{
    expect(failure_of("delmarks") == core::ExFailure::argument_required &&
               core::ex_failure_message(core::ExFailure::argument_required).text() ==
                   "E471: Argument required",
           ":delmarks without an argument is E471 (no-arg)");
    expect(failure_of("delmarks! a") == core::ExFailure::invalid_argument &&
               failure_of("1delmarks b") == core::ExFailure::no_range_allowed,
           ":delmarks! with an argument is E474 and a range is E481 (bang-arg range-prefix)");
    expect(failure_of("delmarks <") == core::ExFailure::unsupported_argument &&
               failure_of("delmarks a>") == core::ExFailure::unsupported_argument,
           "the visual marks < > are not supported (Nib keeps the selection as one value)");
    const auto abbreviated = delmarks_of("delm b");
    const auto ranged = delmarks_of("delmarks a-c .");
    const auto spaced = delmarks_of("delmarks a c");
    expect(abbreviated.has_value() && named_of(abbreviated.value()) == "b" && ranged.has_value() &&
               named_of(ranged.value()) == "abc" && ranged.value().last_change &&
               !ranged.value().refused.has_value() && spaced.has_value() &&
               named_of(spaced.value()) == "ac",
           ":delm is the shortest name; ranges, . and spaces are read (abbrev spaces)");
    const auto unheld = delmarks_of("delmarks A 1 []^");
    expect(unheld.has_value() && named_of(unheld.value()).empty() && unheld.value().last_insert &&
               !unheld.value().refused.has_value(),
           "marks Nib does not hold are accepted and do nothing (upper digit)");
    const auto reversed = delmarks_of("delmarks c-a");
    const auto partial = delmarks_of("delmarks b x-a");
    const auto mixed = delmarks_of("delmarks a-B");
    const auto open = delmarks_of("delmarks c-");
    const auto quote = delmarks_of("delmarks '");
    expect(reversed.has_value() && reversed.value().refused == std::optional<std::string>{"c-a"} &&
               named_of(reversed.value()).empty() && partial.has_value() &&
               named_of(partial.value()) == "b" &&
               partial.value().refused == std::optional<std::string>{"x-a"} && mixed.has_value() &&
               mixed.value().refused == std::optional<std::string>{"a-B"} && open.has_value() &&
               open.value().refused == std::optional<std::string>{"c-"} && quote.has_value() &&
               quote.value().refused == std::optional<std::string>{"'"},
           "E475 stops at the bad letter and keeps what came before (reversed range-bad-then)");
    expect(core::vim_delmarks_refusal_message("c-a").text() == "E475: Invalid argument: c-a",
           "the refusal is Vim's E475 with the rest of the argument");
    const auto bang = delmarks_of("delmarks!");
    expect(bang.has_value() && bang.value().every, ":delmarks! deletes every lowercase mark");
    const auto listed = evaluated("marks abc");
    expect(listed.has_value() && listed.value().palette.has_value() &&
               listed.value().palette.value().scope == core::PaletteScope::marks &&
               listed.value().palette.value().query == "abc" &&
               failure_of("mark") == core::ExFailure::argument_required,
           ":marks {names} opens the ' list with the names as the search text (:mark is its own "
           "command, #2320)");
}

// `:delmarks` の注釈（Vim は `\` の付かない `"` から後ろを注釈にする・#2101 のレビュー R1）。
void verify_delmarks_comments()
{
    const auto commented = delmarks_of("delmarks A 1 \"[]^");
    const auto mid = delmarks_of("delmarks a\"b");
    const auto escaped = delmarks_of("delmarks \\\"a");
    const auto bang_comment = delmarks_of("delmarks! \"x");
    expect(commented.has_value() && !commented.value().last_insert && mid.has_value() &&
               named_of(mid.value()) == "a" && escaped.has_value() &&
               named_of(escaped.value()) == "a" && !escaped.value().refused.has_value() &&
               bang_comment.has_value() && bang_comment.value().every &&
               failure_of("delmarks \"a") == core::ExFailure::argument_required,
           "an unescaped \" starts a comment and \\\" is the \" mark (quote-mid quote-first "
           "escaped-then-a quote-then-caret)");
}

// ---------------------------------------------------------------- controller の道

void verify_list_rows()
{
    Editing editing;
    marked(editing);
    auto &controller = editing.controller();
    const auto listed = run_ex(controller, "marks");
    expect(labels_of(listed) ==
               std::vector<std::string>{"' 1 first line alpha", "a 1 first line alpha",
                                        "b 2 second line with tab", "z 5 fifth line"},
           ":marks lists the marks of the document in Vim's order with the row text");
    if (!listed.command_palette.has_value())
    {
        return;
    }
    const auto &rows = listed.command_palette.value().rows;
    const auto detail = rows.size() == 4 ? rows.at(2).detail : std::nullopt;
    expect(detail.has_value() && detail.value().text() == "2:1", "the detail is line:column");
    const auto preview = listed.command_palette.value().preview;
    expect(preview.has_value() && !preview.value().lines.empty() &&
               editing.previews().requests().empty(),
           "the preview is the document's own window and asks no port");
    const auto landed = controller.apply_frame(app::ActivateCommandChoice{2});
    expect(!landed.command_palette.has_value() && caret_at(landed, 2, 1) &&
               controller.vim_marks().previous_context == VimMarkPosition{LineNumber{5}, 0},
           "choosing b lands on its column and puts the place before the jump in ''");
    vim_replay(controller, "``");
    expect(caret_at(controller.frame(), 5, 1), "`` goes back to where the list was opened");
}

void verify_unmatched_and_filtered()
{
    Editing editing;
    marked(editing);
    auto &controller = editing.controller();
    const auto unmatched = run_ex(controller, "marks qx");
    expect(!unmatched.command_palette.has_value() &&
               message_of(unmatched) == "E283: No marks matching \"qx\"",
           ":marks with no listed name refuses with E283 and opens nothing");
    const auto filtered = run_ex(controller, "marks z");
    expect(filtered.command_palette.has_value() &&
               labels_of(filtered) == std::vector<std::string>{"z 5 fifth line"},
           ":marks z opens the ' list searching for z");
}

void verify_delete_from_list()
{
    Editing editing;
    marked(editing);
    auto &controller = editing.controller();
    applied(controller, app::OpenCommandPalette{});
    applied(controller, app::CommandText{"'"});
    const auto refused = controller.apply_frame(app::ToggleBookmark{});
    expect(refused.command_palette.has_value() && labels_of(refused).size() == 4 &&
               message_of(refused) == "E475: Invalid argument: '",
           "'' cannot be deleted from the list, as in Vim");
    applied(controller, app::EditCommand{core::CommandEdit::complete_next});
    applied(controller, app::EditCommand{core::CommandEdit::complete_next});
    const auto deleted = controller.apply_frame(app::ToggleBookmark{});
    expect(deleted.command_palette.has_value() &&
               labels_of(deleted) == std::vector<std::string>{"' 1 first line alpha",
                                                              "a 1 first line alpha",
                                                              "z 5 fifth line"} &&
               deleted.command_palette.value().selected == 2 &&
               !controller.vim_marks().named.at(1).has_value() && editing.bookmarks().writes() == 0,
           "Ctrl+D on a mark row deletes that mark and keeps the list open (no bookmark write)");
}

void verify_delmarks_controller()
{
    Editing editing;
    marked(editing);
    auto &controller = editing.controller();
    const auto stopped = run_ex(controller, "delmarks b x-a");
    expect(message_of(stopped) == "E475: Invalid argument: x-a" &&
               !controller.vim_marks().named.at(1).has_value() &&
               controller.vim_marks().named.at(0).has_value(),
           ":delmarks deletes up to the bad letter and refuses with E475");
    const auto missing = run_ex(controller, "delmarks");
    expect(message_of(missing) == "E471: Argument required", ":delmarks alone is E471");
    static_cast<void>(run_ex(controller, "delmarks!"));
    expect(!controller.vim_marks().named.at(0).has_value() &&
               !controller.vim_marks().named.at(25).has_value() &&
               controller.vim_marks().previous_context.has_value(),
           ":delmarks! clears a-z and keeps ''");
}
} // namespace

void verify_vim_mark_list_contracts()
{
    verify_listing_order();
    verify_palette_mark();
    verify_deleted_values();
    verify_delmarks_words();
    verify_delmarks_comments();
    verify_list_rows();
    verify_unmatched_and_filtered();
    verify_delete_from_list();
    verify_delmarks_controller();
}
} // namespace nenenib::tests
