// scope `--command-palette` の単体テスト（ADR 0042 決定 2）。
#include "ActivateCommandChoice.hpp"
#include "AsciiCase.hpp"
#include "BuiltinTheme.hpp"
#include "BuiltinThemes.hpp"
#include "CancelCommand.hpp"
#include "CancelComposition.hpp"
#include "ClipboardFailure.hpp"
#include "CommandChoice.hpp"
#include "CommandChoiceKind.hpp"
#include "CommandEdit.hpp"
#include "CommandLine.hpp"
#include "CommandPalette.hpp"
#include "CommandPaletteView.hpp"
#include "CommandText.hpp"
#include "CommitText.hpp"
#include "ComposeText.hpp"
#include "CompositionView.hpp"
#include "DevicePixels.hpp"
#include "DisplayText.hpp"
#include "EditCommand.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFrame.hpp"
#include "EditorOperation.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExFailure.hpp"
#include "ExResult.hpp"
#include "FileFailure.hpp"
#include "FileFolder.hpp"
#include "FileHistory.hpp"
#include "FileHistoryFailure.hpp"
#include "FilePath.hpp"
#include "FontFamilies.hpp"
#include "FontFamilyFailure.hpp"
#include "FontSize.hpp"
#include "FontValueCandidates.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InputLineView.hpp"
#include "InputText.hpp"
#include "InsertText.hpp"
#include "LayoutRect.hpp"
#include "ListWindow.hpp"
#include "NewTab.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "OpenOperationList.hpp"
#include "OpenTabList.hpp"
#include "PaletteLayout.hpp"
#include "PaletteMarks.hpp"
#include "PaletteOrigin.hpp"
#include "PaletteQuery.hpp"
#include "PaletteScope.hpp"
#include "PasteCommand.hpp"
#include "Scopes.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedHistory.hpp"
#include "ScrollPaletteList.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "SettingsFailure.hpp"
#include "SubmitCommand.hpp"
#include "SwitchTab.hpp"
#include "TabStep.hpp"
#include "TabTitle.hpp"
#include "TestSupport.hpp"
#include "TextViewGeometry.hpp"
#include "ThemeCatalog.hpp"
#include "ThemeChoice.hpp"
#include "ToggleBookmark.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "UnlistedExtensions.hpp"
#include "VimCharacter.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VisibleLines.hpp"
#include "WalkRecentTab.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
using nenenib::application::CancelComposition;
using nenenib::application::CommitText;
using nenenib::application::ComposeText;
using nenenib::application::HistoryAction;
using nenenib::application::InsertText;
using nenenib::application::SelectAll;
using nenenib::application::SelectEditMode;
using nenenib::application::VimKeyPress;
using nenenib::core::builtin_themes;
using nenenib::core::BuiltinTheme;
using nenenib::core::EditMode;
using nenenib::core::HistoryDirection;
using nenenib::core::to_pixels;
using nenenib::core::VimCharacter;
using nenenib::core::width_of;

namespace core = nenenib::core;
namespace app = nenenib::application;

void verify_palette_choices()
{
    const auto all = choices_for(":");
    expect(all.size() == core::ex_command_candidates().size(), "Ex and palette share the catalog");
    // 設定候補の点数は長さ、同点は文字列の順。ls、wq、map、new の順になる（ADR 0066・ADR 0176 の
    // 決定 6 の map・#2221 の new）。
    expect(all.front().command == "ls" && all.at(1).command == "wq" && all.at(2).command == "map" &&
               all.at(3).command == "new",
           "empty query has deterministic ranking");
    // 同点（空の入力では長さ）の並びは Ex の補完と同じ名前順（#696）。
    for (std::size_t index = 1; index < all.size(); ++index)
    {
        const auto &left = all.at(index - 1).command;
        const auto &right = all.at(index).command;
        expect(left.size() < right.size() ||
                   (left.size() == right.size() && core::ascii_folded_before(left, right)),
               "tied palette choices follow the name order");
    }
    for (const auto &theme : core::builtin_themes)
    {
        const auto matched = choices_for(theme.name);
        expect(matched.front().command == "colorscheme " + std::string(theme.name),
               (std::string{theme.name} + ": an exact theme name is ranked first").c_str());
    }
    expect(choices_for(":ntrl-l").front().command == "colorscheme neutral-light",
           "subsequence finds a theme");
    expect(choices_for("DRAC").front().command == "colorscheme dracula",
           "ASCII case insensitive search");
    expect(choices_for("RED").front().command == "colorscheme red",
           "an exact short theme name wins over tied subsequences regardless of case");
    expect(choices_for(":colorscheme red").front().command == "colorscheme red",
           "the explicit command still reaches the exact short theme");
    expect(choices_for("colorscheme drac").front().command == "colorscheme dracula",
           "command prefix still permits partial theme names");
    expect(choices_for("colorscheme missing").front().command == "colorscheme missing",
           "unknown explicit theme goes to the shared Ex evaluator");
    expect(choices_for("fz").front().command == "set fontsize=", "short option search");
    expect(choices_for("?").empty() && choices_for("界").empty(),
           "unknown queries have no candidate");
    expect(choices_for("set fontsize=").front().kind == core::CommandChoiceKind::fill,
           "empty size stages input");
    expect(choices_for(":set guifont=").front().kind == core::CommandChoiceKind::fill,
           "empty font stages input");
    expect(choices_for("set guifont=ＭＳ ゴシック:h18").front().command ==
               "set guifont=ＭＳ ゴシック:h18",
           "literal font retains UTF-8 and spaces");
    expect(choices_for("set fontsize=90").front().kind == core::CommandChoiceKind::execute,
           "the Ex evaluator decides validity");
}

void verify_palette_editing()
{
    using core::CommandEdit;
    auto palette = core::CommandPalette::opened({}, ":", core::EditMode::ordinary);
    expect(palette.input().text() == ":" && palette.selected() == 0 &&
               palette.scope() == core::PaletteScope::commands,
           "the colon mark lists the commands");
    const auto count = palette.count();
    palette = palette.edited(CommandEdit::complete_previous);
    expect(palette.selected() == count - 1, "previous wraps backwards");
    palette = palette.edited(CommandEdit::complete_next);
    expect(palette.selected() == 0 && palette.input().text() == ":",
           "next wraps without changing query");
    palette = palette.selected_at(4).inserted("dracula").value();
    expect(palette.selected() == 0 && palette.count() == 1, "filter resets the selected row");
    expect(palette.selected_at(50).selected() == 0, "invalid row leaves selection intact");
    palette = palette.filled("set fontsize=").value();
    expect(palette.input().text() == ":set fontsize=", "fill retains command prefix");
    expect(
        !palette.filled(std::string(core::input_line_limit - 1, 'x'))
                .value()
                .input()
                .overflowed() &&
            palette.filled(std::string(core::input_line_limit, 'x')).value().input().overflowed(),
        "fill shares the input limit including prefix (#1568)");
    palette = palette.filled("界😀").value().edited(CommandEdit::backspace);
    expect(palette.input().text() == ":界", "palette reuses Unicode code point editing");
    expect(!palette.inserted("\n") && !palette.inserted("\xFF"),
           "palette rejects invalid one-line text");
    palette = palette.edited(CommandEdit::complete_next);
    expect(palette.selected() == 0 && palette.count() == 0, "no results can be navigated safely");
    palette =
        palette.edited(CommandEdit::home).edited(CommandEdit::erase).edited(CommandEdit::erase);
    expect(palette.input().text().empty(), "home and delete use shared editing");
    expect(palette.edited(CommandEdit::backspace).input().text().empty(),
           "empty input can stay open");
}

void verify_palette_geometry()
{
    for (const auto dpi : {96U, 120U, 192U})
    {
        const auto layout = core::palette_layout(1600, 1200, dpi, {13, core::FinderPreview::off});
        expect(core::width_of(layout.panel) == core::to_pixels(640, dpi),
               "panel uses approved DIP width");
        expect(layout.visible_rows == 8 && layout.row_height == core::to_pixels(40, dpi),
               "row height and count bounded");
        expect(core::palette_window_rows(1600, 1200, dpi, core::FinderPreview::off) == 8 &&
                   core::palette_window_rows(1600, core::to_pixels(300, dpi), dpi,
                                             core::FinderPreview::off) < core::palette_row_limit,
               "the window rows are bounded by the limit and the window height");
        for (std::size_t row = 0; row < layout.visible_rows; ++row)
        {
            const auto box = core::palette_row(layout, row);
            expect(core::palette_hit(layout, box.left + 1, box.top + 1) == row,
                   "drawing and clicking share rows");
        }
        expect(!core::palette_hit(layout, layout.input.left, layout.input.top),
               "query is not a candidate");
        const auto narrow = core::palette_layout(350, 240, dpi, {13, core::FinderPreview::off});
        expect(narrow.panel.left >= 0 && narrow.panel.right <= 350 && narrow.panel.bottom <= 240,
               "narrow panel fits client");
    }
    for (const auto extent : {0, 10, 50})
    {
        const auto tiny = core::palette_layout(extent, extent, 120, {13, core::FinderPreview::off});
        expect(tiny.visible_rows == 0 && core::width_of(tiny.input) >= 0 &&
                   tiny.panel.bottom <= extent,
               "tiny layout stays nonnegative and bounded");
        expect(!core::palette_hit(tiny, 0, 0), "tiny panel has no clickable row");
    }
    expect(core::palette_layout(1000, 800, 96, {0, core::FinderPreview::off}).visible_rows == 1,
           "no results reserves a hint row");
}

void verify_palette_controller()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(InsertText{"body"}));
    const auto before = controller.apply_frame(app::SelectAll{});
    auto frame = controller.apply_frame(app::OpenCommandPalette{});
    expect(frame.command_palette.has_value() && frame.command_line.has_value(),
           "ordinary mode opens shared input");
    expect(frame.caret == before.caret &&
               frame.lines.front().selection == before.lines.front().selection,
           "opening keeps body selection and caret");
    static_cast<void>(controller.apply_frame(app::CommandText{":fz"}));
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.command_line.value_or(core::InputLineView{}).text == ":set fontsize=",
           "Enter on a fill candidate stages the value");
    expect(frame.command_palette.has_value() && editor.settings().writes() == 0,
           "fill does not save");
    static_cast<void>(controller.apply_frame(app::CommandText{"18"}));
    frame = controller.apply_frame(app::ActivateCommandChoice{0});
    expect(!frame.command_line.has_value() && frame.settings.font_size.points() == 18 &&
               editor.settings().writes() == 1,
           "click activation shares Ex evaluation and persistence");
    expect(frame.lines.front().selection == before.lines.front().selection &&
               frame.lines.front().text == "body",
           "execution preserves body and selection");
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{":set fontsize=90"}));
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.command_message.has_value() && editor.settings().writes() == 1,
           "invalid value uses Ex failure and does not save");
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{":drac"}));
    editor.settings().fail(app::SettingsFailure::unwritable);
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.command_message.has_value() && !frame.settings.theme.has_value(),
           "failed save keeps the previous theme");
    expect(applied(controller, HistoryAction{HistoryDirection::undo}).empty(),
           "palette work adds no body undo entries");
}

void verify_palette_guide()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(InsertText{"body"}));
    const auto before = controller.apply_frame(app::SelectAll{});
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{":set noguide"}));
    const auto hidden = controller.apply_frame(app::SubmitCommand{});
    expect(hidden.settings.guide == core::GuideVisibility::hidden &&
               editor.settings().writes() == 1,
           "palette executes noguide through shared Ex persistence");
    expect(hidden.lines.front().text == "body" && hidden.caret == before.caret &&
               hidden.lines.front().selection == before.lines.front().selection,
           "palette guide preserves body caret and selection");
    editor.settings().fail(app::SettingsFailure::unwritable);
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{":set guide"}));
    const auto failed = controller.apply_frame(app::SubmitCommand{});
    expect(failed.settings.guide == core::GuideVisibility::hidden &&
               failed.settings_failure.has_value(),
           "palette keeps guide on persistence failure");
    expect(applied(controller, HistoryAction{HistoryDirection::undo}).empty(),
           "palette guide adds no text undo entries");
}

void verify_palette_unknown_theme()
{
    Editing editor;
    auto &controller = editor.controller();
    for (const auto query : {"colorscheme missing", "colorscheme systemx", "colorscheme dracula|q"})
    {
        static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
        static_cast<void>(controller.apply_frame(app::CommandText{":" + std::string(query)}));
        const auto frame = controller.apply_frame(app::SubmitCommand{});
        const auto expected = core::evaluate_ex(query, frame.settings, frame.appearance);
        expect(!frame.command_palette.has_value() && frame.command_message.has_value(),
               "invalid explicit theme closes with an error");
        if (!expected && frame.command_message.has_value())
        {
            expect(frame.command_message.value().text() ==
                       core::ex_failure_message(expected.error()).text(),
                   "palette reports the same Ex error");
        }
    }
    expect(editor.settings().writes() == 0, "unknown themes and pipes do not save");
}

void verify_palette_input_isolation()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(InsertText{"body"}));
    static_cast<void>(controller.apply_frame(ComposeText{composed_of("あ", {}, 0)}));
    auto frame = controller.apply_frame(app::OpenCommandPalette{});
    expect(!frame.command_palette.has_value() && frame.composition.has_value(),
           "active composition prevents opening");
    static_cast<void>(controller.apply_frame(CancelComposition{}));
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(ComposeText{composed_of("あ", {}, 0)}));
    frame = controller.apply_frame(CommitText{"界"});
    expect(!frame.composition.has_value() && frame.lines.front().text == "body",
           "late IME events cannot edit the body");
    expect(frame.command_line.value_or(core::InputLineView{}).text == "界" &&
               !frame.command_composition.has_value(),
           "the commit goes into the palette query instead (ADR 0061)");
    static_cast<void>(controller.apply_frame(app::EditCommand{core::CommandEdit::backspace}));
    static_cast<void>(controller.apply_frame(app::CommandText{":"}));
    editor.clipboard().hold(std::string("set guifont=MS Gothic:h17"));
    frame = controller.apply_frame(app::PasteCommand{});
    expect(frame.command_line.value_or(core::InputLineView{}).text == ":set guifont=MS Gothic:h17",
           "paste targets the palette query");
    editor.clipboard().hold(std::string("\nbody leak"));
    frame = controller.apply_frame(app::PasteCommand{});
    expect(frame.command_message.has_value(),
           "invalid paste reports inline without replacing input");
    editor.clipboard().hold(std::unexpected(app::ClipboardFailure::read_failed));
    frame = controller.apply_frame(app::PasteCommand{});
    expect(frame.command_message.has_value() &&
               frame.command_message.value().text() == "クリップボードを読めませんでした" &&
               frame.command_line.value_or(core::InputLineView{}).text ==
                   ":set guifont=MS Gothic:h17",
           "a clipboard that cannot be read says so and keeps the query");
    frame = controller.apply_frame(app::OpenCommandPalette{});
    expect(frame.command_palette.has_value() && editor.settings().writes() == 0,
           "Ctrl+P in the open palette keeps it open (ADR 0150 decision 2)");
    frame = controller.apply_frame(app::CancelCommand{});
    expect(!frame.command_palette.has_value() && editor.settings().writes() == 0, "Esc cancels");
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::EditCommand{core::CommandEdit::backspace}));
    frame = controller.apply_frame(app::EditCommand{core::CommandEdit::backspace});
    expect(frame.command_palette.has_value(), "backspace in an empty palette keeps it open");
    static_cast<void>(controller.apply_frame(app::CommandText{"!"}));
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.command_palette.has_value() && editor.settings().writes() == 0,
           "Enter with no candidates is harmless");
    frame = controller.apply_frame(app::ActivateCommandChoice{90});
    expect(frame.command_palette.has_value(), "stale row activation is ignored");
}

void verify_palette_vim_modes()
{
    for (const auto entry : {U' ', U'i', U'v', U'V', U'd', U'2'})
    {
        Editing editor;
        auto &controller = editor.controller();
        static_cast<void>(controller.apply_frame(InsertText{"body"}));
        static_cast<void>(controller.apply_frame(app::SelectEditMode{EditMode::vim}));
        static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{entry}}));
        const auto before = controller.frame();
        const auto vim = controller.vim_state();
        static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
        auto frame = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'x'}});
        expect(frame.lines.front().text == "body" && frame.vim_mode == before.vim_mode,
               "palette blocks body Vim commands without resetting mode");
        static_cast<void>(controller.apply_frame(app::CommandText{":drac"}));
        frame = controller.apply_frame(app::SubmitCommand{});
        expect(frame.settings.theme == core::ThemeChoice::from(core::BuiltinTheme::dracula),
               "theme executes in every Vim state");
        expect(frame.caret == before.caret &&
                   frame.lines.front().selection == before.lines.front().selection,
               "Vim caret and selection survive palette execution");
        const auto after = controller.vim_state();
        expect(after.count == vim.count && after.pending.has_value() == vim.pending.has_value(),
               "counts and pending presence survive");
        if (vim.pending.has_value() && after.pending.has_value())
        {
            expect(after.pending.value().operation == vim.pending.value().operation &&
                       after.pending.value().count == vim.pending.value().count,
                   "pending operation and count survive");
        }
    }
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(app::SelectEditMode{EditMode::vim}));
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}}));
    auto frame = controller.apply_frame(app::OpenCommandPalette{});
    expect(frame.command_palette.has_value(), "palette replaces an Ex input session");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    frame = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}});
    expect(frame.command_line.has_value() && !frame.command_palette.has_value(),
           "Ex still opens independently after palette cancellation");
}
[[nodiscard]] core::CommandChoice tab_choice(std::string_view title, std::size_t number,
                                             std::optional<std::string_view> folder = std::nullopt)
{
    return core::CommandChoice{fixed_text(title),
                               "tabnext " + std::to_string(number),
                               core::CommandChoiceKind::execute,
                               folder.has_value() ? std::optional{fixed_text(folder.value())}
                                                  : std::nullopt,
                               core::PaletteOrigin::tab,
                               std::nullopt,
                               {}};
}

[[nodiscard]] std::vector<std::string> commands_of(const std::vector<core::CommandChoice> &choices)
{
    std::vector<std::string> commands;
    for (const auto &choice : choices)
    {
        commands.push_back(choice.command);
    }
    return commands;
}

// frame の面の窓（ADR 0062 の決定 2）が結果の全体と同じときの実行の列。窓が全体でなければ印
// "<window>" を足し、全件を言う期待に一致させない（候補が上限以下の試験の確かめ）。
[[nodiscard]] std::vector<std::string> whole_commands_of(const app::CommandPaletteView &view)
{
    auto commands = commands_of(view.rows);
    if (view.first != 0 || view.rows.size() != view.total)
    {
        commands.emplace_back("<window>");
    }
    return commands;
}

// 絞り込みの結果の位置の列を候補に写す（全件を読むのは試験だけ・ADR 0062 の決定 1）。
[[nodiscard]] std::vector<core::CommandChoice>
listed_choices_of(const std::vector<core::CommandChoice> &entries, core::PaletteScope scope,
                  std::string_view query)
{
    std::vector<core::CommandChoice> listed;
    for (const std::size_t position : core::listed_positions(entries, scope, query))
    {
        listed.push_back(entries.at(position));
    }
    return listed;
}

// 面の結果の全件（試験だけが読む。controller と frame は件数・1 件・行の範囲を読む）。
[[nodiscard]] std::vector<core::CommandChoice> rows_of(const core::CommandPalette &palette)
{
    return palette.rows(0, palette.count());
}

[[nodiscard]] bool query_is(std::string_view input, core::PaletteScope scope,
                            std::string_view query)
{
    const auto split = core::palette_query_of(input);
    return split.scope == scope && split.query == query;
}

// 命令を打ち終えて引数を絞る入力は、先頭一致の候補が Ex の Tab 補完と同じ表の順で先に並ぶ（#712）。
void verify_palette_prefix_order()
{
    const auto themes = core::ThemeCatalog::builtins();
    const auto fonts = core::FontFamilies::from(std::vector<std::string>{});
    std::vector<std::string> named;
    for (const auto &name : themes.names())
    {
        named.push_back("colorscheme " + name);
    }
    named.emplace_back("colorscheme system");
    const auto themed = commands_of(choices_for(":colorscheme "));
    expect(themed.size() > named.size() &&
               std::ranges::equal(std::span{themed}.first(named.size()), named),
           "colorscheme arguments follow the theme catalog order");
    for (const std::string_view query :
         {"colorscheme ", "colorscheme v", "colorscheme V", "set ", "set no", "tab"})
    {
        const auto completions = core::command_completions(query, themes, fonts);
        const auto listed = commands_of(choices_for(":" + std::string(query)));
        expect(!completions.empty() && listed.size() >= completions.size() &&
                   std::ranges::equal(std::span{listed}.first(completions.size()), completions),
               (std::string{query} + ": prefix matches follow the Ex completion order").c_str());
    }
}

// 出どころの記号の表（ADR 0060 の決定 2）。先頭の 1 文字が表にあればその出どころと残り、無ければ
// files と入力の全体。案内の文字列も同じ表から作る。
void verify_palette_marks()
{
    expect(query_is("", core::PaletteScope::files, ""), "an empty input lists every file");
    expect(query_is("#abc", core::PaletteScope::tabs, "abc"), "the hash mark selects the tabs");
    expect(query_is(":set", core::PaletteScope::commands, "set"),
           "the colon mark selects the commands");
    expect(query_is("abc", core::PaletteScope::files, "abc"), "plain text searches the files");
    expect(query_is("@a", core::PaletteScope::history, "a"), "the at mark selects the history");
    expect(query_is("/a", core::PaletteScope::folder, "a") &&
               query_is("/", core::PaletteScope::folder, ""),
           "the slash mark selects the same folder");
    expect(query_is("*a", core::PaletteScope::bookmarks, "a") &&
               query_is("~a", core::PaletteScope::files, "~a"),
           "the star selects bookmarks while unknown marks are plain search text");
    expect(query_is("?ほぞん", core::PaletteScope::operations, "ほぞん") &&
               query_is("?", core::PaletteScope::operations, ""),
           "the question mark selects the operations");
    expect(query_is("!foo bar", core::PaletteScope::project_hits, "foo bar") &&
               query_is("!", core::PaletteScope::project_hits, "") &&
               query_is(":!dir", core::PaletteScope::commands, "!dir"),
           "the exclamation mark selects the project search and a colon keeps its own bang");
    expect(query_is("a#", core::PaletteScope::files, "a#"), "only the first character is a mark");
    expect(std::string(
               core::palette_mark_hint(nenenib::core::DisplayLanguage::japanese, false).text()) +
                   "　^ 診断" ==
               core::palette_mark_hint(nenenib::core::DisplayLanguage::japanese, true).text(),
           "LSP on adds the diagnostics group last");
    expect(core::palette_mark_hint(nenenib::core::DisplayLanguage::japanese, true).text() ==
               "# タブ\u3000* ブックマーク\u3000@ 履歴\u3000/ フォルダ\u3000: 設定　? 操作　! "
               "全文　' マーク　^ 診断",
           "the hint is built from the hinted rows of the table");
    expect(core::palette_origin_label(core::PaletteOrigin::tab,
                                      nenenib::core::DisplayLanguage::japanese) == "開いているタブ",
           "the tab origin has its label");
    expect(core::palette_origin_label(core::PaletteOrigin::history,
                                      nenenib::core::DisplayLanguage::japanese) == "履歴",
           "the history origin has its label");
    expect(core::palette_origin_label(core::PaletteOrigin::folder,
                                      nenenib::core::DisplayLanguage::japanese) == "同じフォルダ",
           "the folder origin has its label");
}

// 絞り込みと順（ADR 0060 の決定 4）。scope で残し、query が空なら列の順、名前の当たりが場所だけの
// 当たりより先、同点は列の順、どちらにも当たらなければ落ちる。
void verify_listed_choices()
{
    const std::vector<core::CommandChoice> entries{
        tab_choice("● note.txt", 1, "C:\\work"), tab_choice("無題", 2),
        tab_choice("Notes.md", 3, "C:\\docs"), tab_choice("readme.md", 4, "C:\\notes"),
        core::CommandChoice{fixed_text("tabs"),
                            "tabs",
                            core::CommandChoiceKind::execute,
                            std::nullopt,
                            std::nullopt,
                            std::nullopt,
                            {}}};
    const std::vector<std::string> all{"tabnext 1", "tabnext 2", "tabnext 3", "tabnext 4"};
    expect(commands_of(listed_choices_of(entries, core::PaletteScope::files, "")) == all,
           "files keeps every entry with an origin in list order");
    expect(commands_of(listed_choices_of(entries, core::PaletteScope::tabs, "")) == all,
           "tabs keeps the tab entries in list order");
    expect(listed_choices_of(entries, core::PaletteScope::commands, "").empty(),
           "commands are not listed from the entries");
    expect(commands_of(listed_choices_of(entries, core::PaletteScope::tabs, "NOTE")) ==
               std::vector<std::string>{"tabnext 3", "tabnext 1", "tabnext 4"},
           "name hits come first in score order and a folder hit follows, ignoring case");
    const std::vector<core::CommandChoice> folder_first{
        tab_choice("a.md", 1, "C:\\note"),
        tab_choice("x-note-with-a-rather-long-name.txt", 2, "C:\\work")};
    expect(commands_of(listed_choices_of(folder_first, core::PaletteScope::files, "note")) ==
               std::vector<std::string>{"tabnext 2", "tabnext 1"},
           "a name hit beats a shorter folder-only hit");
    const std::vector<core::CommandChoice> twins{tab_choice("x.txt", 1), tab_choice("a.txt", 2),
                                                 tab_choice("a.txt", 3)};
    expect(commands_of(listed_choices_of(twins, core::PaletteScope::tabs, "a")) ==
               std::vector<std::string>{"tabnext 2", "tabnext 3"},
           "equal scores keep list order");
    expect(listed_choices_of(entries, core::PaletteScope::files, "zq").empty(),
           "an entry that matches neither name nor folder is dropped");
    expect(commands_of(listed_choices_of(entries, core::PaletteScope::files, "work")) ==
               std::vector<std::string>{"tabnext 1"},
           "the folder and the name are searched together");
}

// 場所・区切り・名前は一つのバイト座標で照合する（ADR 0096）。区間を越えても点を変えない。
void verify_listed_location_segments()
{
    const std::vector<core::CommandChoice> boundary{tab_choice("😀本.txt", 1, "道A"),
                                                    tab_choice("😀本.txt", 2, "道B")};
    expect(core::listed_positions(boundary, core::PaletteScope::files, "a\\😀本") ==
               std::vector<std::size_t>{0},
           "a location tail, separator and Unicode name match across all three segments");
    const std::vector<core::CommandChoice> byte_gaps{tab_choice("B", 1, "A日"),
                                                     tab_choice("B", 2, "Axx")};
    expect(core::listed_positions(byte_gaps, core::PaletteScope::files, "AB") ==
               std::vector<std::size_t>{1, 0},
           "a cross-segment skip counts Japanese bytes rather than characters");
    const std::vector<core::CommandChoice> first_gaps{tab_choice("xxxB", 1, "xA"),
                                                      tab_choice("B", 2, "Axxxx")};
    expect(core::listed_positions(first_gaps, core::PaletteScope::files, "A\\B") ==
               std::vector<std::size_t>{1, 0},
           "the first location skip keeps its fourfold weight across segment boundaries");
}

// 照合はコードポイントの境目で行う（ADR 0061 の決定 6）。日本語の query は日本語の名前に当たり、
// 別の文字の継続バイトにまたがる並びには当たらない。ASCII の点は今までと同じ。
void verify_listed_code_points()
{
    const std::vector<core::CommandChoice> names{
        tab_choice("日本語メモ", 1), tab_choice("メモ.txt", 2), tab_choice("めも.md", 3),
        tab_choice("Memo帳.txt", 4), tab_choice("アあ", 5),     tab_choice("memo.txt", 6)};
    expect(commands_of(listed_choices_of(names, core::PaletteScope::files, "メモ")) ==
               std::vector<std::string>{"tabnext 2", "tabnext 1"},
           "a katakana query hits the katakana names, the shorter skip first");
    expect(commands_of(listed_choices_of(names, core::PaletteScope::files, "めも")) ==
               std::vector<std::string>{"tabnext 3"},
           "a hiragana query hits only the hiragana name");
    // め は E3 82 81。「アあ」は E3 82 A2 E3 81 82 で、バイトの部分列としては E3 82 81 を含む。
    expect(listed_choices_of(names, core::PaletteScope::files, "め").size() == 1 &&
               listed_choices_of(names, core::PaletteScope::files, "め").front().command ==
                   "tabnext 3",
           "a character never matches across the bytes of two other characters");
    expect(listed_choices_of(names, core::PaletteScope::files, "ア め").empty(),
           "the spaced query still needs every character on a boundary");
    expect(commands_of(listed_choices_of(names, core::PaletteScope::files, "MEMO帳")) ==
               std::vector<std::string>{"tabnext 4"},
           "ASCII and Japanese mix in one query, ASCII ignoring case");
    expect(commands_of(listed_choices_of(names, core::PaletteScope::files, "帳txt")) ==
               std::vector<std::string>{"tabnext 4"},
           "a Japanese character is followed by ASCII in the same name");
    expect(commands_of(listed_choices_of(names, core::PaletteScope::files, "memo")) ==
               std::vector<std::string>{"tabnext 6", "tabnext 4"},
           "ASCII scores still count bytes: the shorter name comes first");
    expect(choices_for("メモ").empty() &&
               choices_for("drac").front().command == "colorscheme dracula",
           "the Ex commands take the same matcher");
}

// CommandPalette は開いたときの列を持ち、入力の先頭の記号で出どころを切り替える（決定 1・5）。
void verify_palette_sources()
{
    const std::vector<core::CommandChoice> tabs{tab_choice("● note.txt", 1), tab_choice("無題", 2),
                                                tab_choice("Notes.md", 3),
                                                tab_choice("another note", 4)};
    const std::vector<std::string> all{"tabnext 1", "tabnext 2", "tabnext 3", "tabnext 4"};
    const auto empty = core::CommandPalette::opened(tabs, "", core::EditMode::ordinary);
    expect(empty.scope() == core::PaletteScope::files && commands_of(rows_of(empty)) == all &&
               empty.selected() == 0,
           "an empty input lists every entry with an origin");
    const auto listed =
        core::CommandPalette::opened(tabs, "#", core::EditMode::ordinary).selected_at(2);
    expect(listed.scope() == core::PaletteScope::tabs && listed.input().text() == "#" &&
               listed.selected() == 2 && commands_of(rows_of(listed)) == all,
           "the hash input opens on the given row");
    expect(core::CommandPalette::opened(tabs, "#", core::EditMode::ordinary)
                   .selected_at(9)
                   .selected() == 0,
           "a row outside the choices selects the first");
    const auto filtered = listed.inserted("NOTE").value();
    expect(commands_of(rows_of(filtered)) ==
                   std::vector<std::string>{"tabnext 3", "tabnext 4", "tabnext 1"} &&
               filtered.selected() == 0,
           "a query keeps the matching titles in score order, ignoring case");
    expect(listed.edited(core::CommandEdit::complete_next).selected() == 3 &&
               listed.edited(core::CommandEdit::complete_previous).selected() == 1,
           "up and down move the selection over the tab rows");
    const auto erased = listed.edited(core::CommandEdit::backspace);
    expect(erased.input().text().empty() && erased.scope() == core::PaletteScope::files &&
               commands_of(rows_of(erased)) == all,
           "erasing the mark lists every entry");
    for (const auto query : {":", ":drac", ":fz", ":set fontsize=18", ":colorscheme missing"})
    {
        const auto commands = empty.inserted(query).value();
        expect(commands.scope() == core::PaletteScope::commands &&
                   commands_of(rows_of(commands)) == commands_of(choices_for(query)),
               "the colon mark gives the same commands as before");
    }
    auto staged = empty.inserted(":fz").value().filled("set fontsize=").value();
    expect(staged.input().text() == ":set fontsize=" &&
               staged.scope() == core::PaletteScope::commands,
           "fill stages the command behind the colon mark");
    while (!staged.input().text().empty())
    {
        staged = staged.edited(core::CommandEdit::backspace);
    }
    expect(commands_of(rows_of(staged.inserted("#").value())) == all, "the entries survive a fill");
}

// 絞り込みの結果は入力が変わったときだけ作り、選択を動かす道は同じ結果を共有する（ADR 0062 の
// 決定 1）。読む口は件数・1 件・行の範囲で、範囲の外は無しか切り詰め。
void verify_palette_result_shared()
{
    using core::CommandEdit;
    const std::vector<core::CommandChoice> tabs{tab_choice("● note.txt", 1), tab_choice("無題", 2),
                                                tab_choice("Notes.md", 3),
                                                tab_choice("another note", 4)};
    const auto palette = core::CommandPalette::opened(tabs, "", core::EditMode::ordinary);
    expect(palette.edited(CommandEdit::complete_next).shares_result_with(palette) &&
               palette.edited(CommandEdit::complete_previous).shares_result_with(palette),
           "up and down share the result");
    expect(palette.selected_at(3).shares_result_with(palette) &&
               palette.selected_at(9).shares_result_with(palette),
           "selecting a row shares the result");
    const auto commands = core::CommandPalette::opened({}, ":", core::EditMode::ordinary);
    expect(commands.edited(CommandEdit::complete_next).shares_result_with(commands) &&
               commands.selected_at(2).shares_result_with(commands),
           "the command rows are shared the same way");
    expect(!palette.inserted("n").value().shares_result_with(palette) &&
               !commands.filled("set fontsize=").value().shares_result_with(commands),
           "typing and filling rebuild the result");
    const auto typed = palette.inserted("n").value();
    expect(!typed.edited(CommandEdit::backspace).shares_result_with(typed) &&
               typed.edited(CommandEdit::left).shares_result_with(typed) &&
               typed.edited(CommandEdit::home).shares_result_with(typed),
           "changing text rebuilds the result while caret-only edits share it (ADR 0091)");
    const auto last = palette.choice_at(3);
    expect(palette.count() == 4 && last.has_value() && last.value().command == "tabnext 4" &&
               !palette.choice_at(4).has_value(),
           "one row is read by its index and none outside");
    expect(commands_of(palette.rows(1, 2)) == std::vector<std::string>{"tabnext 2", "tabnext 3"} &&
               commands_of(palette.rows(2, 100)) ==
                   std::vector<std::string>{"tabnext 3", "tabnext 4"} &&
               palette.rows(4, 1).empty() && palette.rows(0, 0).empty(),
           "a row range is cut at the end of the result");
}

[[nodiscard]] bool same_choice(const core::CommandChoice &left, const core::CommandChoice &right)
{
    const bool same_detail =
        left.detail.has_value() == right.detail.has_value() &&
        (!left.detail.has_value() ||
         (right.detail.has_value() && left.detail.value().text() == right.detail.value().text()));
    return left.label.text() == right.label.text() && left.command == right.command &&
           left.kind == right.kind && same_detail && left.origin == right.origin &&
           left.operation == right.operation && left.key == right.key;
}

[[nodiscard]] bool same_rows(const core::CommandPalette &left, const core::CommandPalette &right)
{
    return left.count() == right.count() &&
           std::ranges::equal(rows_of(left), rows_of(right), same_choice);
}

[[nodiscard]] std::vector<core::CommandChoice> filtering_entries()
{
    std::vector<core::CommandChoice> entries{tab_choice("Ax", 1, "D:\\AB\\Z"),
                                             tab_choice("AB", 2),
                                             tab_choice("aB", 3),
                                             tab_choice("abc", 4),
                                             tab_choice("日本A😀B", 5, "D:\\日本😀"),
                                             tab_choice("Z.txt", 6, "D:\\A"),
                                             tab_choice("Ab", 7),
                                             tab_choice("memo", 8)};
    entries.at(2).origin = core::PaletteOrigin::history;
    entries.at(3).origin = core::PaletteOrigin::folder;
    entries.at(4).origin = core::PaletteOrigin::bookmarked_tab;
    entries.at(5).origin = core::PaletteOrigin::folder;
    entries.at(6).origin = core::PaletteOrigin::bookmark;
    return entries;
}

void verify_palette_incremental_results()
{
    const auto entries = filtering_entries();
    const std::array<std::pair<std::string_view, std::string_view>, 13> queries{{{"", "a"},
                                                                                 {"a", "b"},
                                                                                 {"#a", "b"},
                                                                                 {"*a", "b"},
                                                                                 {"@a", "b"},
                                                                                 {"/a", "b"},
                                                                                 {":co", "lo"},
                                                                                 {"?c", "trl"},
                                                                                 {"日本", "😀"},
                                                                                 {"a ", "b"},
                                                                                 {" a", "b"},
                                                                                 {"zq", "x"},
                                                                                 {"#", "A"}}};
    for (const auto &[initial, suffix] : queries)
    {
        const auto before =
            core::CommandPalette::opened(entries, initial, core::EditMode::ordinary);
        const auto after = before.inserted(suffix).value();
        const auto complete = core::CommandPalette::opened(
            entries, std::string(initial) + std::string(suffix), core::EditMode::ordinary);
        expect(same_rows(after, complete) && after.selected() == 0 &&
                   after.input().text() == complete.input().text(),
               "appending a query preserves every fully scored row in every source");
        const auto unchanged =
            core::CommandPalette::opened(entries, initial, core::EditMode::ordinary);
        expect(same_rows(before, unchanged) && before.input().text() == initial,
               "filtering a new snapshot does not change the previous result");
    }
    const auto named = core::CommandPalette::opened(entries, "a", core::EditMode::ordinary);
    const auto located = named.inserted("b").value();
    expect(commands_of(rows_of(located)) == std::vector<std::string>{"tabnext 2", "tabnext 3",
                                                                     "tabnext 7", "tabnext 4",
                                                                     "tabnext 5", "tabnext 1"},
           "a former name hit becomes a location hit and is rescored behind every name hit");
    const std::array<std::size_t, 3> reversed{6, 2, 1};
    expect(core::listed_positions(entries, core::PaletteScope::files, "ab", reversed) ==
               std::vector<std::size_t>{1, 2, 6},
           "a subset is ordered by original entry position rather than the old result order");
}

void verify_palette_input_reuse()
{
    using core::CommandEdit;
    const auto entries = filtering_entries();
    for (const std::string_view input : {"a", ":co", "?c"})
    {
        const auto before =
            core::CommandPalette::opened(entries, input, core::EditMode::ordinary).selected_at(1);
        const std::array<std::pair<CommandEdit, std::size_t>, 4> edits{
            {{CommandEdit::left, input.size() - 1},
             {CommandEdit::right, input.size()},
             {CommandEdit::home, 0},
             {CommandEdit::end, input.size()}}};
        for (const auto &[edit, caret] : edits)
        {
            const auto after = before.edited(edit);
            expect(after.shares_result_with(before) && same_rows(after, before) &&
                       after.input().text() == input && after.input().caret().value == caret &&
                       after.selected() == 0,
                   "caret editing shares the result and preserves the old caret and reset rules");
        }
        const auto first = before.edited(CommandEdit::home);
        const auto unchanged = first.edited(CommandEdit::backspace);
        expect(unchanged.shares_result_with(first) && same_rows(unchanged, first) &&
                   unchanged.input().caret().value == 0,
               "backspace at the beginning keeps the same text and result");
        const auto empty = before.inserted("").value();
        expect(empty.shares_result_with(before) && same_rows(empty, before) &&
                   empty.selected() == 0,
               "inserting nothing keeps the result and still resets the selection");
    }
}

void verify_palette_refilter_boundaries()
{
    using core::CommandEdit;
    const auto entries = filtering_entries();
    for (const std::string_view input : {"ab", "#a", "@a", "*a", "/a", ":a", "?c"})
    {
        const auto before = core::CommandPalette::opened(entries, input, core::EditMode::ordinary);
        const auto removed = before.edited(CommandEdit::home).edited(CommandEdit::erase);
        const auto complete =
            core::CommandPalette::opened(entries, removed.input().text(), core::EditMode::ordinary);
        expect(same_rows(removed, complete) && removed.selected() == 0,
               "removing a prefix or source mark fully refilters the entries");
        const auto inserted = before.edited(CommandEdit::left).inserted("x").value();
        const auto from_scratch = core::CommandPalette::opened(entries, inserted.input().text(),
                                                               core::EditMode::ordinary);
        expect(same_rows(inserted, from_scratch), "inserting in the middle uses the full matcher");
    }
    const auto before = core::CommandPalette::opened(entries, "ab", core::EditMode::ordinary);
    const auto grown = before.extended({tab_choice("ABx", 9)});
    const auto narrowed = grown.inserted("x").value();
    expect(commands_of(rows_of(narrowed)) == std::vector<std::string>{"tabnext 9", "tabnext 1"},
           "newly arrived entries participate in the next narrowed query");
    expect(before.count() == 6 && grown.count() == 7,
           "extending and narrowing leave the previous candidate snapshots unchanged");
}

void verify_palette_opened_owns_candidates()
{
    std::vector<core::CommandChoice> raw{tab_choice("AB", 1), tab_choice("cx", 2)};
    raw.front().command = std::string(80, 'm');
    raw.front().key = std::string(80, 'k');
    core::CommandChoice *const elements = raw.data();
    char *const command = raw.front().command.data();
    char *const key = raw.front().key.data();
    const auto palette = core::CommandPalette::opened(
        static_cast<std::vector<core::CommandChoice> &&>(raw), "a", core::EditMode::ordinary);
    elements[1].label = core::DisplayText::parse("AB").value();
    command[0] = 'n';
    key[0] = 'q';
    const auto first = palette.choice_at(0);
    expect(palette.count() == 1 && first.has_value() &&
               first.value().command == std::string(80, 'm') &&
               first.value().key == std::string(80, 'k'),
           "opened copies raw candidates even when called with an xvalue and retained aliases");
    const auto narrowed = palette.inserted("b").value();
    const auto narrowed_choice = narrowed.choice_at(0);
    expect(narrowed.count() == 1 && narrowed_choice.has_value() &&
               narrowed_choice.value().command == std::string(80, 'm'),
           "a changed external candidate cannot alter the incremental result");
    const auto complete = palette.edited(core::CommandEdit::home).edited(core::CommandEdit::erase);
    const auto last = complete.choice_at(1);
    expect(complete.count() == 2 && last.has_value() && last.value().label.text() == "cx",
           "full refiltering sees the same original candidate snapshot");
}

void verify_palette_extended_owns_candidates()
{
    const auto before =
        core::CommandPalette::opened({tab_choice("Ax", 1)}, "a", core::EditMode::ordinary);
    std::vector<core::CommandChoice> more{tab_choice("AB", 2)};
    more.front().command = std::string(80, 'm');
    more.front().key = std::string(80, 'k');
    char *const command = more.front().command.data();
    char *const key = more.front().key.data();
    const auto grown = before.extended(static_cast<std::vector<core::CommandChoice> &&>(more));
    command[0] = 'n';
    key[0] = 'q';
    const auto added = grown.choice_at(1);
    expect(grown.count() == 2 && added.has_value() &&
               added.value().command == std::string(80, 'm') &&
               added.value().key == std::string(80, 'k'),
           "extended copies string storage instead of adopting mutable raw buffer aliases");
    const auto narrowed = grown.inserted("b").value();
    const auto narrowed_choice = narrowed.choice_at(0);
    const auto previous_choice = before.choice_at(0);
    expect(narrowed.count() == 1 && narrowed_choice.has_value() &&
               narrowed_choice.value().command == std::string(80, 'm') && before.count() == 1 &&
               previous_choice.has_value() && previous_choice.value().command == "tabnext 1",
           "narrowing the extended snapshot preserves both new and previous candidates");
}

// Ctrl+P と「∨」は同じ列を開き、Enter はタブを切り替え、`:` の後ろは今までどおり（決定 6）。
void verify_palette_entries_controller()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(InsertText{"one"}));
    static_cast<void>(controller.apply_frame(app::NewTab{}));
    static_cast<void>(controller.apply_frame(InsertText{"two"}));
    static_cast<void>(controller.apply_frame(app::NewTab{}));
    static_cast<void>(controller.apply_frame(InsertText{"three"}));
    static_cast<void>(controller.apply_frame(app::SwitchTab{1}));
    const std::vector<std::string> all{"tabnext 1", "tabnext 2", "tabnext 3"};
    auto frame = controller.apply_frame(app::OpenCommandPalette{});
    const auto opened = frame.command_palette.value_or(app::CommandPaletteView{});
    bool marked = frame.command_palette.has_value();
    for (const auto &choice : opened.rows)
    {
        marked = marked && choice.origin == std::optional{core::PaletteOrigin::tab};
    }
    expect(marked && whole_commands_of(opened) == all,
           "Ctrl+P lists the tabs in band order with the tab origin");
    expect(frame.command_line.value_or(core::InputLineView{}).text.empty() &&
               frame.command_line.value_or(core::InputLineView{}).completions.empty() &&
               opened.selected == 0,
           "Ctrl+P opens with an empty input on the first row without Ex completions");
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.active_tab == 0 && !frame.command_palette.has_value() &&
               frame.lines.front().text == "one",
           "Enter on a Ctrl+P row switches to that tab");
    frame = controller.apply_frame(app::OpenTabList{});
    const auto listed = frame.command_palette.value_or(app::CommandPaletteView{});
    expect(frame.command_line.value_or(core::InputLineView{}).text == "#" && listed.selected == 0 &&
               whole_commands_of(listed) == all,
           "the tab list opens the same entries behind the hash mark on the active tab");
    static_cast<void>(controller.apply_frame(app::EditCommand{core::CommandEdit::complete_next}));
    static_cast<void>(controller.apply_frame(app::EditCommand{core::CommandEdit::complete_next}));
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.active_tab == 2 && !frame.command_palette.has_value() &&
               frame.lines.front().text == "three",
           "Enter on a tab list row switches like SwitchTab");
    frame = controller.apply_frame(app::OpenTabList{});
    expect(frame.command_palette.value_or(app::CommandPaletteView{}).selected == 2,
           "the tab list selects the active tab");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    frame = controller.apply_frame(app::CommandText{":colo"});
    expect(frame.command_line.value_or(core::InputLineView{}).completions ==
               core::CommandLine::empty().inserted(":colo").value().completions(),
           "the colon mark keeps the Ex completions of its input");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{":colorscheme dracula"}));
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.settings.theme == core::ThemeChoice::from(core::BuiltinTheme::dracula) &&
               !frame.command_palette.has_value() && frame.active_tab == 2,
           "a command behind the colon mark changes the theme as before");
}

// 1 つの言語と LSP のオン・オフの案内の組の境目。頼んだ答えを見せる記号（参照 `&`・記号 `%`）は
// 案内に出さず、診断 `^` は LSP がオンのときだけ（ADR 0060 の 2026-11-22 の追補）。
void verify_palette_hint_groups(nenenib::core::DisplayLanguage language, bool language_server)
{
    const auto hint = core::palette_mark_hint(language, language_server);
    const auto text = hint.text();
    const auto starts = core::palette_mark_hint_starts(language, language_server);
    const auto marks = core::palette_hinted_marks(language_server);
    const auto separator = core::ui_text(core::UiMessage::palette_mark_separator, language);
    bool marked = starts.size() == marks.size() && starts.front() == 0;
    for (std::size_t index = 0; marked && index < starts.size(); ++index)
    {
        const auto at = starts.at(index);
        marked = at + 1 < text.size() && text.at(at) == marks.at(index).mark &&
                 text.at(at + 1) == ' ' &&
                 (index == 0 || text.substr(at - separator.size(), separator.size()) == separator);
    }
    expect(marked, "every group of the mark hint starts at its mark after the separator");
    expect(!text.contains("& ") && !text.contains("% ") && text.contains("^ ") == language_server &&
               text.contains("' ") && starts.size() == (language_server ? 9U : 8U),
           "the mark hint shows 8 groups with the marks, and diagnostics only with LSP on");
}

// 記号の案内の組の境目（#1640）。各組は記号で始まり、前は表の区切り。3 言語 × LSP のオン・オフ。
void verify_palette_hint_starts()
{
    for (const bool language_server : {false, true})
    {
        for (const auto language :
             {nenenib::core::DisplayLanguage::japanese, nenenib::core::DisplayLanguage::english,
              nenenib::core::DisplayLanguage::simplified_chinese})
        {
            verify_palette_hint_groups(language, language_server);
        }
    }
    expect(core::palette_query_of("&x").scope == core::PaletteScope::references &&
               core::palette_query_of("%x").scope == core::PaletteScope::symbols &&
               core::palette_query_of("^x").scope == core::PaletteScope::diagnostics,
           "a typed mark that the hint leaves out still selects its source");
}

// 記号の案内の置き場（#1640）。入る最も前の組から出し、組の途中で切らない。描画と同じ配置を読む。
void verify_palette_hint_place(std::uint32_t dpi)
{
    const auto layout = core::palette_layout(1600, 1200, dpi, {13, core::FinderPreview::off});
    const auto &input = layout.input;
    const auto room = width_of(input) - to_pixels(core::palette_hint_gap_dips, dpi);
    const std::array<std::int32_t, 6> roomy{room / 2, room / 3, room / 4, room / 5, room / 6, 8};
    const auto all = core::palette_input_hint(layout, dpi, roomy);
    expect(
        all.first == 0 && all.area == core::LayoutRect{input.right - room / 2, input.top,
                                                       input.right, input.bottom},
        "a hint that fits shows every group, right aligned to the query and as wide as the text");
    const std::array<std::int32_t, 6> tight{room + 40, room + 1, room, room - 30, 60, 30};
    const auto dropped = core::palette_input_hint(layout, dpi, tight);
    expect(dropped.first == 2 &&
               dropped.area ==
                   core::LayoutRect{input.right - room, input.top, input.right, input.bottom} &&
               dropped.area.left == input.left + to_pixels(core::palette_hint_gap_dips, dpi),
           "a narrow query drops the leading groups whole and keeps the gap after the caret");
    const std::array<std::int32_t, 6> wide{room + 6, room + 5, room + 4,
                                           room + 3, room + 2, room + 1};
    const auto none = core::palette_input_hint(layout, dpi, wide);
    expect(none.first == wide.size() && width_of(none.area) == 0 && none.area.right == input.right,
           "a query narrower than the last group shows no hint");
    const auto smallest =
        core::palette_layout(to_pixels(360, dpi), 1200, dpi, {13, core::FinderPreview::off});
    const auto least = width_of(smallest.input) - to_pixels(core::palette_hint_gap_dips, dpi);
    const std::array<std::int32_t, 6> long_text{least + 300, least + 200, least + 100,
                                                least,       90,          40};
    expect(core::palette_input_hint(smallest, dpi, long_text).first == 3,
           "the smallest window shows the trailing groups that fit");
}

// F1 の一覧の鍵の欄（#1658）。112 DIP 以下の枠は今までと同じ欄、広い枠は欄を広げて名前の欄を
// 縮め、名前の最小 120 DIP が残らなければ欄ごと出さない（枠を途中で切らない）。
void verify_palette_key_note(const core::LayoutRect &row, std::uint32_t dpi)
{
    const auto plain = core::palette_row_note(row, dpi);
    const auto plain_label = core::palette_row_label(row, dpi, true);
    expect(core::palette_row_note(row, dpi, 0) == plain &&
               core::palette_row_note(row, dpi, to_pixels(112, dpi)) == plain &&
               core::palette_row_label(row, dpi, plain) == plain_label,
           "a key cap up to 112 DIP keeps the note and the name as before");
    const auto wide = to_pixels(140, dpi);
    const auto note = core::palette_row_note(row, dpi, wide);
    const auto label = core::palette_row_label(row, dpi, note);
    expect(note.right == plain.right && width_of(note) == wide && label.left == plain_label.left &&
               note.left - label.right == to_pixels(12, dpi),
           "a wider key cap widens the note to its width and narrows the name");
    const auto inset = to_pixels(8, dpi) * 2;
    const auto height = row.bottom - row.top;
    const core::LayoutRect least{0, 0, wide + to_pixels(132, dpi) + inset * 2, height};
    expect(width_of(core::palette_row_note(least, dpi, wide)) == wide,
           "the wide note stays while the name keeps its minimum");
    const core::LayoutRect narrow{0, 0, wide + to_pixels(132, dpi) + inset * 2 - 1, height};
    expect(width_of(core::palette_row_note(narrow, dpi, wide)) == 0 &&
               core::palette_row_label(narrow, dpi, core::palette_row_note(narrow, dpi, wide)) ==
                   core::LayoutRect{inset, 0, narrow.right - inset, height},
           "a row too narrow for the whole key cap drops it instead of cutting it");
}

// 行の右端の補足と検索欄の案内の欄（ADR 0060 の決定 9）。描画と同じ core の配置を読む。
// 全文検索の当たりの行の 2 段（ADR 0167 の決定 5・採用案の「当たりの行」）。上の段は行の上 3 DIP
// から 19 DIP、下の段はその下から 15 DIP で、どちらも行の内側の幅。行が低ければ行の下端で切る。
void verify_palette_hit_rows(const core::LayoutRect &row, std::uint32_t dpi)
{
    const auto inset = to_pixels(8, dpi) * 2;
    const auto line = core::palette_hit_line(row, dpi);
    const auto place = core::palette_hit_place(row, dpi);
    expect(line.left == row.left + inset && line.right == row.right - inset &&
               line.top == row.top + to_pixels(3, dpi) &&
               core::height_of(line) == to_pixels(19, dpi),
           "the hit's text line sits 3 DIP below the row top and is 19 DIP high");
    expect(place.left == line.left && place.right == line.right && place.top == line.bottom &&
               core::height_of(place) == to_pixels(15, dpi) && place.bottom <= row.bottom,
           "the hit's place line follows the text line inside the 40 DIP row");
    const core::LayoutRect low{row.left, row.top, row.right, row.top + to_pixels(10, dpi)};
    expect(core::palette_hit_line(low, dpi).bottom == low.bottom &&
               core::height_of(core::palette_hit_place(low, dpi)) == 0,
           "a low row cuts both lines at its bottom");
}

// 全文検索の面の入力欄の右の進み具合の置き場（V-1773 の L-1）。右寄せで、検索語の右端から 24 DIP を
// 空けて入らなければ幅 0。
void verify_palette_progress_place(std::uint32_t dpi)
{
    const auto layout = core::palette_layout(1600, 1200, dpi, {13, core::FinderPreview::off});
    const auto &input = layout.input;
    const auto width = to_pixels(160, dpi);
    const auto room = core::width_of(input) - width - to_pixels(24, dpi);
    const auto fits = core::palette_progress_place(layout, dpi, width, room);
    expect(fits.right == input.right && width_of(fits) == width && fits.top == input.top,
           "the progress sits at the right end of the input");
    expect(width_of(core::palette_progress_place(layout, dpi, width, room + 1)) == 0 &&
               width_of(core::palette_progress_place(layout, dpi, 0, 0)) == 0,
           "a query running into the progress or an empty text leaves it out");
}

void verify_palette_notes_geometry()
{
    verify_palette_hint_starts();
    for (const auto dpi : {96U, 120U})
    {
        const auto inset = to_pixels(8, dpi) * 2;
        const auto layout = core::palette_layout(1600, 1200, dpi, {13, core::FinderPreview::off});
        const auto row = core::palette_row(layout, 0);
        const core::LayoutRect inside{row.left + inset, row.top, row.right - inset, row.bottom};
        const auto note = core::palette_row_note(row, dpi);
        const auto label = core::palette_row_label(row, dpi, true);
        expect(note.right == inside.right && width_of(note) == to_pixels(112, dpi) &&
                   note.top == row.top && note.bottom == row.bottom,
               "the note sits at the right end of the row inside");
        expect(label.left == inside.left && note.left - label.right == to_pixels(12, dpi),
               "the name ends 12 DIP before the note without overlapping");
        expect(core::palette_row_label(row, dpi, false) == inside,
               "an unmarked row keeps the whole inside for the name");
        verify_palette_hint_place(dpi);
        const core::LayoutRect least{0, 0, to_pixels(244, dpi) + inset * 2, row.bottom - row.top};
        expect(width_of(core::palette_row_note(least, dpi)) == to_pixels(112, dpi),
               "the note stays while the name keeps its minimum");
        const core::LayoutRect narrow{0, 0, to_pixels(240, dpi) + inset * 2, row.bottom - row.top};
        const core::LayoutRect narrow_inside{inset, 0, to_pixels(240, dpi) + inset,
                                             row.bottom - row.top};
        expect(width_of(core::palette_row_note(narrow, dpi)) == 0 &&
                   core::palette_row_label(narrow, dpi, true) == narrow_inside,
               "a narrow row drops the note and keeps the name as before");
        verify_palette_key_note(row, dpi);
        verify_palette_hit_rows(row, dpi);
        verify_palette_progress_place(dpi);
    }
}

// 案内は入力が空のときだけ出す（ADR 0060 の決定 9）。判断は application に置く。
void verify_palette_hint_view()
{
    Editing editor;
    auto &controller = editor.controller();
    const auto hint_of = [](const app::EditorFrame &frame)
    { return frame.command_palette.value_or(app::CommandPaletteView{}).hint; };
    auto frame = controller.apply_frame(app::OpenCommandPalette{});
    const auto opened = hint_of(frame);
    expect(opened.has_value() &&
               opened.value().text() ==
                   core::palette_mark_hint(nenenib::core::DisplayLanguage::japanese, false).text(),
           "Ctrl+P opens with the mark hint");
    frame = controller.apply_frame(app::CommandText{"a"});
    expect(frame.command_palette.has_value() && !hint_of(frame).has_value(),
           "one typed character hides the hint");
    frame = controller.apply_frame(app::EditCommand{core::CommandEdit::backspace});
    expect(hint_of(frame).has_value(), "an emptied input shows the hint again");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    frame = controller.apply_frame(app::OpenTabList{});
    expect(frame.command_palette.has_value() && !hint_of(frame).has_value(),
           "the tab list behind the hash mark has no hint");
}

// ---------------------------------------------------------------- 履歴（#259・ADR 0060 の決定
// 7・8）

[[nodiscard]] app::FileHistory history_of(const std::vector<std::string_view> &texts)
{
    app::FileHistory history;
    for (const std::string_view text : texts)
    {
        history.files.push_back(core::FilePath::parse(text).value());
    }
    return history;
}

[[nodiscard]] std::string history_text(const HistoryReading &reading)
{
    std::string text;
    for (const core::FilePath &path : reading.value_or(app::FileHistory{}).files)
    {
        text += std::string(path.text()) + "|";
    }
    return text;
}

[[nodiscard]] app::CommandPaletteView palette_of(const app::EditorFrame &frame)
{
    return frame.command_palette.value_or(app::CommandPaletteView{});
}

[[nodiscard]] std::string notice_of(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string("none");
}

// 開いている C:\work\a.txt（履歴の中では大文字の綴り）と、履歴の x y。
void open_history_editor(Editing &editor)
{
    editor.files().hold_at("C:\\work\\a.txt", Bytes{"a"});
    editor.files().treat_as_same("C:\\Work\\A.TXT", "C:\\work\\a.txt");
    editor.history().serve(history_of({"C:\\docs\\x.txt", "C:\\Work\\A.TXT", "C:\\docs\\y.txt"}));
    applied(editor.controller(),
            app::OpenDocument{core::FilePath::parse("C:\\work\\a.txt").value()});
}

// Ctrl+P はタブの後ろに履歴を新しい順に出し、開いているファイルは重ねない。`@` は履歴だけ、`#` は
// タブだけ。履歴を読むのは開くときの 1 回（決定 6・8）。
void verify_palette_history_rows()
{
    Editing editor;
    open_history_editor(editor);
    auto &controller = editor.controller();
    auto frame = controller.apply_frame(app::OpenCommandPalette{});
    const auto opened = palette_of(frame);
    expect(whole_commands_of(opened) ==
               std::vector<std::string>{"C:\\work\\a.txt", "C:\\docs\\x.txt", "C:\\docs\\y.txt"},
           "Ctrl+P lists the tabs and then the history, newest first, without the open file");
    const auto &row = opened.rows.at(1);
    expect(row.label.text() == "x.txt" && row.kind == core::CommandChoiceKind::open &&
               row.detail.has_value() && row.detail.value().text() == "C:\\docs" &&
               row.origin == std::optional{core::PaletteOrigin::history},
           "a history row has the file name, its folder, the open kind and the history origin");
    expect(editor.history().reads() == 1 && editor.history().writes() == 0,
           "opening the palette reads the history once and writes nothing");
    frame = controller.apply_frame(app::CommandText{"@"});
    expect(whole_commands_of(palette_of(frame)) ==
               std::vector<std::string>{"C:\\docs\\x.txt", "C:\\docs\\y.txt"},
           "the at mark lists only the history");
    frame = controller.apply_frame(app::CommandText{"y"});
    expect(whole_commands_of(palette_of(frame)) == std::vector<std::string>{"C:\\docs\\y.txt"},
           "a query behind the at mark filters the history");
    static_cast<void>(controller.apply_frame(app::EditCommand{core::CommandEdit::backspace}));
    static_cast<void>(controller.apply_frame(app::EditCommand{core::CommandEdit::backspace}));
    frame = controller.apply_frame(app::CommandText{"#"});
    expect(whole_commands_of(palette_of(frame)) == std::vector<std::string>{"C:\\work\\a.txt"},
           "the hash mark lists only the tabs");
    expect(editor.history().reads() == 1, "typing in the palette never reads the history again");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    editor.history().serve(HistoryReading{std::unexpected(app::FileHistoryFailure::malformed)});
    frame = controller.apply_frame(app::OpenCommandPalette{});
    expect(whole_commands_of(palette_of(frame)) == std::vector<std::string>{"C:\\work\\a.txt"} &&
               notice_of(frame) == "none",
           "an unreadable history opens the palette with the tabs only and no notice");
}

// 履歴の行を選ぶと開く道を通って開き、失敗は 1 行の知らせ。無いファイルだけ履歴から外す（決定 7）。
void verify_palette_history_open()
{
    Editing editor;
    auto &controller = editor.controller();
    editor.files().hold_at("C:\\docs\\x.txt", Bytes{"x"});
    editor.files().hold_at("C:\\docs\\big.txt",
                           Bytes{std::unexpected(app::FileFailure::too_large)});
    static_cast<void>(controller.apply_frame(InsertText{"one"}));
    editor.history().serve(history_of({"C:\\docs\\x.txt"}));
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{"@"}));
    auto frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.tabs.size() == 2 && frame.active_tab == 1 && !frame.command_palette.has_value() &&
               frame.lines.front().text == "x" && editor.history().writes() == 0,
           "a history row opens in a new tab, closes the palette and records nothing");
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.tabs.size() == 2 && frame.active_tab == 0, "a tab row still switches tabs");
    editor.history().serve(history_of({"C:\\docs\\gone.txt", "C:\\docs\\big.txt"}));
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{"@gone"}));
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.tabs.size() == 2 && frame.active_tab == 0 && !frame.command_palette.has_value() &&
               notice_of(frame) == "開けませんでした: gone.txt" &&
               !frame.document.last_failure.has_value(),
           "a missing file keeps the tabs and shows one notice line without the dialog");
    expect(editor.history().writes() == 1 &&
               history_text(editor.history().read()) == "C:\\docs\\big.txt|",
           "a missing file leaves the history in one write");
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{"@big"}));
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(frame.tabs.size() == 2 && notice_of(frame) == "開けませんでした: big.txt" &&
               !frame.document.last_failure.has_value() && editor.history().writes() == 1 &&
               history_text(editor.history().read()) == "C:\\docs\\big.txt|",
           "a file too large to open is only noticed and stays in the history");
}

// 面を開いた editor（本文は "body"・履歴は メモ.txt と notes.md・vim なら Vim の NORMAL から）。
void open_palette_over_body(Editing &editor, bool vim)
{
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(InsertText{"body"}));
    editor.history().serve(history_of({"C:\\docs\\メモ.txt", "C:\\docs\\notes.md"}));
    static_cast<void>(
        controller.apply_frame(SelectEditMode{vim ? EditMode::vim : EditMode::ordinary}));
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
}

// 面が開いている間の変換は面の入力欄のもの。確定は打った文字と同じ道で入り、本文にも engine
// にも行かない（ADR 0061 の決定 3・4）。
void verify_palette_commit(bool vim)
{
    Editing editor;
    open_palette_over_body(editor, vim);
    auto &controller = editor.controller();
    const auto mode = controller.frame().vim_mode;
    static_cast<void>(controller.apply_frame(app::EditCommand{core::CommandEdit::complete_next}));
    auto frame = controller.apply_frame(ComposeText{composed_of("めも", {}, 6)});
    expect(frame.command_composition.has_value() && !frame.composition.has_value() &&
               app::composing(frame),
           "a composition in the palette is shown on the input line only");
    expect(frame.command_composition.value_or(app::CompositionView{}).utf8 == "めも" &&
               frame.command_line.value_or(core::InputLineView{}).text.empty() &&
               palette_of(frame).total == 3 && palette_of(frame).rows.size() == 3 &&
               frame.lines.front().text == "body",
           "the composition neither filters the list nor touches the body");
    frame = controller.apply_frame(CommitText{"メモ"});
    expect(!app::composing(frame) &&
               frame.command_line.value_or(core::InputLineView{}).text == "メモ",
           "the commit goes into the palette query");
    expect(whole_commands_of(palette_of(frame)) == std::vector<std::string>{"C:\\docs\\メモ.txt"} &&
               palette_of(frame).selected == 0,
           "the commit filters the list and the selection returns to the top");
    expect(frame.lines.front().text == "body" && frame.command_palette.has_value() &&
               frame.vim_mode == mode,
           "the body and the Vim engine never see the commit and the palette stays open");
}

// 面を閉じる道（取消・確定）は残っている変換を消す（ADR 0061 の決定 3）。
void verify_palette_closing_composition(bool vim)
{
    Editing editor;
    open_palette_over_body(editor, vim);
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(ComposeText{composed_of("あ", {}, 3)}));
    auto frame = controller.apply_frame(app::CancelCommand{});
    expect(!frame.command_palette.has_value() && !app::composing(frame),
           "closing the palette drops its composition");
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(ComposeText{composed_of("あ", {}, 3)}));
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(!frame.command_palette.has_value() && !app::composing(frame),
           "submitting the palette drops its composition");
}

// 確定は undo の単位を作らない。上限を越える確定は入らず知らせが出る（ADR 0061 の決定 3）。
void verify_palette_commit_limits()
{
    Editing editor;
    open_palette_over_body(editor, false);
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(CommitText{"メモ"}));
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    auto frame = controller.apply_frame(HistoryAction{HistoryDirection::undo});
    expect(frame.lines.front().text.empty(), "undo still only sees the typed body");
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(
        controller.apply_frame(app::CommandText{std::string(core::input_line_limit - 6, 'a')}));
    frame = controller.apply_frame(CommitText{"日本語"});
    expect(frame.command_line.value_or(core::InputLineView{}).text ==
                   std::string(core::input_line_limit - 6, 'a') + "日本語" &&
               frame.command_message.has_value() && !app::composing(frame),
           "a commit past the input limit overflows the input with a notice (#1568)");
}

// Ex の行と検索の行も面と同じく変換を入力行に載せ、確定は打った文字と同じ道で入力行に入る。
// 閉じるときに残っている変換は消える（ADR 0061 の決定 3・4 の #635 の追記・施主決定 D57）。
void verify_input_lines_take_composition()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    for (const auto entry : {U':', U'/'})
    {
        static_cast<void>(controller.apply_frame(VimKeyPress{core::VimCharacter{entry}}));
        static_cast<void>(controller.apply_frame(app::CommandText{"a"}));
        auto frame = controller.apply_frame(ComposeText{composed_of("あ", {}, 3)});
        expect(frame.command_composition.has_value() && !frame.composition.has_value() &&
                   frame.command_line.value_or(core::InputLineView{}).text == "a",
               "the Ex and search lines carry the composition outside the typed text");
        frame = controller.apply_frame(CommitText{"界"});
        expect(frame.command_line.value_or(core::InputLineView{}).text == "a界" &&
                   !app::composing(frame) && frame.lines.front().text.empty(),
               "the commit goes into the input line like typed text");
        static_cast<void>(controller.apply_frame(ComposeText{composed_of("か", {}, 3)}));
        frame = controller.apply_frame(app::CancelCommand{});
        expect(!frame.command_line.has_value() && !app::composing(frame),
               "closing the input line drops its composition");
    }
}

// Ex の行でも上限（core::input_line_limit）を越える確定は行をあふれさせ、面と同じ知らせが 1 行
// 出る（ADR 0061 の決定 3・#635 の追記・入力の上限は inserted_command の 1 本を共用・#1568）。
void verify_ex_commit_limit()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    static_cast<void>(controller.apply_frame(VimKeyPress{core::VimCharacter{U':'}}));
    static_cast<void>(
        controller.apply_frame(app::CommandText{std::string(core::input_line_limit - 6, 'a')}));
    const auto frame = controller.apply_frame(CommitText{"日本語"});
    expect(frame.command_line.value_or(core::InputLineView{}).text ==
                   std::string(core::input_line_limit - 6, 'a') + "日本語" &&
               frame.command_message.has_value() && !app::composing(frame) &&
               frame.lines.front().text.empty(),
           "an Ex commit past the input limit overflows the line with a notice");
}

// 記号の案内は変換を始めたら消え、取り消して空に戻ればまた出る。確定して文字が入れば出ない
// （ADR 0060 の決定 9・#264 の差し戻し 1）。
void verify_palette_hint_composing()
{
    Editing editor;
    open_palette_over_body(editor, false);
    auto &controller = editor.controller();
    auto frame = controller.frame();
    expect(palette_of(frame).hint.has_value(), "an opened palette shows the mark hint");
    frame = controller.apply_frame(ComposeText{composed_of("あ", {}, 3)});
    expect(frame.command_composition.has_value() && !palette_of(frame).hint.has_value(),
           "a composition in the palette hides the mark hint");
    frame = controller.apply_frame(CancelComposition{});
    expect(!app::composing(frame) && palette_of(frame).hint.has_value(),
           "a cancelled composition shows the hint again");
    static_cast<void>(controller.apply_frame(ComposeText{composed_of("あ", {}, 3)}));
    frame = controller.apply_frame(CommitText{"メモ"});
    expect(frame.command_line.value_or(core::InputLineView{}).text == "メモ" &&
               !palette_of(frame).hint.has_value(),
           "a committed query keeps the hint hidden");
}

void verify_palette_composition()
{
    for (const auto vim : {false, true})
    {
        verify_palette_commit(vim);
        verify_palette_closing_composition(vim);
    }
    verify_palette_hint_composing();
    verify_palette_commit_limits();
    verify_input_lines_take_composition();
    verify_ex_commit_limit();
}

void verify_tab_folders()
{
    const auto folder = core::tab_folder_for(core::FilePath::parse("C:\\work\\note.txt").value());
    expect(folder.has_value() && folder.value().text() == "C:\\work",
           "the folder is the path without its last name");
    const auto root = core::tab_folder_for(core::FilePath::parse("C:\\note.txt").value());
    expect(root.has_value() && root.value().text() == "C:", "a root file keeps its drive");
    expect(!core::tab_folder_for(std::nullopt).has_value() &&
               !core::tab_folder_for(core::FilePath::parse("note.txt").value()).has_value(),
           "an untitled tab and a bare name have no folder");
}

[[nodiscard]] core::CommandChoice origin_choice(std::string_view title, std::size_t number,
                                                core::PaletteOrigin origin)
{
    return core::CommandChoice{fixed_text(title),
                               "tabnext " + std::to_string(number),
                               core::CommandChoiceKind::execute,
                               std::nullopt,
                               origin,
                               std::nullopt,
                               {}};
}

[[nodiscard]] core::CommandChoice folder_choice(std::string_view title, std::size_t number)
{
    return origin_choice(title, number, core::PaletteOrigin::folder);
}

// 記号 `/` は同じフォルダの候補だけ、記号なしは印のある候補の全部（ADR 0062 の決定 11）。
void verify_palette_folder_scope()
{
    using core::PaletteOrigin;
    using core::PaletteScope;
    const std::vector<core::CommandChoice> entries{
        origin_choice("a.txt", 1, PaletteOrigin::tab),
        origin_choice("b.txt", 2, PaletteOrigin::history), folder_choice("c.txt", 3),
        folder_choice("d.txt", 4), origin_choice("e.txt", 5, PaletteOrigin::history)};
    expect(commands_of(listed_choices_of(entries, PaletteScope::files, "")) ==
               std::vector<std::string>{"tabnext 1", "tabnext 2", "tabnext 3", "tabnext 4",
                                        "tabnext 5"},
           "no mark lists the tabs, the history and the same folder");
    expect(commands_of(listed_choices_of(entries, PaletteScope::tabs, "")) ==
                   std::vector<std::string>{"tabnext 1"} &&
               commands_of(listed_choices_of(entries, PaletteScope::history, "")) ==
                   std::vector<std::string>{"tabnext 2", "tabnext 5"} &&
               commands_of(listed_choices_of(entries, PaletteScope::folder, "")) ==
                   std::vector<std::string>{"tabnext 3", "tabnext 4"},
           "each mark lists only its own source");
    expect(listed_choices_of(entries, PaletteScope::commands, "").empty(),
           "the commands do not come from the entries");
    const auto palette = core::CommandPalette::opened(entries, "/", core::EditMode::ordinary);
    expect(palette.scope() == PaletteScope::folder &&
               commands_of(rows_of(palette)) == std::vector<std::string>{"tabnext 3", "tabnext 4"},
           "the slash alone lists the same folder in list order");
    expect(commands_of(rows_of(palette.inserted("d").value())) ==
               std::vector<std::string>{"tabnext 4"},
           "the slash query searches only the same folder");
}

[[nodiscard]] std::string upper_ascii(std::string_view text)
{
    std::string upper(text);
    for (char &letter : upper)
    {
        if (letter >= 'a' && letter <= 'z')
        {
            letter = static_cast<char>(letter - ('a' - 'A'));
        }
    }
    return upper;
}

[[nodiscard]] bool lower_ascii_word(std::string_view text)
{
    return !text.empty() &&
           std::ranges::all_of(
               text, [](char letter)
               { return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9'); });
}

// 表の全部の拡張子は、小文字・大文字・混ぜた形のどれでも出さない。表は小文字の ASCII で重複が無い
// （ADR 0062 の決定 12）。
void verify_unlisted_table()
{
    bool hidden = true;
    bool lowered = true;
    bool unique = true;
    for (std::size_t index = 0; index < core::unlisted_extensions.size(); ++index)
    {
        const std::string_view extension = core::unlisted_extensions.at(index);
        const std::string lower(extension);
        const std::string mixed = upper_ascii(lower.substr(0, 1)) + lower.substr(1);
        hidden = hidden && !core::folder_lists("note." + lower) &&
                 !core::folder_lists("NOTE." + upper_ascii(lower)) &&
                 !core::folder_lists("Note." + mixed);
        lowered = lowered && lower_ascii_word(extension);
        for (std::size_t other = index + 1; other < core::unlisted_extensions.size(); ++other)
        {
            unique = unique && core::unlisted_extensions.at(other) != extension;
        }
    }
    expect(hidden, "every extension in the table is hidden in any case");
    expect(lowered, "the table is written in lower-case ASCII");
    expect(unique, "no extension is written twice");
    expect(core::unlisted_extensions.size() == 70, "the table has the 70 extensions of ADR 0062");
}

// 表に無い拡張子・拡張子の無い名前・`.` で終わる名前は出す。引くのは最後の `.` の後ろ（D33）。
// `.` が先頭の 1 つだけの名前は拡張子なしとして出す（`.png` `.a` も）。後ろにもう 1 つあれば引く。
void verify_unlisted_names()
{
    for (const std::string_view name :
         {"note.txt", "note.md", "Makefile", "note.", ".gitignore", "archive.gz.txt", "note.pngx",
          "png", "メモ.txt", "settings.json", "a.b.c.log", ".png", ".a", ".PNG"})
    {
        expect(core::folder_lists(name), "a name outside the table is listed");
    }
    for (const std::string_view name :
         {"a.tar.gz", "メモ.png", "写真.JPG", "setup.Exe", ".config.png", "..png"})
    {
        expect(!core::folder_lists(name), "the last extension decides a hidden name");
    }
}

[[nodiscard]] std::optional<std::string> folder_text(std::string_view path)
{
    const auto folder = core::folder_of(core::FilePath::parse(path).value());
    if (!folder.has_value())
    {
        return std::nullopt;
    }
    return std::string(folder.value().text());
}

// 列挙に渡すフォルダ（ADR 0062 の決定 13）。最後の区切りの前まで、ルート直下は区切りを残す。
void verify_folder_of()
{
    expect(folder_text("C:\\work\\note.txt") == "C:\\work", "the folder drops the last name");
    expect(folder_text("C:\\note.txt") == "C:\\" && folder_text("C:/note.txt") == "C:/",
           "a root file keeps the separator after the drive");
    expect(folder_text("C:/work/note.txt") == "C:/work", "a slash is a separator too");
    expect(folder_text("\\\\server\\share\\note.txt") == "\\\\server\\share",
           "a UNC file keeps the server and the share");
    expect(folder_text("\\note.txt") == "\\", "a rooted name keeps its separator");
    expect(folder_text("D:\\メモ\\a.txt") == "D:\\メモ",
           "a Japanese folder is cut on the separator");
    expect(folder_text("C:\\work\\") == "C:\\work" && folder_text("C:\\") == "C:\\",
           "a path ending in a separator gives the part before it, the root stays");
    expect(!folder_text("note.txt").has_value() && !folder_text("C:note.txt").has_value(),
           "a path without a separator has no folder");
}

// 入力が空のとき、足した候補は後ろに付き、選択の番号は同じ（ADR 0062 の決定 16）。伸ばすと結果を
// 作り直し、足す分が空なら同じ面。伸ばした後の入力は足した候補も絞り込む。
void verify_palette_extended_tail()
{
    const std::vector<core::CommandChoice> tabs{tab_choice("a.txt", 1), tab_choice("b.txt", 2),
                                                tab_choice("c.txt", 3)};
    const auto palette =
        core::CommandPalette::opened(tabs, "", core::EditMode::ordinary).selected_at(2);
    const auto grown = palette.extended({folder_choice("d.txt", 4), folder_choice("e.txt", 5)});
    expect(commands_of(rows_of(grown)) == std::vector<std::string>{"tabnext 1", "tabnext 2",
                                                                   "tabnext 3", "tabnext 4",
                                                                   "tabnext 5"} &&
               grown.selected() == 2 && grown.input().text().empty(),
           "with no input the added choices follow and the selection stays");
    expect(commands_of(rows_of(palette)) ==
               std::vector<std::string>{"tabnext 1", "tabnext 2", "tabnext 3"},
           "the palette before growing keeps its choices");
    expect(!grown.shares_result_with(palette) && palette.extended({}).shares_result_with(palette),
           "growing rebuilds the result and adding nothing keeps it");
    const auto twice = grown.extended({folder_choice("f.txt", 6)});
    const auto last = twice.choice_at(5);
    expect(twice.count() == 6 && twice.selected() == 2 && last.has_value() &&
               last.value().command == "tabnext 6",
           "growing twice appends again and keeps the selection");
    expect(commands_of(rows_of(grown.inserted("e").value())) ==
                   std::vector<std::string>{"tabnext 5"} &&
               commands_of(rows_of(grown.inserted("/").value())) ==
                   std::vector<std::string>{"tabnext 4", "tabnext 5"},
           "the input filters the added choices after growing");
}

[[nodiscard]] bool selects_command(const core::CommandPalette &palette, std::string_view command)
{
    const auto choice = palette.choice_at(palette.selected());
    return choice.has_value() && choice.value().command == command;
}

// 足した候補が点の順で前に入ると選択の番号は増え、指す候補は同じ（ADR 0062 の決定 16）。
void verify_palette_extended_keeps_choice()
{
    const std::vector<core::CommandChoice> tabs{tab_choice("a-note.txt", 1),
                                                tab_choice("bb-note.txt", 2)};
    const auto palette =
        core::CommandPalette::opened(tabs, "note", core::EditMode::ordinary).selected_at(1);
    expect(palette.selected() == 1 && selects_command(palette, "tabnext 2"),
           "the second hit is selected before growing");
    const auto grown =
        palette.extended({folder_choice("note.txt", 3), folder_choice("zzzz-note.txt", 4),
                          folder_choice("memo.txt", 5)});
    expect(commands_of(rows_of(grown)) ==
                   std::vector<std::string>{"tabnext 3", "tabnext 1", "tabnext 2", "tabnext 4"} &&
               grown.selected() == 2 && selects_command(grown, "tabnext 2"),
           "a better added hit moves the selected index but not the selected choice");
    const auto twice = grown.extended({folder_choice("note.md", 6)});
    expect(commands_of(rows_of(twice)) == std::vector<std::string>{"tabnext 6", "tabnext 3",
                                                                   "tabnext 1", "tabnext 2",
                                                                   "tabnext 4"} &&
               twice.selected() == 3 && selects_command(twice, "tabnext 2"),
           "growing twice still keeps the selected choice");
    expect(twice.edited(core::CommandEdit::complete_next).selected() == 4,
           "moving walks the grown result");
    expect(grown.inserted("t").value().selected() == 0,
           "changing the input still selects the first row");
}

// 伸ばす前に当たりが無ければ先頭。設定のコマンドは件数も選択も変わらない（ADR 0062 の決定 16）。
void verify_palette_extended_edges()
{
    const auto none =
        core::CommandPalette::opened({tab_choice("a.txt", 1)}, "qz", core::EditMode::ordinary);
    const auto miss = none.extended({folder_choice("b.txt", 2)});
    expect(none.count() == 0 && miss.count() == 0 && miss.selected() == 0,
           "added choices that miss the query leave the result empty");
    const auto hit = miss.extended(
        {folder_choice("x.txt", 3), folder_choice("qz.txt", 4), folder_choice("qqz.txt", 5)});
    expect(commands_of(rows_of(hit)) == std::vector<std::string>{"tabnext 4", "tabnext 5"} &&
               hit.selected() == 0,
           "the first hits after none select the first row");
    const auto folder =
        core::CommandPalette::opened({tab_choice("a.txt", 1)}, "/", core::EditMode::ordinary)
            .extended({folder_choice("b.txt", 2), folder_choice("c.txt", 3)});
    expect(commands_of(rows_of(folder)) == std::vector<std::string>{"tabnext 2", "tabnext 3"} &&
               folder.selected() == 0,
           "the slash palette fills from its first row");
    const auto commands =
        core::CommandPalette::opened({}, ":", core::EditMode::ordinary).selected_at(2);
    const auto grown = commands.extended({folder_choice("a.txt", 1)});
    expect(grown.count() == commands.count() && grown.selected() == 2 &&
               commands_of(rows_of(grown)) == commands_of(rows_of(commands)),
           "the command rows and their selection do not change");
    expect(commands_of(rows_of(grown.edited(core::CommandEdit::backspace))) ==
               std::vector<std::string>{"tabnext 1"},
           "the added choice is listed once the colon is erased");
}

// 窓の規則（ADR 0150 の決定 1）。見えている行数 1〜上限・件数 1〜20・先頭・選択のすべての組で、
// 選択は窓 [先頭, 先頭 + 行数) に入り、窓は件数の末尾を越えず、選択が窓の中なら先頭は動かない。
// 「新しいファイル」の行（#2538・ADR 0064 の 2026-12-29 の追補）。記号なしの検索にだけ、場所だけに
// 当たった候補とフォルダのブックマークよりも後ろに出る。
void verify_palette_new_file_row()
{
    auto located = tab_choice("other.md", 1);
    located.detail = fixed_text("C:\\new.txt");
    const std::vector<core::CommandChoice> entries{
        origin_choice("new.txt", 9, core::PaletteOrigin::new_file),
        origin_choice("new.txt", 3, core::PaletteOrigin::folder_bookmark), located,
        origin_choice("a-new.txt", 2, core::PaletteOrigin::history)};
    const auto opened = core::CommandPalette::opened(entries, "new.txt", core::EditMode::ordinary);
    expect(commands_of(rows_of(opened)) ==
                   std::vector<std::string>{"tabnext 2", "tabnext 1", "tabnext 3", "tabnext 9"} &&
               opened.selected() == 0,
           "the new file row follows every other hit");
    for (const std::string_view mark : {"#new", "*new", "@new", "/new"})
    {
        const auto rows = commands_of(
            rows_of(core::CommandPalette::opened(entries, mark, core::EditMode::ordinary)));
        expect(std::ranges::find(rows, "tabnext 9") == rows.end(),
               "the new file row belongs to no marked source");
    }
}

// 裏で届いた候補: 「新しいファイル」の行だけだったなら、当たりが無かったときと同じく先頭を選ぶ
// （`:e read` の Enter が届いた README を選ぶ）。使う人が選んだ行なら選んだまま。
void verify_palette_new_file_gives_way()
{
    const auto alone = core::CommandPalette::opened({}, "read", core::EditMode::ordinary)
                           .extended({origin_choice("read", 9, core::PaletteOrigin::new_file)});
    expect(alone.count() == 1 && selects_command(alone, "tabnext 9"),
           "the new file row alone is selected");
    const auto arrived = alone.extended({folder_choice("readme.md", 1)});
    expect(arrived.count() == 2 && arrived.selected() == 0 && selects_command(arrived, "tabnext 1"),
           "a file that arrives later takes the selection from the lone new file row");
    const auto chosen = arrived.selected_at(1).extended({folder_choice("a-readme.md", 2)});
    expect(chosen.count() == 3 && chosen.selected() == 2 && selects_command(chosen, "tabnext 9"),
           "the new file row the user moved to stays selected");
}

[[nodiscard]] bool window_rule_holds_at(std::size_t first, std::size_t visible, std::size_t total)
{
    bool holds = true;
    const auto last_first = total > visible ? total - visible : 0;
    for (std::size_t selected = 0; holds && selected < total; ++selected)
    {
        const auto next = core::list_window_first(first, selected, visible, total);
        const bool inside = first <= last_first && first <= selected && selected < first + visible;
        holds = next <= selected && selected < next + visible && next <= last_first &&
                (!inside || next == first);
    }
    return holds;
}

[[nodiscard]] bool window_rule_holds(std::size_t visible, std::size_t total)
{
    bool holds = true;
    for (std::size_t first = 0; holds && first < total; ++first)
    {
        holds = window_rule_holds_at(first, visible, total);
    }
    return holds;
}

void verify_palette_window_covers_rows()
{
    bool holds = true;
    for (std::size_t visible = 1; visible <= core::palette_row_limit; ++visible)
    {
        for (std::size_t total = 1; total <= 20; ++total)
        {
            holds = holds && window_rule_holds(visible, total);
        }
    }
    expect(holds, "the selection stays inside the window and the window moves only at its edges");
    expect(core::list_window_first(0, 12, 8, 20) == 5 &&
               core::list_window_first(5, 3, 8, 20) == 3 &&
               core::list_window_first(15, 19, 8, 20) == 12 &&
               core::list_window_first(3, 4, 0, 20) == 4,
           "the window reveals the selection by the smallest move");
}

// 送りの表（ADR 0150 の決定 6）。`:` の候補（9 件より多い）・見えている行数 8。
void verify_palette_scrolling_wraps()
{
    using core::CommandEdit;
    auto palette = core::CommandPalette::opened({}, ":", core::EditMode::ordinary);
    const auto total = palette.count();
    expect(total > 9 && palette.first() == 0 && palette.visible() == core::palette_row_limit,
           "the palette opens at the top with eight visible rows");
    palette = palette.edited(CommandEdit::complete_previous);
    expect(palette.selected() == total - 1 && palette.first() == total - 8,
           "wrapping up puts the last choice on the bottom row");
    for (int step = 0; step < 3; ++step)
    {
        palette = palette.edited(CommandEdit::complete_previous);
    }
    expect(palette.selected() == total - 4 && palette.first() == total - 8,
           "moving up inside the window keeps the window still");
    palette = palette.edited(CommandEdit::list_first);
    expect(palette.selected() == 0 && palette.first() == 0, "Ctrl+Home goes to the first choice");
    for (int step = 0; step < 8; ++step)
    {
        palette = palette.edited(CommandEdit::complete_next);
    }
    expect(palette.selected() == 8 && palette.first() == 1,
           "crossing the bottom edge scrolls by one row");
    palette = palette.edited(CommandEdit::list_last).edited(CommandEdit::complete_next);
    expect(palette.selected() == 0 && palette.first() == 0,
           "wrapping down puts the first choice on the top row");
}

// 候補の無い面の送りは何も変えない。面の上下の履歴と Ctrl+W / Ctrl+U は選択も入力も変えない
// （ADR 0150 の決定 2・D82・#1550・#2013）。
void verify_palette_paging_still()
{
    using core::CommandEdit;
    const auto nothing = core::CommandPalette::opened({}, ":zzzzqqq", core::EditMode::ordinary);
    for (const auto edit : {CommandEdit::page_next, CommandEdit::page_previous,
                            CommandEdit::list_first, CommandEdit::list_last})
    {
        const auto paged = nothing.edited(edit);
        expect(nothing.count() == 0 && paged.count() == 0 && paged.selected() == 0 &&
                   paged.input().text() == ":zzzzqqq",
               "paging an empty list changes nothing");
    }
    const auto chosen =
        core::CommandPalette::opened({}, ":", core::EditMode::ordinary).selected_at(4);
    for (const auto edit : {CommandEdit::history_previous, CommandEdit::history_next,
                            CommandEdit::erase_word, CommandEdit::erase_to_start})
    {
        const auto kept = chosen.edited(edit);
        expect(kept.selected() == 4 && kept.input().text() == ":" &&
                   kept.shares_result_with(chosen),
               "history steps and Ctrl+W / Ctrl+U leave the list as it is");
    }
}

void verify_palette_paging()
{
    using core::CommandEdit;
    auto palette = core::CommandPalette::opened({}, ":", core::EditMode::ordinary);
    const auto total = palette.count();
    palette = palette.edited(CommandEdit::page_next);
    expect(palette.selected() == 8 && palette.first() == 1, "PgDn moves one window down");
    palette = palette.edited(CommandEdit::page_previous);
    expect(palette.selected() == 0 && palette.first() == 0, "PgUp moves one window up");
    expect(palette.edited(CommandEdit::page_previous).selected() == 0,
           "PgUp stops at the first choice");
    palette = palette.edited(CommandEdit::list_last);
    expect(palette.selected() == total - 1 && palette.first() == total - 8 &&
               palette.edited(CommandEdit::page_next).selected() == total - 1,
           "Ctrl+End goes to the last choice and PgDn stops there");
    palette = palette.with_visible(3);
    expect(palette.visible() == 3 && palette.first() == total - 3,
           "fewer visible rows keep the selection on the bottom row");
    palette = palette.with_visible(0);
    expect(palette.visible() == 1 && palette.first() == total - 1, "zero rows count as one");
    const auto typed = palette.inserted("tab").value();
    expect(typed.selected() == 0 && typed.first() == 0 && typed.visible() == 1,
           "typing filters again from the top and keeps the visible rows");
    verify_palette_paging_still();
}

void verify_palette_wheel()
{
    auto palette = core::CommandPalette::opened({}, ":", core::EditMode::ordinary);
    const auto total = palette.count();
    palette = palette.scrolled(2);
    expect(palette.first() == 2 && palette.selected() == 2,
           "the wheel scrolls the list and pulls a hidden selection to the top row");
    palette = palette.selected_at(5).scrolled(-1);
    expect(palette.first() == 1 && palette.selected() == 5,
           "a visible selection stays where it is");
    palette = palette.scrolled(1000);
    expect(palette.first() == total - 8 && palette.selected() == total - 8,
           "the wheel stops when the last choice reaches the bottom row");
    palette = palette.scrolled(-1000);
    expect(palette.first() == 0 && palette.selected() == 7,
           "the wheel stops at the top and pulls the selection to the bottom row");
    const auto empty = core::CommandPalette::opened({}, ":zzzz", core::EditMode::ordinary);
    expect(empty.scrolled(3).first() == 0 && empty.scrolled(3).selected() == 0,
           "an empty result does not scroll");
}

// frame に載るのは窓だけ。候補が上限を越えても rows は上限まで、rows の i 番目は結果の first + i
// 番目、選択と件数は結果の全体の数（ADR 0062 の決定 2）。
[[nodiscard]] bool window_follows_tabs(const app::CommandPaletteView &view, std::size_t selected)
{
    // 先頭から下へ動かすだけなので、窓は選択を最下段に置いて送られる（ADR 0150 の決定 1）。
    const auto first =
        selected < core::palette_row_limit ? 0 : selected + 1 - core::palette_row_limit;
    bool same = view.first == first && view.selected == selected && view.total == 12 &&
                view.rows.size() == std::min(core::palette_row_limit, view.total - first);
    for (std::size_t index = 0; same && index < view.rows.size(); ++index)
    {
        same = view.rows.at(index).command == "tabnext " + std::to_string(first + index + 1);
    }
    return same;
}

void verify_palette_view_window()
{
    Editing editor;
    auto &controller = editor.controller();
    for (std::size_t made = 1; made < 12; ++made)
    {
        applied(controller, app::NewTab{});
    }
    applied(controller, app::SwitchTab{0});
    bool follows =
        window_follows_tabs(palette_of(controller.apply_frame(app::OpenCommandPalette{})), 0);
    for (std::size_t selected = 1; selected < 12; ++selected)
    {
        const auto frame =
            controller.apply_frame(app::EditCommand{core::CommandEdit::complete_next});
        follows = follows && window_follows_tabs(palette_of(frame), selected);
    }
    expect(follows, "the frame carries at most eight rows of the result around the selection");
    expect(palette_of(controller.frame()).rows.size() == core::palette_row_limit &&
               palette_of(controller.frame()).first == 4,
           "the last selection keeps the eight rows before it");
    for (int step = 0; step < 3; ++step)
    {
        applied(controller, app::EditCommand{core::CommandEdit::complete_previous});
    }
    expect(palette_of(controller.frame()).first == 4 &&
               palette_of(controller.frame()).selected == 8,
           "moving up inside the window keeps the frame window still");
    const auto wheeled = palette_of(controller.apply_frame(app::ScrollPaletteList{-2}));
    expect(wheeled.first == 2 && wheeled.selected == 8 && wheeled.rows.size() == 8 &&
               wheeled.rows.front().command == "tabnext 3",
           "the wheel scrolls the frame window without moving the selection");
    const auto previous = palette_of(controller.apply_frame(app::OpenCommandPalette{}));
    expect(previous.selected == 7 && previous.first == 2,
           "Ctrl+P in the open palette moves to the previous row (ADR 0150 decision 2)");
}

// 面の見えている行数は窓の寸法から application が決める（ADR 0150 の決定 1）。
void verify_palette_visible_rows()
{
    Editing editor;
    auto &controller = editor.controller();
    for (std::size_t made = 1; made < 12; ++made)
    {
        applied(controller, app::NewTab{});
    }
    applied(controller, app::SwitchTab{0});
    applied(controller, app::OpenCommandPalette{});
    applied(controller, app::EditCommand{core::CommandEdit::list_last});
    const auto rows = core::palette_window_rows(800, 400, 96, core::FinderPreview::off);
    const auto low = palette_of(controller.apply_frame(
        app::VisibleLines{3, core::TextViewGeometry{600, 20, 96, 0}, 800, 400}));
    expect(rows < core::palette_row_limit && low.rows.size() == rows && low.first == 12 - rows &&
               low.selected == 11,
           "a low window carries fewer rows and keeps the selection visible");
    const auto paged =
        palette_of(controller.apply_frame(app::EditCommand{core::CommandEdit::page_previous}));
    expect(paged.selected == 11 - rows && paged.first == 11 - rows,
           "PgUp moves by the visible rows of the window");
}
} // namespace

// ---------------------------------------------------------------- 操作の一覧（#303・ADR 0078 の
// 決定 6・8・9・11）

namespace
{
[[nodiscard]] std::optional<core::EditorOperation> operation_row(const app::EditorFrame &frame,
                                                                 std::size_t index)
{
    const auto view = frame.command_palette.value_or(app::CommandPaletteView{});
    if (index >= view.rows.size())
    {
        return std::nullopt;
    }
    return view.rows.at(index).operation;
}

// OpenOperationList は入力 `?` の面を開き、Ctrl+Tab の歩きを確定し、1 行の知らせを消す。入力行や
// ほかの面が開いていても `?` の面に置き換える。
void verify_operation_list_opens()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(app::VisibleLines{10}));
    static_cast<void>(controller.apply_frame(InsertText{"one"}));
    static_cast<void>(controller.apply_frame(app::NewTab{}));
    static_cast<void>(controller.apply_frame(app::ToggleBookmark{}));
    expect(controller.frame().command_message.has_value(), "an untitled bookmark leaves a message");
    auto frame = controller.apply_frame(app::OpenOperationList{});
    expect(frame.command_line.value_or(core::InputLineView{}).text == "?" &&
               frame.command_palette.value_or(app::CommandPaletteView{}).selected == 0 &&
               frame.command_palette.value_or(app::CommandPaletteView{}).total == 91 &&
               operation_row(frame, 0) == core::EditorOperation::open_file,
           "the operation list opens behind the question mark on the first row");
    expect(!frame.command_message.has_value(), "the operation list clears the one-line message");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    static_cast<void>(controller.apply_frame(app::WalkRecentTab{core::TabStep::next}));
    expect(controller.tab_walking(), "Ctrl+Tab walks");
    frame = controller.apply_frame(app::OpenOperationList{});
    expect(!controller.tab_walking() && frame.command_palette.has_value(),
           "the operation list settles the walk");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    static_cast<void>(controller.apply_frame(app::OpenTabList{}));
    frame = controller.apply_frame(app::OpenOperationList{});
    expect(frame.command_line.value_or(core::InputLineView{}).text == "?" &&
               operation_row(frame, 0).has_value(),
           "the operation list replaces an open tab list");
    frame = controller.apply_frame(app::OpenOperationList{});
    expect(frame.command_line.value_or(core::InputLineView{}).text == "?",
           "the operation list stays open when asked again");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::vim}));
    static_cast<void>(controller.apply_frame(VimKeyPress{VimCharacter{U':'}}));
    frame = controller.apply_frame(app::OpenOperationList{});
    // Vim の一覧は Ctrl+Z / Ctrl+Shift+Z の undo と redo の 2 行が増えた（#2188・行の中身は
    // OperationsTests が見る。rows は見えている窓だけ）。
    const auto vim_list = frame.command_palette.value_or(app::CommandPaletteView{});
    expect(frame.command_line.value_or(core::InputLineView{}).text == "?" && vim_list.total == 87,
           "the Ex line gives way to the vim operation list with undo and redo (#2188)");
}

// 一覧で選ぶと面が閉じて、頼まれた操作が 1 意図だけ立つ（Enter でもクリックでも）。
void verify_operation_request()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(app::VisibleLines{10}));
    static_cast<void>(controller.apply_frame(app::OpenOperationList{}));
    auto frame = controller.apply_frame(app::CommandText{"ほぞん"});
    // 読みの「ほぞん」は すべてほぞん（#2202）にも当たり、短い読みが先に来る。
    expect(operation_row(frame, 0) == core::EditorOperation::save &&
               operation_row(frame, 1) == core::EditorOperation::save_all &&
               operation_row(frame, 2) == core::EditorOperation::save_as,
           "the reading narrows the list to save, save all and save as");
    expect(!frame.operation_request.has_value(), "typing requests nothing");
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(!frame.command_palette.has_value() && !frame.command_line.has_value() &&
               frame.operation_request == core::EditorOperation::save,
           "Enter closes the list and requests the operation");
    frame = controller.apply_frame(app::VisibleLines{10});
    expect(!frame.operation_request.has_value(),
           "the next intent clears the request like the close request");
    static_cast<void>(controller.apply_frame(app::OpenOperationList{}));
    frame = controller.apply_frame(app::ActivateCommandChoice{2});
    expect(!frame.command_palette.has_value() &&
               frame.operation_request == core::EditorOperation::save_as,
           "a click on a row requests that operation");
    frame = controller.apply_frame(InsertText{"x"});
    expect(!frame.operation_request.has_value() && frame.lines.front().text == "x",
           "the request lasts one intent and the controller runs nothing");
}
// #597・D58: `:set guifont=` の補完は字体の一覧を名前順で出し、全件の一覧には出さない。
void verify_font_family_choices()
{
    const auto fonts =
        core::FontFamilies::from({"Consolas", "Arial", "Consolas", "", std::string{"Bad"}});
    // 並びは受け取った順（製品は adapters が OS の照合順に並べる・#696）。重複は最初の 1 つ。
    expect(std::ranges::equal(fonts.names(), std::vector<std::string>{"Consolas", "Arial"}),
           "font families keep the given order, unique and displayable");
    expect(core::completes_font_family("set guifont=") &&
               core::completes_font_family(":set guifont=Co") &&
               !core::completes_font_family("set guif") &&
               !core::completes_font_family("set fontsize="),
           "only the guifont command asks for the font families");
    const auto themes = core::ThemeCatalog::builtins();
    expect(
        core::command_completions("set guifont=", themes, fonts) ==
            std::vector<std::string>{"set guifont=", "set guifont=Consolas", "set guifont=Arial"},
        "the guifont completion lists the families after the command");
    expect(core::command_completions("set guifont=C", themes, fonts) ==
               std::vector<std::string>{"set guifont=Consolas"},
           "the guifont completion narrows by prefix");
    // 引数は ASCII の大文字小文字を無視し、命令名は区別する（#696）。
    expect(core::command_completions("set guifont=consolas", themes, fonts) ==
                   std::vector<std::string>{"set guifont=Consolas"} &&
               core::command_completions("set guifont=a", themes, fonts) ==
                   std::vector<std::string>{"set guifont=Arial"},
           "the guifont argument ignores ASCII case");
    expect(core::command_completions("Set guifont=C", themes, fonts).empty() &&
               core::command_completions("set GUIFONT=C", themes, fonts).empty(),
           "the guifont command name stays case sensitive");
    const auto ordered = core::FontFamilies::from({"MS Gothic", "Meiryo", "consolas", "Arial"});
    expect(core::command_completions("set guifont=m", themes, ordered) ==
               std::vector<std::string>{"set guifont=MS Gothic", "set guifont=Meiryo"},
           "core keeps the order the port gave");
    expect(core::command_completions("set guifont=") == std::vector<std::string>{"set guifont="},
           "without families the completion is the command alone");
    expect(core::command_completions("set g", themes, fonts) ==
               std::vector<std::string>{"set guifont=", "set guide", "set ghosttext"},
           "families appear only once the command is typed");
    const auto typed = core::CommandLine::empty().with_fonts(fonts).inserted(":set guifont=Co");
    const auto choices = core::palette_choices(typed.value());
    expect(choices.size() == 2 && choices.front().command == "set guifont=Co" &&
               choices.at(1).command == "set guifont=Consolas" &&
               choices.at(1).kind == core::CommandChoiceKind::execute,
           "the palette keeps the typed value first and adds the families");
    const auto lower = core::CommandLine::empty().with_fonts(fonts).inserted(":set guifont=co");
    const auto lowered = core::palette_choices(lower.value());
    expect(lowered.size() == 2 && lowered.front().command == "set guifont=co" &&
               lowered.at(1).command == "set guifont=Consolas",
           "the palette keeps the typed value first and matches families ignoring case");
    expect(choices_for(":set guifont=Co").size() == 1,
           "without families the palette offers the typed value alone");
}

// ADR 0150 の 2026-12-01 の追補の決定 4: `set fontsize=` の候補は 8〜40 の 0.5 pt 刻みで、打った
// 値で前方一致。全件の一覧には出さず、面では打った値が先頭。
void verify_font_size_choices()
{
    const auto steps = core::font_size_steps();
    expect(steps.size() == 65 && steps.front().points() == 8.0F && steps.at(1).points() == 8.5F &&
               steps.back().points() == 40.0F,
           "the font size steps run from 8 to 40 by half points");
    const auto every = core::command_completions("set fontsize=");
    expect(every.size() == 65 && every.front() == "set fontsize=8" &&
               every.at(1) == "set fontsize=8.5" && every.back() == "set fontsize=40",
           "the fontsize completion lists the steps without the bare command");
    expect(core::command_completions("set fontsize=3") ==
               std::vector<std::string>{
                   "set fontsize=30", "set fontsize=30.5", "set fontsize=31", "set fontsize=31.5",
                   "set fontsize=32", "set fontsize=32.5", "set fontsize=33", "set fontsize=33.5",
                   "set fontsize=34", "set fontsize=34.5", "set fontsize=35", "set fontsize=35.5",
                   "set fontsize=36", "set fontsize=36.5", "set fontsize=37", "set fontsize=37.5",
                   "set fontsize=38", "set fontsize=38.5", "set fontsize=39", "set fontsize=39.5"},
           "the fontsize completion narrows by the typed value");
    expect(core::command_completions("set fontsize=13.") ==
                   std::vector<std::string>{"set fontsize=13.5"} &&
               core::command_completions("set fontsize=7").empty(),
           "a value outside the steps completes nothing");
    const auto short_prefix = core::command_completions("set f");
    expect(std::ranges::count(short_prefix, std::string("set fontsize=")) == 1 &&
               std::ranges::none_of(short_prefix, [](const std::string &command)
                                    { return command.starts_with("set fontsize=8"); }),
           "the steps appear only once the command is typed");
    const auto typed = core::CommandLine::empty().inserted(":set fontsize=1");
    const auto choices = core::palette_choices(typed.value());
    expect(choices.size() == 21 && choices.front().command == "set fontsize=1" &&
               choices.at(1).command == "set fontsize=10" &&
               choices.at(1).kind == core::CommandChoiceKind::execute &&
               choices.back().command == "set fontsize=19.5",
           "the palette keeps the typed value first and adds the steps");
    const auto exact =
        core::palette_choices(core::CommandLine::empty().inserted(":set fontsize=12").value());
    expect(exact.size() == 2 && exact.front().command == "set fontsize=12" &&
               exact.at(1).command == "set fontsize=12.5",
           "the typed step is not listed twice");
}

// 面の行の印は生成した字の値の行だけ（ADR 0150 の 2026-12-01 の追補の決定 3・R19-2 の N1）。
void verify_font_choice_marks()
{
    const auto marked = [](std::string_view typed)
    {
        std::vector<bool> marks;
        for (const auto &choice :
             core::palette_choices(core::CommandLine::empty().inserted(typed).value()))
        {
            marks.push_back(choice.previews);
        }
        return marks;
    };
    const auto steps_marks = marked(":set fontsize=1");
    expect(!steps_marks.front() && std::ranges::all_of(steps_marks | std::views::drop(1),
                                                       [](bool mark) { return mark; }),
           "the generated steps are marked and the typed row is not");
    expect(std::ranges::none_of(marked(":se fontsize=12.5"), [](bool mark) { return mark; }) &&
               std::ranges::none_of(marked(":set gfn=Consolas"), [](bool mark) { return mark; }) &&
               !marked(":set fontsize=12").front() && marked(":set fontsize=12").back(),
           "typed and abbreviated forms are never marked");
}

// 見せるのは一覧の候補だけで、`:set fontsize=<Tab>` は今の値から段を巡回する（ADR 0150 の
// 2026-12-01 の追補の決定 3・4・R19 の M1・R4）。
void verify_font_value_preview_choices()
{
    // 見せるのは一覧の候補だけ（ADR 0150 の 2026-12-01 の追補の決定 3・R19 の M1）。
    const auto fonts = core::FontFamilies::from({"Consolas", "Arial"});
    expect(core::listed_font_value("set fontsize=12.5", fonts) &&
               !core::listed_font_value("set fontsize=12.", fonts) &&
               !core::listed_font_value("set fontsize=13.3", fonts) &&
               core::listed_font_value("set guifont=Consolas", fonts) &&
               !core::listed_font_value("set guifont=Cons", fonts) &&
               !core::listed_font_value("set guifont=Consolas:h12", fonts) &&
               core::listed_font_value("set guifont=consolas", fonts) &&
               !core::listed_font_value("se fontsize=12.5", fonts) &&
               !core::listed_font_value("set gfn=Consolas", fonts),
           "only generated steps and families are previewable values");

    // `:set fontsize=<Tab>` は今の値を入れ、次の Tab から段を巡回する（決定 4・R19 の R4）。
    const auto staged = core::CommandLine::empty().inserted("set fontsize=").value();
    const auto current = staged.with_font_size(core::FontSize::from_points(13.5F).value())
                             .edited(core::CommandEdit::complete_next);
    const auto above = current.with_font_size(core::FontSize::from_points(13.5F).value())
                           .edited(core::CommandEdit::complete_next);
    expect(current.text() == "set fontsize=13.5" && current.completion_index() == 11U &&
               above.text() == "set fontsize=14",
           "the first Tab shows the current size and the next Tab steps up");
    const auto between = staged.with_font_size(core::FontSize::from_points(13.3F).value())
                             .edited(core::CommandEdit::complete_next)
                             .edited(core::CommandEdit::complete_next);
    expect(between.text() == "set fontsize=13.5", "a size between steps steps up to the next");
}

[[nodiscard]] std::vector<std::string> shown_completions(const app::EditorFrame &frame)
{
    return frame.command_line.value_or(core::InputLineView{}).completions;
}

// #597・D58: 字体の一覧を読むのは補完が求めた最初の 1 回だけ。Ctrl+P を開いただけでは読まない。
// 替え玉は与えた順のまま返し、core は並びを変えない（#696）。
void verify_font_family_reading()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    expect(editor.fonts().lists() == 0, "opening Ctrl+P does not list the fonts");
    auto frame = controller.apply_frame(app::CommandText{":set guifont="});
    const auto rows = frame.command_palette.has_value()
                          ? commands_of(frame.command_palette.value().rows)
                          : std::vector<std::string>{};
    expect(editor.fonts().lists() == 1 &&
               rows == std::vector<std::string>{"set guifont=", "set guifont=Consolas",
                                                "set guifont=Cascadia Mono"},
           "typing the guifont command lists the fonts once and completes them");
    static_cast<void>(controller.apply_frame(app::CommandText{"C"}));
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}}));
    frame = controller.apply_frame(app::CommandText{"set guifont="});
    expect(editor.fonts().lists() == 1 &&
               shown_completions(frame) ==
                   std::vector<std::string>{"set guifont=", "set guifont=Consolas",
                                            "set guifont=Cascadia Mono"},
           "the Ex line reuses the listed fonts without reading again");

    Editing failing;
    failing.fonts().serve(std::unexpected(app::FontFamilyFailure::unavailable));
    auto &other = failing.controller();
    applied(other, app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(other.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}}));
    frame = other.apply_frame(app::CommandText{"set guifont="});
    static_cast<void>(other.apply_frame(app::CommandText{"C"}));
    frame = other.apply_frame(app::EditCommand{core::CommandEdit::backspace});
    expect(failing.fonts().lists() == 1 &&
               shown_completions(frame) == std::vector<std::string>{"set guifont="} &&
               !frame.command_message.has_value(),
           "an unlisted font collection falls back to the typed value once and silently");
}

// #597: port は各 family の全ロケールの名前を返す。どの言語の名前も候補に並び、重複は 1 つに畳む。
void verify_font_family_locales()
{
    Editing editor;
    editor.fonts().serve(std::vector<std::string>{"BIZ UDGothic", "BIZ UDゴシック", "Consolas",
                                                  "BIZ UDGothic", "Consolas"});
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    const auto frame = controller.apply_frame(app::CommandText{":set guifont="});
    const auto rows = frame.command_palette.has_value()
                          ? commands_of(frame.command_palette.value().rows)
                          : std::vector<std::string>{};
    expect(rows == std::vector<std::string>{"set guifont=", "set guifont=BIZ UDGothic",
                                            "set guifont=BIZ UDゴシック", "set guifont=Consolas"},
           "every localized family name is a candidate once");
}
// 値を取る候補（`set root=`）は、Enter でもクリックでも選ぶだけでは設定も書き込みも動かない。
// もう一度の Enter で実行する（#2218・D161）。打つのは名前の途中まで（`:set root` だけの行は
// #2336 から値の問いとして受けるので、打った行が先頭の候補になる・まとめ枝 60）。
void verify_palette_valued_paths()
{
    Editing again;
    auto &picker = again.controller();
    static_cast<void>(picker.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(picker.apply_frame(app::CommandText{":set root=C:\\proj"}));
    static_cast<void>(picker.apply_frame(app::SubmitCommand{}));
    const auto before = again.settings().writes();
    static_cast<void>(picker.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(picker.apply_frame(app::CommandText{":set roo"}));
    const auto picked = picker.apply_frame(app::SubmitCommand{});
    expect(picked.command_palette.has_value() && picked.command_line.has_value() &&
               picked.command_line.value().text == ":set root=" &&
               again.settings().writes() == before && picked.settings.root.has_value(),
           "Enter on a valued candidate stages it and keeps the value and the file (#2218)");
    const auto ran = picker.apply_frame(app::SubmitCommand{});
    expect(!ran.command_palette.has_value() && again.settings().writes() == before + 1 &&
               !ran.settings.root.has_value(),
           "Enter on the staged line runs it and clears the value (#2218)");
    Editing clicking;
    auto &mouse = clicking.controller();
    static_cast<void>(mouse.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(mouse.apply_frame(app::CommandText{":set roo"}));
    const auto clicked = mouse.apply_frame(app::ActivateCommandChoice{0});
    expect(clicked.command_palette.has_value() && clicked.command_line.has_value() &&
               clicked.command_line.value().text == ":set root=" &&
               clicking.settings().writes() == 0,
           "clicking a valued candidate stages it and writes nothing (#2218)");
}

} // namespace

void verify_command_palette()
{
    verify_palette_choices();
    verify_palette_prefix_order();
    verify_palette_editing();
    verify_palette_geometry();
    verify_palette_controller();
    verify_palette_guide();
    verify_palette_unknown_theme();
    verify_palette_input_isolation();
    verify_palette_vim_modes();
    verify_palette_marks();
    verify_listed_choices();
    verify_listed_location_segments();
    verify_listed_code_points();
    verify_palette_sources();
    verify_palette_result_shared();
    verify_palette_incremental_results();
    verify_palette_input_reuse();
    verify_palette_refilter_boundaries();
    verify_palette_opened_owns_candidates();
    verify_palette_extended_owns_candidates();
    verify_palette_entries_controller();
    verify_palette_notes_geometry();
    verify_palette_hint_view();
    verify_palette_history_rows();
    verify_palette_history_open();
    verify_palette_composition();
    verify_tab_folders();
    verify_palette_window_covers_rows();
    verify_palette_scrolling_wraps();
    verify_folder_bookmark_palette();
    verify_palette_paging();
    verify_palette_wheel();
    verify_palette_view_window();
    verify_palette_visible_rows();
    verify_palette_folder_scope();
    verify_unlisted_table();
    verify_unlisted_names();
    verify_folder_of();
    verify_palette_extended_tail();
    verify_palette_extended_keeps_choice();
    verify_palette_extended_edges();
    verify_palette_new_file_row();
    verify_palette_new_file_gives_way();
    verify_operation_list_opens();
    verify_operation_request();
    verify_font_family_choices();
    verify_font_size_choices();
    verify_font_value_preview_choices();
    verify_font_choice_marks();
    verify_font_family_reading();
    verify_font_family_locales();
    verify_palette_valued_paths();
}
} // namespace nenenib::tests
