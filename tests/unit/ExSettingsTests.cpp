// scope `--ex-settings` の単体テスト（ADR 0042 決定 2）。
#include "AdjustFontSize.hpp"
#include "Appearance.hpp"
#include "BuiltinTheme.hpp"
#include "BuiltinThemes.hpp"
#include "CancelCommand.hpp"
#include "CaretMotion.hpp"
#include "CloseTab.hpp"
#include "CommandChoiceKind.hpp"
#include "CommandEdit.hpp"
#include "CommandLayout.hpp"
#include "CommandLine.hpp"
#include "CommandText.hpp"
#include "DisplayForm.hpp"
#include "DisplayText.hpp"
#include "EditCommand.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExClipboardRequest.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExFailure.hpp"
#include "ExLspRequest.hpp"
#include "ExResult.hpp"
#include "ExRootRequest.hpp"
#include "ExSetFormTable.hpp"
#include "ExTabRequest.hpp"
#include "ExTabVerb.hpp"
#include "ExWindowState.hpp"
#include "FilePath.hpp"
#include "FontFamilies.hpp"
#include "FontSize.hpp"
#include "FontSizeAdjustment.hpp"
#include "GuideVisibility.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InputHistory.hpp"
#include "InputLineView.hpp"
#include "InputText.hpp"
#include "InsertText.hpp"
#include "LayoutRect.hpp"
#include "LineWrapping.hpp"
#include "Minimap.hpp"
#include "MoveCaret.hpp"
#include "NewTab.hpp"
#include "Offset.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "OpenTabList.hpp"
#include "PasteCommand.hpp"
#include "PlaceCaret.hpp"
#include "RefreshAppearance.hpp"
#include "Scopes.hpp"
#include "ScriptedAppearance.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedSettings.hpp"
#include "SelectAll.hpp"
#include "SelectDisplay.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "SelectionPresence.hpp"
#include "SettingsFailure.hpp"
#include "SettingsIssue.hpp"
#include "SettleRecentTab.hpp"
#include "StatusBarLayout.hpp"
#include "SubmitCommand.hpp"
#include "SwitchTab.hpp"
#include "TabStep.hpp"
#include "TestSupport.hpp"
#include "TextViewGeometry.hpp"
#include "ThemeChoice.hpp"
#include "ThemeExpectations.hpp"
#include "VimCharacter.hpp"
#include "VimIndent.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimSearchHighlight.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WalkRecentTab.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <initializer_list>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::tests
{
namespace
{
using nenenib::application::HistoryAction;
using nenenib::application::InsertText;
using nenenib::application::RefreshAppearance;
using nenenib::application::SelectAll;
using nenenib::application::SelectEditMode;
using nenenib::application::VimKeyPress;
using nenenib::application::VisibleLines;
using nenenib::core::builtin_themes;
using nenenib::core::BuiltinTheme;
using nenenib::core::EditMode;
using nenenib::core::HistoryDirection;
using nenenib::core::status_bar_layout;
using nenenib::core::VimCharacter;
using nenenib::core::VimMode;
using nenenib::core::width_of;

namespace core = nenenib::core;
namespace app = nenenib::application;

// 1 段は 0.5 pt（#1927）。下限から上限まで歩くと全部が 0.5 の倍数で、端で止まり、下りて元へ戻る。
// 格子の外の値は上げると上の格子、下げると下の格子へ着く。
bool on_half_grid(float points)
{
    const float doubled = points * 2.0F;
    return static_cast<float>(static_cast<int>(doubled)) == doubled;
}

void verify_font_size_half_steps()
{
    using nenenib::core::adjusted_font_size;
    using nenenib::core::FontSize;
    using nenenib::core::FontSizeAdjustment;
    auto size = FontSize::from_points(FontSize::minimum_points).value();
    int climbed = 0;
    bool aligned = true;
    while (size.points() < FontSize::maximum_points && climbed < 1000)
    {
        const auto next = adjusted_font_size(size, FontSizeAdjustment::increase, 1);
        aligned = aligned && on_half_grid(next.points()) && next.points() - size.points() == 0.5F;
        size = next;
        ++climbed;
    }
    expect(aligned && climbed == 64, "walking up from 8 to 40 takes 64 half-point steps");
    expect(adjusted_font_size(size, FontSizeAdjustment::increase, 1).points() == 40.0F,
           "the top stays at forty points");
    for (int step = 0; step < climbed; ++step)
    {
        size = adjusted_font_size(size, FontSizeAdjustment::decrease, 1);
        aligned = aligned && on_half_grid(size.points());
    }
    expect(aligned && size.points() == FontSize::minimum_points,
           "walking down returns to eight points on the grid");
    expect(adjusted_font_size(size, FontSizeAdjustment::decrease, 1).points() == 8.0F,
           "the bottom stays at eight points");
    const auto start = nenenib::core::default_font_size();
    expect(adjusted_font_size(adjusted_font_size(start, FontSizeAdjustment::increase, 3),
                              FontSizeAdjustment::decrease, 3)
                   .points() == start.points(),
           "going up and down by the same steps returns to the same size");
    const auto off_grid = FontSize::from_points(13.3F).value();
    expect(adjusted_font_size(off_grid, FontSizeAdjustment::increase, 1).points() == 13.5F &&
               adjusted_font_size(off_grid, FontSizeAdjustment::decrease, 1).points() == 13.0F,
           "an off-grid size moves onto the half-point grid");
    const auto near_top = FontSize::from_points(39.8F).value();
    expect(adjusted_font_size(near_top, FontSizeAdjustment::increase, 3).points() == 40.0F,
           "an off-grid size clamps at the top");
}

void verify_font_sizes()
{
    using nenenib::core::adjusted_font_size;
    using nenenib::core::FontSize;
    using nenenib::core::FontSizeAdjustment;
    const auto initial = nenenib::core::default_font_size();
    expect(initial.points() == 13.5F, "the default font is 13.5 points");
    expect(nenenib::core::font_size_dips(initial) == 18.0F, "13.5 pt is 18 DIP, not 13.5 DIP");
    for (const float points : {8.0F, 13.25F, 40.0F})
    {
        expect(FontSize::from_points(points).has_value(), "valid point sizes are accepted");
    }
    for (const float points : {7.99F, 40.01F, -1.0F, std::numeric_limits<float>::infinity(),
                               std::numeric_limits<float>::quiet_NaN()})
    {
        expect(!FontSize::from_points(points).has_value(), "invalid point sizes are rejected");
    }
    expect(adjusted_font_size(initial, FontSizeAdjustment::increase, 1).points() == 14.0F,
           "increase means half a point");
    expect(adjusted_font_size(initial, FontSizeAdjustment::decrease, 2).points() == 12.5F,
           "wheel steps use the same half-point adjustment");
    expect(adjusted_font_size(initial, FontSizeAdjustment::increase, 0).points() == 13.5F,
           "zero wheel steps do nothing");
    expect(adjusted_font_size(initial, FontSizeAdjustment::increase,
                              std::numeric_limits<std::size_t>::max())
                   .points() == 40.0F,
           "a huge count clamps without arithmetic overflow");
    expect(adjusted_font_size(initial, FontSizeAdjustment::decrease, 100).points() == 8.0F,
           "decrease stops at eight points");
    const auto largest = FontSize::from_points(40.0F).value();
    expect(adjusted_font_size(largest, FontSizeAdjustment::reset, 0).points() == 13.5F,
           "reset is independent of the count");
    verify_font_size_half_steps();
}

void verify_settings_loading()
{
    auto saved = nenenib::core::default_editor_settings();
    saved.font_size = nenenib::core::FontSize::from_points(21.25F).value();
    saved.font_family = fixed_text("Consolas");
    saved.theme = nenenib::core::ThemeChoice::from(BuiltinTheme::neutral_light);
    Editing editor{SettingsReading{saved}};
    const auto frame = editor.controller().frame();
    expect(frame.settings.font_size.points() == 21.25F &&
               frame.settings.font_family.text() == "Consolas",
           "saved font settings are restored");
    expect(frame.appearance == Appearance::light, "an explicit theme overrides the system");
    editor.appearance().script(Reading{Appearance::dark});
    const auto refreshed = editor.controller().apply_frame(RefreshAppearance{});
    expect(refreshed.appearance == Appearance::light, "system refresh preserves an explicit theme");
    expect(editor.settings().writes() == 0, "loading and system refresh never rewrite settings");
    const auto held_frame = frame;
    static_cast<void>(editor.controller().apply_frame(InsertText{"abc"}));
    expect(held_frame.settings.font_family.text() == "Consolas",
           "a retained frame owns its font name");
}

void verify_settings_adjustment()
{
    using nenenib::application::AdjustFontSize;
    using nenenib::core::FontSizeAdjustment;
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(InsertText{"abc"}));
    static_cast<void>(controller.apply_frame(SelectAll{}));
    const auto before = controller.frame();
    const auto larger = controller.apply_frame(AdjustFontSize{FontSizeAdjustment::increase, 1});
    expect(larger.settings.font_size.points() == 14.0F && editor.settings().writes() == 1,
           "a changed point size is persisted once");
    const auto &written = editor.settings().written();
    expect(written.has_value() && written.value().font_size.points() == 14.0F,
           "the persisted size equals the displayed size");
    expect(larger.lines.front().text == "abc" &&
               larger.caret.position.column == before.caret.position.column,
           "font adjustment preserves text and caret");
    expect(larger.lines.front().selection.presence == before.lines.front().selection.presence,
           "font adjustment preserves the selection");
    const auto reset = controller.apply_frame(AdjustFontSize{FontSizeAdjustment::reset, 1});
    expect(reset.settings.font_size.points() == 13.5F, "reset restores the default");
    static_cast<void>(controller.apply_frame(AdjustFontSize{FontSizeAdjustment::reset, 1}));
    expect(editor.settings().writes() == 2, "resetting the same size does not write again");
    expect(applied(controller, HistoryAction{HistoryDirection::undo}).empty(),
           "settings changes do not consume text undo steps");
}

void verify_settings_failures()
{
    using nenenib::application::AdjustFontSize;
    using nenenib::application::SettingsFailure;
    using nenenib::core::FontSizeAdjustment;
    Editing unreadable{SettingsReading{std::unexpect, SettingsFailure::unsupported_version}};
    auto &controller = unreadable.controller();
    expect(controller.frame().settings_failure == SettingsFailure::unsupported_version,
           "a bad settings version is exposed in the startup frame");
    static_cast<void>(controller.apply_frame(VisibleLines{20}));
    expect(controller.frame().settings_failure == SettingsFailure::unsupported_version,
           "layout notifications cannot swallow the startup diagnostic");
    unreadable.settings().fail(SettingsFailure::unsupported_version);
    const auto refused = controller.apply_frame(AdjustFontSize{FontSizeAdjustment::increase, 1});
    expect(refused.settings.font_size.points() == 13.5F && refused.settings_failure.has_value(),
           "a failed write leaves the displayed setting unchanged");
    Editing editor;
    editor.settings().fail(SettingsFailure::unwritable);
    const auto failed =
        editor.controller().apply_frame(AdjustFontSize{FontSizeAdjustment::decrease, 1});
    expect(failed.settings_failure == SettingsFailure::unwritable,
           "write failure is a typed result");
    editor.settings().fail(std::nullopt);
    const auto retried =
        editor.controller().apply_frame(AdjustFontSize{FontSizeAdjustment::decrease, 1});
    expect(retried.settings.font_size.points() == 13.0F && !retried.settings_failure.has_value(),
           "a later successful save clears the diagnostic");
}

void verify_ex_evaluation()
{
    const auto settings = core::default_editor_settings();
    const auto query = core::evaluate_ex("colorscheme", settings, Appearance::dark).value();
    expect(!query.settings.has_value() &&
               query.message.text() == "colorscheme=ubuntu-aubergine (system)",
           "query resolves the system theme without saving");
    for (const auto &theme : core::builtin_themes)
    {
        const auto result =
            core::evaluate_ex("colorscheme " + std::string(theme.name), settings, Appearance::dark)
                .value();
        expect(result.settings.has_value(), "a theme command returns settings");
        const auto resolved = result.settings.value_or(settings);
        expect(core::selected_theme(resolved, Appearance::light).name == theme.name,
               "every built-in theme uses the shared table");
    }
    const auto font =
        core::evaluate_ex("set guifont=MS Gothic:h21.25", settings, Appearance::dark).value();
    expect(font.settings.has_value(), "guifont returns an atomic family and size change");
    const auto selected = font.settings.value_or(settings);
    expect(selected.font_family.text() == "MS Gothic" && selected.font_size.points() == 21.25F,
           "font names may contain spaces");
    const auto system =
        core::evaluate_ex(" colorscheme system ", selected, Appearance::light).value();
    expect(!system.settings.value_or(settings).theme.has_value() &&
               system.message.text() == "colorscheme=neutral-light (system)",
           "system follows the OS");
    for (const auto text : {"8", "40", "13.5", "2e1"})
    {
        expect(core::FontSize::parse(text).has_value(), "settings and Ex share numeric parsing");
    }
    for (const auto text : {"", "8px", "NaN", "inf", "7.99", "40.01", " 12", "12 "})
    {
        expect(!core::FontSize::parse(text), "invalid point text is rejected before storage");
    }
}

void verify_ex_rejections()
{
    const auto settings = core::default_editor_settings();
    for (const auto text : {"", "w!!", "2colorscheme dracula", "1,2set fontsize=12", ":colorscheme",
                            "set", "set number", "set fontsize=41", "set fontsize=12|q",
                            "colorscheme DRACULA", "colorscheme missing", "set guifont=:h12",
                            "set guifont=Consolas:b", "set guifont=", "set guifont=Consolas:h12x",
                            "set guifont=Consolas:hNaN", "colorscheme\n"})
    {
        const auto result = core::evaluate_ex(text, settings, Appearance::dark);
        expect(!result, "unsupported Ex must not partially execute");
        if (!result)
        {
            expect(!core::ex_failure_message(result.error()).text().empty(),
                   "failures explain themselves");
        }
    }
    expect(!core::evaluate_ex(std::string(257, 'x'), settings, Appearance::dark),
           "long commands are rejected");
    expect(!core::evaluate_ex("\xFF", settings, Appearance::dark), "invalid UTF-8 is rejected");
    expect(!core::evaluate_ex("set guifont=Consolas|q:h12", settings, Appearance::dark),
           "a pipe cannot be stored as part of the font name");
    // ADR 0150 の 2026-12-01 の追補の決定 7: `:h`
    // を省くと、名前が窓の読んだ字体の一覧にあるときだけ
    // 今の大きさのまま字体だけ変わる（一覧の綴りで置く）。一覧に無い名前は断る。
    auto sized = settings;
    sized.font_size = core::FontSize::from_points(17.5F).value();
    const core::ExWindowState listed{Appearance::dark,
                                     core::vim_default_highlight,
                                     core::vim_default_incsearch,
                                     true,
                                     core::VimIndent{},
                                     core::FontFamilies::from({"MS Gothic", "Consolas"})};
    const auto settings_of_result = [&settings](const auto &result)
    {
        return result.transform([](const core::ExResult &value) { return value.settings; })
            .value_or(std::nullopt)
            .value_or(settings);
    };
    const auto named =
        settings_of_result(core::evaluate_ex("set guifont=ms gothic", sized, listed));
    expect(named.font_family.text() == "MS Gothic" && named.font_size.points() == 17.5F,
           "a listed guifont without :h keeps the current size");
    expect(!core::evaluate_ex("set guifont=Cons", sized, listed) &&
               !core::evaluate_ex("set guifont=MS Gothic", sized, Appearance::dark),
           "a guifont without :h outside the listed families is refused");
    const auto pointed =
        settings_of_result(core::evaluate_ex("set guifont=Unlisted:h12", sized, listed));
    expect(pointed.font_family.text() == "Unlisted" && pointed.font_size.points() == 12.0F,
           "guifont with :h is read as before");
}

[[nodiscard]] std::string repeated(std::string_view unit, std::size_t count)
{
    std::string text;
    for (std::size_t index = 0; index < count; ++index)
    {
        text += unit;
    }
    return text;
}

// 使う人が打った `:set` の引数を表示の 1 行へ写すとき、表示の上限の 256 バイトを超えても例外で
// 止まらず、知らせを 1 行に切るか閉じた失敗で返す（#495・入力行の上限は 4096 バイト・#1568）。
void verify_ex_long_set_arguments()
{
    const auto settings = core::default_editor_settings();
    const auto too_long = core::ExEvaluationFailure{core::ExFailure::too_long};
    const auto family_fits = "set guifont=" + std::string(240, 'F') + ":h12";
    const auto family = core::evaluate_ex(family_fits, settings, Appearance::dark);
    expect(family_fits.size() == 256 && family.has_value() &&
               family.value().message.text().size() == 252,
           "a 256-byte guifont command is shown within the display limit");
    const auto wide_fits = "set guifont=" + repeated("界", 80) + ":h12";
    expect(core::evaluate_ex(wide_fits, settings, Appearance::dark).has_value(),
           "a multibyte guifont name up to the limit is accepted");
    const auto size_fits = "set fontsize=" + std::string(241, '0') + "12";
    const auto size = core::evaluate_ex(size_fits, settings, Appearance::dark);
    expect(size_fits.size() == 256 && size.has_value() && size.value().message.text().size() == 252,
           "a 256-byte fontsize command is shown within the display limit");
    // 入力行の上限は 4096 バイト（#1568）。それより短い長い引数は受けて、知らせは表示の 1 行に
    // 収まる（HEAD の exe で答えを見て固めた・レビュー V-1570 の L5）。
    for (const auto &text : {"set guifont=" + std::string(241, 'F') + ":h12",
                             "set guifont=" + repeated("界", 81) + ":h12",
                             "set fontsize=" + std::string(242, '0') + "12",
                             "set fontsize=" + std::string(4000, '0') + "12",
                             "set " + std::string(300, ' ') + "fontsize=12"})
    {
        const auto result = core::evaluate_ex(text, settings, Appearance::dark);
        expect(result.has_value() &&
                   result.value().message.text().size() <= core::DisplayText::maximum_bytes,
               "a long set argument is accepted and shown within the display limit");
    }
    const auto spaced = core::evaluate_ex("set " + std::string(300, ' ') + "fontsize=12", settings,
                                          Appearance::dark);
    expect(spaced.has_value() && spaced.value().message.text() == "fontsize=12",
           "leading blanks before a set argument are skipped");
    const auto long_theme =
        core::evaluate_ex("colorscheme " + std::string(300, 'd'), settings, Appearance::dark);
    expect(!long_theme &&
               long_theme.error() == core::ExEvaluationFailure{core::ExFailure::unknown_theme},
           "a long theme name is an unknown colorscheme, a closed failure");
    const auto long_family = core::evaluate_ex("set guifont=" + std::string(300, 'F') + ":h12",
                                               settings, Appearance::dark);
    expect(!long_family && long_family.error() ==
                               core::ExEvaluationFailure{core::ExFailure::invalid_font_family},
           "a family name longer than one display line is a closed failure");
    const auto long_size = core::evaluate_ex("set guifont=Consolas:h" + std::string(300, '1'),
                                             settings, Appearance::dark);
    expect(!long_size &&
               long_size.error() == core::ExEvaluationFailure{core::ExFailure::invalid_font_size},
           "a long size is a closed failure");
    const auto over = core::evaluate_ex("set fontsize=" + std::string(4096, '0') + "9", settings,
                                        Appearance::dark);
    expect(!over && over.error() == too_long,
           "a command past the input line limit is a closed failure, not an exception");
}

void verify_command_editing()
{
    using core::CommandEdit;
    auto line = core::CommandLine::empty().inserted("a界😀z").value();
    expect(line.caret().value == 9, "caret counts UTF-8 bytes");
    line = line.edited(CommandEdit::left).edited(CommandEdit::backspace);
    expect(line.text() == "a界z" && line.caret().value == 4, "backspace removes one code point");
    line = line.edited(CommandEdit::left).edited(CommandEdit::erase);
    expect(line.text() == "az" && line.caret().value == 1, "delete respects a multibyte boundary");
    line = line.edited(CommandEdit::home).edited(CommandEdit::backspace).inserted("前").value();
    expect(line.text() == "前az", "home and empty-range backspace retain text");
    line = line.edited(CommandEdit::end).edited(CommandEdit::right).edited(CommandEdit::erase);
    expect(line.caret().value == 5 && line.text() == "前az", "end movement and delete clamp");
    expect(!line.inserted("\n") && !line.inserted("\t") && !line.inserted("\xFF"),
           "input is one valid line");
    expect(line.inserted("").has_value(), "empty clipboard text is harmless");
    // 上限を超えた入力は行に持って「あふれた」行にする（#1568・確定は controller が断る）。
    const auto full =
        core::CommandLine::empty().inserted(std::string(core::input_line_limit, 'x')).value();
    const auto overflowed = full.inserted("y");
    expect(!full.overflowed() && overflowed.has_value() && overflowed.value().overflowed() &&
               overflowed.value().text().size() == core::input_line_limit + 1,
           "input past the limit is kept and marks the line overflowed");
}

// `:` の Tab の共通の接頭辞（ADR 0150 の決定 3）。
void verify_completion_common_prefix()
{
    using core::CommandEdit;
    const auto single =
        core::CommandLine::empty().inserted("set fo").value().edited(CommandEdit::complete_next);
    expect(single.text() == "set fontsize=" && !single.completion_index().has_value(),
           "one candidate fills its whole text without cycling");
    auto line =
        core::CommandLine::empty().inserted("set n").value().edited(CommandEdit::complete_next);
    expect(line.text() == "set no" && line.caret().value == 6 &&
               !line.completion_index().has_value(),
           "the first Tab fills the common prefix");
    line = line.edited(CommandEdit::complete_next);
    expect(line.text() == line.completions().front() && line.completion_index() == 0,
           "a full common prefix starts the cycle");
    auto themed = core::CommandLine::empty()
                      .inserted("colorscheme SOL")
                      .value()
                      .edited(CommandEdit::complete_next);
    expect(themed.text() == "colorscheme solarized-" && !themed.completion_index().has_value(),
           "the common prefix folds ASCII case and shows the candidate case");
    themed = themed.edited(CommandEdit::complete_next).edited(CommandEdit::complete_next);
    expect(themed.text() == "colorscheme solarized-light" && themed.completion_index() == 1,
           "the cycle walks the candidates of the filled prefix");
    themed = themed.edited(CommandEdit::complete_next);
    expect(themed.text() == "colorscheme solarized-" && !themed.completion_index().has_value(),
           "the cycle returns to the filled prefix");
    const auto same = core::CommandLine::empty()
                          .inserted("colorscheme DRACULA")
                          .value()
                          .edited(CommandEdit::complete_next);
    expect(same.text() == "colorscheme dracula" && same.completion_index() == 0,
           "a prefix that differs only in case cycles to the candidate");
    expect(core::CommandLine::empty()
                   .inserted("tab")
                   .value()
                   .edited(CommandEdit::page_next)
                   .edited(CommandEdit::list_last)
                   .text() == "tab",
           "the colon line ignores the list keys");
}

// `:` の補完の面の窓（ADR 0150 の決定 1）。上限 6 行で、巡回の選択が窓の端を越えるときだけ送る。
void verify_completion_window()
{
    using core::CommandEdit;
    auto line = core::CommandLine::empty().inserted("colorscheme ").value();
    const auto total = line.completions().size();
    expect(line.completion_rows() == core::command_completion_row_limit &&
               line.completion_first() == 0,
           "the completion window starts at the top with six rows");
    line = line.edited(CommandEdit::complete_previous);
    expect(line.completion_index() == total - 1 && line.completion_first() == total - 6,
           "Shift Tab puts the last candidate on the bottom row");
    line = line.edited(CommandEdit::complete_previous).edited(CommandEdit::complete_previous);
    expect(line.completion_index() == total - 3 && line.completion_first() == total - 6,
           "moving back inside the window keeps it still");
    line = line.with_completion_rows(2);
    expect(line.completion_rows() == 2 && line.completion_first() == total - 4,
           "fewer rows keep the candidate visible");
    expect(line.inserted("x").value().completion_first() == 0 &&
               line.inserted("x").value().completion_rows() == 2,
           "typing starts the window again and keeps its rows");
}

// `set f` で始まる候補（候補の表の順）。
const auto completion_set_f = std::vector<std::string>{
    "set fontsize=",          "set filetype=",           "set ft=",
    "set finderpreview=auto", "set finderpreview=right", "set finderpreview=below",
    "set finderpreview=off"};

void verify_command_completions()
{
    using core::CommandEdit;
    auto line = core::CommandLine::empty().inserted("colorscheme ").value();
    const auto choices = line.completions();
    expect(choices.size() == core::builtin_themes.size() + 1, "theme candidates include system");
    for (std::size_t index = 0; index < choices.size(); ++index)
    {
        line = line.edited(CommandEdit::complete_next);
        expect(line.text() == choices[index] && line.completion_index() == index,
               "Tab cycles using the original prefix");
    }
    line = line.edited(CommandEdit::complete_next);
    expect(line.text() == "colorscheme " && !line.completion_index().has_value() &&
               line.completions() == choices,
           "Tab after the last candidate returns to the typed text");
    line = line.edited(CommandEdit::complete_next).edited(CommandEdit::complete_previous);
    expect(line.text() == "colorscheme " && !line.completion_index().has_value(),
           "Shift Tab before the first candidate returns to the typed text");
    line = line.edited(CommandEdit::complete_previous);
    expect(line.text() == "colorscheme system", "Shift Tab wraps backwards");
    line = line.edited(CommandEdit::home);
    expect(!line.completion_index().has_value(), "manual movement resets completion");
    const auto first = core::CommandLine::empty().edited(CommandEdit::complete_previous);
    // 名前だけの候補の末尾は文書の命令の最後の `saveas`（ADR 0067）。
    expect(first.text() == "saveas", "backwards completion starts at the last command");
    expect(core::command_completions("set f") == completion_set_f, "option prefix");
    const auto unknown = core::CommandLine::empty().inserted("unknown").value();
    expect(unknown.edited(CommandEdit::complete_next).text() == "unknown",
           "missing candidates leave text");
    for (const auto dpi : {96U, 144U, 192U})
    {
        const auto status = core::status_bar_layout(800, 450, dpi);
        const auto layout = core::command_layout(status, dpi, 10);
        expect(layout.input.right < status.items.front().left && layout.visible_rows <= 6,
               "completion never covers the right status items");
        const auto tiny = core::command_layout(core::status_bar_layout(40, 10, dpi), dpi, 10);
        expect(core::width_of(tiny.input) == 0 && tiny.visible_rows == 0,
               "small windows do not invert rectangles");
    }
    // 候補と入力行の文字は矩形の左右から 12 DIP 内側（#786）。足りなければ幅 0。
    constexpr std::array insets{std::pair{96U, 12}, std::pair{120U, 15}};
    for (const auto &[dpi, inset] : insets)
    {
        const core::LayoutRect row{100, 40, 400, 64};
        expect(core::command_row_label(row, dpi) ==
                   core::LayoutRect{100 + inset, 40, 400 - inset, 64},
               "a completion label sits 12 DIP inside both sides of its row");
        const core::LayoutRect narrow{100, 40, 100 + (2 * inset) - 1, 64};
        expect(core::width_of(core::command_row_label(narrow, dpi)) == 0,
               "a row narrower than 24 DIP leaves an empty label");
        const auto status = core::status_bar_layout(800, 450, dpi);
        const auto layout = core::command_layout(status, dpi, 3);
        expect(core::command_input_label(layout, dpi) == core::command_row_label(layout.input, dpi),
               "the input line uses the same inset as the completion rows");
        expect(core::command_input_label(layout, dpi).left == layout.input.left + inset,
               "the message line after Enter is written at the same inset as the input");
    }
}

void verify_ex_controller()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(InsertText{"preserved"}));
    static_cast<void>(controller.apply_frame(app::SelectEditMode{EditMode::vim}));
    const auto before = controller.frame();
    const auto result = run_ex(controller, "set guifont=Consolas:h18.5");
    expect(result.settings.font_size.points() == 18.5F && editor.settings().writes() == 1,
           "Ex saves once");
    expect(result.settings.font_family.text() == "Consolas" &&
               result.lines.front().text == "preserved",
           "command text is not inserted into the document");
    expect(result.caret.position.column == before.caret.position.column &&
               result.document.save_state == before.document.save_state,
           "settings preserve caret and dirty state");
    expect(!result.command_line.has_value() && result.command_message.has_value(),
           "Enter closes with a result");
    static_cast<void>(run_ex(controller, "set guifont=Consolas:h18.5"));
    static_cast<void>(run_ex(controller, "colorscheme"));
    expect(editor.settings().writes() == 1, "same settings and queries do not write");
    const auto notified = controller.apply_frame(VisibleLines{12});
    expect(notified.command_message.has_value(), "layout notification preserves the result");
    const auto changed = run_ex(controller, "colorscheme neutral-light");
    expect(changed.appearance == Appearance::light, "Ex updates the palette immediately");
    const auto old_settings = changed.settings;
    editor.settings().fail(app::SettingsFailure::unwritable);
    const auto failed = run_ex(controller, "set fontsize=20");
    expect(core::same_settings(failed.settings, old_settings) &&
               failed.settings_failure.has_value(),
           "failed persistence leaves the appearance intact");
    expect(failed.command_message.has_value(), "save failure is visible in the command result");
    expect(applied(controller, HistoryAction{HistoryDirection::undo}).empty(),
           "commands add no text undo entry");
}

void verify_guide_settings()
{
    expect(core::default_editor_settings().guide == core::GuideVisibility::shown,
           "guide is shown by default");
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(InsertText{"body"}));
    static_cast<void>(controller.apply_frame(app::SelectEditMode{EditMode::vim}));
    const auto before = controller.frame();
    const auto hidden = run_ex(controller, "set noguide");
    expect(hidden.settings.guide == core::GuideVisibility::hidden &&
               editor.settings().writes() == 1,
           "noguide persists hidden guide through shared settings path");
    expect(hidden.lines.front().text == "body" && hidden.caret == before.caret &&
               hidden.lines.front().selection == before.lines.front().selection,
           "guide setting preserves text selection and caret");
    static_cast<void>(run_ex(controller, "set noguide"));
    expect(editor.settings().writes() == 1, "same guide setting does not save");
    for (const auto command : {"set fontsize=18", "set guifont=Consolas:h19", "colorscheme dracula",
                               "colorscheme system"})
    {
        expect(run_ex(controller, command).settings.guide == core::GuideVisibility::hidden,
               "font and theme commands preserve guide");
    }
    expect(controller.apply_frame(app::AdjustFontSize{core::FontSizeAdjustment::increase, 1})
                   .settings.guide == core::GuideVisibility::hidden,
           "relative font size also preserves guide");
    editor.settings().fail(app::SettingsFailure::unwritable);
    expect(run_ex(controller, "set guide").settings.guide == core::GuideVisibility::hidden,
           "failed save keeps guide hidden");
    editor.settings().fail(std::nullopt);
    expect(run_ex(controller, "set guide").settings.guide == core::GuideVisibility::shown,
           "guide returns only after successful save");
    expect(applied(controller, HistoryAction{HistoryDirection::undo}).empty(),
           "guide commands add no body undo entries");
    expect(core::command_completions("set g") ==
                   std::vector<std::string>{"set guifont=", "set guide", "set ghosttext"} &&
               core::command_completions("set nog") ==
                   std::vector<std::string>{"set noguide", "set noghosttext"},
           "guide commands are in shared Ex completion catalog");
    auto saved = core::default_editor_settings();
    saved.guide = core::GuideVisibility::hidden;
    Editing restored{SettingsReading{saved}};
    expect(restored.controller().frame().settings.guide == core::GuideVisibility::hidden &&
               restored.settings().writes() == 0,
           "loading hidden guide preserves it without saving");
}

void verify_ex_input_isolation()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(InsertText{"body"}));
    static_cast<void>(controller.apply_frame(app::SelectEditMode{EditMode::vim}));
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'y'}}));
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'y'}}));
    const auto saved_register = controller.vim_state().unnamed_register.value().text;
    auto frame = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}});
    expect(frame.command_line.has_value(), "NORMAL colon opens a separate line");
    frame = controller.apply_frame(app::EditCommand{core::CommandEdit::backspace});
    expect(!frame.command_line.has_value(), "empty backspace cancels");
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}}));
    editor.clipboard().hold(std::string("set fontsize=19"));
    frame = controller.apply_frame(app::PasteCommand{});
    expect(frame.command_line.has_value(), "paste keeps the command active");
    expect(frame.command_line.value_or(core::InputLineView{}).text == "set fontsize=19",
           "clipboard goes to Ex");
    editor.clipboard().hold(std::string("\nBAD"));
    frame = controller.apply_frame(app::PasteCommand{});
    expect(frame.command_message.has_value() && frame.lines.front().text == "body",
           "multiline paste is rejected");
    frame = controller.apply_frame(app::CancelCommand{});
    expect(!frame.command_line.has_value() && editor.settings().writes() == 0,
           "cancel does not save");
    expect(controller.vim_state().unnamed_register.value().text == saved_register,
           "command input preserves the register");
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'2'}}));
    frame = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}});
    expect(frame.command_line.value_or(core::InputLineView{}).text == ".,.+1",
           "counted Ex opens with the count's range, not as an uncounted command (#1526)");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'v'}}));
    frame = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}});
    expect(frame.command_line.value_or(core::InputLineView{}).text == "'<,'>" &&
               frame.vim_mode == core::VimMode::normal,
           "VISUAL : leaves VISUAL and opens the line with the visual range (#1526)");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
}
// タブの命令の名前と省略形と引数（ADR 0057 の決定 4）。省略は Vim 9.1 の実測（probe の節 F）。
[[nodiscard]] bool tab_request_is(std::string_view text, core::ExTabVerb verb,
                                  std::optional<std::size_t> number)
{
    const auto result = core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
    if (!result.has_value())
    {
        return false;
    }
    const auto &tab = result.value().tab;
    return tab.has_value() && tab.value().verb == verb && tab.value().number == number &&
           !result.value().settings.has_value() && !result.value().highlight.has_value() &&
           !result.value().incsearch.has_value();
}

[[nodiscard]] bool ex_fails_with(std::string_view text, core::ExFailure failure)
{
    const auto result = core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
    return !result.has_value() && result.error() == core::ExEvaluationFailure{failure};
}

// 番地の後ろに空白と数字の続く行（`:1 2resize 10`）。Vim は番地の後ろの空白を飛ばして足し算に
// 読む（#2019 で実測する別件）。ここでは、今の Nib がこの形を断る（答えを返さない）ことだけを縛り、
// どう読むかは縛らない（#2016 のレビュー 推奨 1）。
void verify_ex_spaced_ranges()
{
    for (const std::string_view text :
         {"1 2resize 10", "1 2tabnext", "1 2only", "1 2hardcopy", "1 2LspLog", "1 2version",
          "1 2syntax on", "1 2preview", "1 2buffers", "1 2grep x", "1 2w"})
    {
        expect(
            !core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark).has_value(),
            (std::string(text) + ": a number after the range and a space is refused").c_str());
    }
}

// 範囲つきの行（ADR 0022 の追補 #1526）。範囲を取らない命令は E481、範囲つきの形をまだ持たない
// 命令は unsupported、未知の命令は unknown のまま。範囲だけの `'<,'>` `.` `.,.+N` は受ける。
void verify_ex_ranges()
{
    for (const std::string_view text :
         {"'<,'>set so=2", "'<,'>colorscheme", "'<,'> set fontsize=12", "'<,'>noh",
          ".,.+2nohlsearch", "3set hlsearch", "'<,'>nmap a b", "'<,'>syntax on"})
    {
        expect(ex_fails_with(text, core::ExFailure::no_range_allowed),
               "a command that takes no range refuses one with E481");
    }
    expect(core::ex_failure_message(core::ExFailure::no_range_allowed).text() ==
               "E481: No range allowed",
           "E481 keeps Vim's number and words");
    for (const std::string_view text :
         {"'<,'>w", "'<,'>tabnext 2", "'<,'>only", "'<,'>hardcopy", "4tabnext", ".,.+x"})
    {
        expect(ex_fails_with(text, core::ExFailure::unsupported_argument),
               "ranges Nib does not run yet are closed failures");
    }
    // `:m` は #2193 から行を動かす命令なので、知らない命令は `zq` で見る。
    for (const std::string_view text : {"'<,'>foo", "'<,'>zq", "3zq", "'<,'>set bogus"})
    {
        expect(
            !core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark).has_value(),
            "a ranged command Nib does not know is refused");
    }
    const auto ranged_substitute =
        core::evaluate_ex("'<,'>s", core::default_editor_settings(), Appearance::dark);
    expect(ranged_substitute.has_value() && ranged_substitute.value().substitute.has_value(),
           "`:'<,'>s` repeats the substitute on the VISUAL lines (ADR 0168)");
}

// 範囲だけの行の要求の形（#2048）。値は番地の数と最後の番地の足しで、値が無いのは要求でない行。
std::optional<std::pair<std::size_t, std::int64_t>> below(std::string_view text)
{
    const auto result = core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
    if (!result.has_value())
    {
        return std::nullopt;
    }
    const auto &line = result.value().line;
    if (!line.has_value())
    {
        return std::nullopt;
    }
    const auto &addresses = line.value().range.addresses;
    return std::pair{addresses.size(), addresses.empty() ? 0 : addresses.back().offset};
}

// 範囲だけの行は番地の列の要求（#2048）。`'<,'>` だけの行は番地の無い要求。
void verify_ex_range_only_requests()
{
    expect(below("'<,'>") == std::optional{std::pair{std::size_t{0}, std::int64_t{0}}},
           "the VISUAL range alone keeps the caret (a request without addresses)");
    expect(below(".") == std::optional{std::pair{std::size_t{1}, std::int64_t{0}}} &&
               below(".,.+2") == std::optional{std::pair{std::size_t{2}, std::int64_t{2}}} &&
               below(".,.+99999999999999999999999") ==
                   std::optional{std::pair{std::size_t{2}, std::int64_t{1} << 62}},
           "the count range goes N lines below the caret");
    expect(below("'<,'>3") == std::optional{std::pair{std::size_t{2}, std::int64_t{3}}} &&
               below("'<,'>,") == std::optional{std::pair{std::size_t{3}, std::int64_t{0}}} &&
               below("1,5").has_value() && below("%").has_value() && below("'a").has_value(),
           "other range-only lines are line requests too");
}

constexpr std::string_view four_lines = "one\ntwo\nthree\nfour";

// VISUAL の `:` は VISUAL を抜けて `'<,'>` つきの入力行を開き、打った文字は本文に入らない
// （#1526・Vim の nv_colon → op_colon）。
void verify_ex_visual_range_refusal()
{
    Editing editor;
    open_vim_document(editor, std::string(four_lines));
    auto &controller = editor.controller();
    vim_replay(controller, "jlvj");
    const auto opened = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}});
    expect(opened.command_line.has_value() && opened.command_line.value().text == "'<,'>" &&
               opened.vim_mode == core::VimMode::normal && caret_at(opened, 2, 2),
           "VISUAL : leaves VISUAL at the start and opens the line with '<,'>");
    static_cast<void>(controller.apply_frame(app::CommandText{"set so=2"}));
    const auto refused = controller.apply_frame(app::SubmitCommand{});
    expect(whole_vim_body(controller) == four_lines && refused.command_message.has_value() &&
               refused.command_message.value().text() == "E481: No range allowed",
           "`:'<,'>set` is refused and the typed text never reaches the buffer");
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'x'}}));
    expect(whole_vim_body(controller) == "one\nto\nthree\nfour",
           "the next key is a NORMAL key at the selection start");
}

// 取消は NORMAL のまま（VISUAL へ戻らない）。回数の `3:` は `.,.+2` で、確定は範囲の最後の行。
void verify_ex_visual_range_cancel_and_count()
{
    Editing editor;
    open_vim_document(editor, std::string(four_lines));
    auto &controller = editor.controller();
    vim_replay(controller, "jlvj");
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}}));
    const auto cancelled = controller.apply_frame(app::CancelCommand{});
    expect(!cancelled.command_line.has_value() && cancelled.vim_mode == core::VimMode::normal &&
               caret_at(cancelled, 2, 2),
           "Esc on the line leaves NORMAL, not VISUAL");
    vim_replay(controller, "3");
    const auto counted = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}});
    expect(counted.command_line.has_value() && counted.command_line.value().text == ".,.+2",
           "a count before : opens the line with .,.+(count-1)");
    static_cast<void>(controller.apply_frame(app::SubmitCommand{}));
    expect(caret_at(controller.frame(), 4, 1), ":.,.+2 lands on the last line of the range");
}

// 範囲だけの行を窓の鍵の道で打つ（#2048・Vim の ex_range_without_command）。行き先は最後の番地の
// 行で、行に解けない番地は Vim の番号の報せで断り、キャレットは動かない。
void verify_ex_range_only_lines()
{
    Editing editor;
    open_vim_document(editor, std::string(four_lines));
    auto &controller = editor.controller();
    const auto typed = [&controller](std::string_view line)
    {
        static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}}));
        static_cast<void>(controller.apply_frame(app::CommandText{std::string(line)}));
        return controller.apply_frame(app::SubmitCommand{});
    };
    const auto message = [](const app::EditorFrame &frame)
    {
        return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                                 : std::string{};
    };
    expect(caret_at(typed("+2"), 3, 1) && caret_at(typed("-1"), 2, 1) &&
               caret_at(typed("1,3"), 3, 1) && caret_at(typed("3,1"), 1, 1) &&
               caret_at(typed("1 2"), 3, 1) && caret_at(typed("+99"), 4, 1) &&
               caret_at(typed("-3"), 1, 1) && caret_at(typed("%"), 4, 1),
           "a range-only line lands on the line of its last address");
    const auto unset = typed("'a");
    expect(caret_at(unset, 4, 1) && message(unset) == "E20: Mark not set",
           "a mark that is not set is refused with E20 and the caret stays");
    const auto negative = typed("-9");
    expect(caret_at(negative, 4, 1) && message(negative) == "E16: Invalid range",
           "a negative line is refused with E16 and the caret stays");
    vim_replay(controller, "ggjma");
    expect(caret_at(typed("$"), 4, 1) && caret_at(typed("'a"), 2, 1) &&
               caret_at(typed("'a+1"), 3, 1),
           "a mark and an offset from it are lines");
    vim_replay(controller, "ggd");
    const auto refused = typed("'b");
    expect(whole_vim_body(controller) == four_lines && message(refused) == "E20: Mark not set",
           "an operator waiting for a line that cannot be resolved is dropped");
    vim_replay(controller, "d");
    static_cast<void>(typed("+1"));
    expect(whole_vim_body(controller) == "two\nthree\nfour",
           "d:+1 deletes up to the start of the next line");
}

// オペレータ待ちの `:` を窓の鍵の道で打つ（#1549・Vim の nv_colon）。`d:` は空の入力行を開き、
// 入力行に打った文字は本文の鍵にならない。跳ばない命令は空の範囲（`d` は何も消さない）、跳ぶ
// 命令（`:3`）は移動、取消と失敗はオペレータを捨てて次の鍵は NORMAL の鍵になる。
void verify_ex_operator_colon_typed()
{
    for (const std::string_view command : {"set so=2", "noh", "foo", ""})
    {
        Editing editor;
        open_vim_document(editor, std::string(four_lines));
        auto &controller = editor.controller();
        vim_replay(controller, "jd");
        const auto opened = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}});
        expect(opened.command_line.has_value() && opened.command_line.value().text.empty() &&
                   opened.vim_mode == core::VimMode::normal,
               "d: opens an empty input line");
        static_cast<void>(controller.apply_frame(app::CommandText{std::string(command)}));
        const auto submitted = controller.apply_frame(app::SubmitCommand{});
        expect(!submitted.command_line.has_value() && whole_vim_body(controller) == four_lines &&
                   submitted.vim_mode == core::VimMode::normal,
               "a command that does not jump deletes nothing and the typed text stays out of the "
               "buffer");
        static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'x'}}));
        expect(whole_vim_body(controller) == "one\nwo\nthree\nfour",
               "the operator is closed: the next key is a NORMAL key");
    }
}

// `d:3` は行への移動で、`c:` の空の範囲は INSERT へ入る。Esc と空の行の Backspace はオペレータごと
// 取り消す（#1549）。
void verify_ex_operator_colon_motion_and_cancel()
{
    {
        Editing editor;
        open_vim_document(editor, std::string(four_lines));
        auto &controller = editor.controller();
        vim_replay(controller, "jd:");
        static_cast<void>(controller.apply_frame(app::CommandText{"3"}));
        static_cast<void>(controller.apply_frame(app::SubmitCommand{}));
        expect(whole_vim_body(controller) == "one\nthree\nfour" &&
                   caret_at(controller.frame(), 2, 1),
               "d:3 deletes up to the line as an exclusive motion that turns linewise");
    }
    {
        Editing editor;
        open_vim_document(editor, std::string(four_lines));
        auto &controller = editor.controller();
        vim_replay(controller, "jc:");
        static_cast<void>(controller.apply_frame(app::CommandText{"set so=2"}));
        const auto changed = controller.apply_frame(app::SubmitCommand{});
        expect(changed.vim_mode == core::VimMode::insert &&
                   whole_vim_body(controller) == four_lines,
               "c: with a command that does not jump enters INSERT on the empty range");
    }
    for (const bool escape : {true, false})
    {
        Editing editor;
        open_vim_document(editor, std::string(four_lines));
        auto &controller = editor.controller();
        vim_replay(controller, "jd:");
        const auto cancelled =
            escape ? controller.apply_frame(app::CancelCommand{})
                   : controller.apply_frame(app::EditCommand{core::CommandEdit::backspace});
        expect(!cancelled.command_line.has_value() && cancelled.vim_mode == core::VimMode::normal,
               "Esc and Backspace on the empty line close the input line");
        static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'x'}}));
        expect(whole_vim_body(controller) == "one\nwo\nthree\nfour",
               "cancelling drops the operator: x deletes one character");
    }
}

// 命令の要求が後で断った（`:tabnext 9`）ときは失敗と同じに、窓が後で行う要求（最後のタブの
// `:tabclose`）は要求を出して、オペレータを捨てる（#1549 の M1・Vim の did_emsg の clearopbeep）。
// `c` は INSERT に入らず、次に打った `x` は NORMAL の鍵。
void verify_ex_operator_colon_refused_request()
{
    for (const std::string_view command : {"tabnext 9", "tabclose"})
    {
        Editing editor;
        open_vim_document(editor, std::string(four_lines));
        auto &controller = editor.controller();
        vim_replay(controller, "jc:");
        static_cast<void>(controller.apply_frame(app::CommandText{std::string(command)}));
        const auto refused = controller.apply_frame(app::SubmitCommand{});
        expect(refused.vim_mode == core::VimMode::normal,
               "a refused or deferred request drops the operator instead of entering INSERT");
        static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'x'}}));
        expect(whole_vim_body(controller) == "one\nwo\nthree\nfour",
               "the next x is a NORMAL key, not text typed into the buffer");
    }
}

// `d:` の入力行が確定の外で閉じるか別の面に置き換わったら、保留のオペレータを捨てる（#1549 の
// M2）。 Ctrl+P の面・タブの一覧・クリック・タブの切り替えと、`d/` の
// Ctrl+P（前からの穴）。どれも後の `j` は 1 行下へ動くだけで、本文は変わらない。
void verify_ex_operator_colon_replaced_line()
{
    const auto check = [](std::string_view opener, auto &&leave, const char *label)
    {
        Editing editor;
        open_vim_document(editor, std::string(four_lines));
        auto &controller = editor.controller();
        vim_replay(controller, "jd");
        vim_replay(controller, opener);
        leave(controller);
        static_cast<void>(controller.apply_frame(app::CancelCommand{}));
        static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'j'}}));
        expect(whole_vim_body(controller) == four_lines, label);
    };
    const auto palette = [](app::EditorController &controller)
    { static_cast<void>(controller.apply_frame(app::OpenCommandPalette{})); };
    const auto tab_list = [](app::EditorController &controller)
    { static_cast<void>(controller.apply_frame(app::OpenTabList{})); };
    const auto click = [](app::EditorController &controller)
    {
        static_cast<void>(controller.apply_frame(app::CancelCommand{}));
        static_cast<void>(controller.apply_frame(
            app::PlaceCaret{core::TextPosition{core::LineNumber{1}, core::Column{1}},
                            core::SelectionAnchoring::collapse}));
    };
    check(":", palette, "Ctrl+P over d: drops the operator");
    check(":", tab_list, "the tab list over d: drops the operator");
    check(":", click, "a click on the text drops the operator");
    check("/", palette, "Ctrl+P over d/ drops the operator");

    Editing editor;
    open_vim_document(editor, std::string(four_lines));
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(app::NewTab{}));
    static_cast<void>(controller.apply_frame(app::SwitchTab{0}));
    vim_replay(controller, "jd:");
    static_cast<void>(controller.apply_frame(app::SwitchTab{1}));
    static_cast<void>(controller.apply_frame(app::SwitchTab{0}));
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U'j'}}));
    expect(whole_vim_body(controller) == four_lines,
           "switching tabs while d: is open drops the operator");
}

// frame に載った選択の区間の写し（本文の行と格子の画面行・#1572）。選択の無い行は書かない。
[[nodiscard]] std::string drawn_selection(const app::EditorFrame &frame)
{
    std::string out;
    for (const auto &line : frame.lines)
    {
        if (line.selection.presence == core::SelectionPresence::present)
        {
            out += "L" + std::to_string(line.number.value) + ":" +
                   std::to_string(line.selection.begin.value) + "-" +
                   std::to_string(line.selection.end.value) + ";";
        }
    }
    for (const auto &row : frame.grid)
    {
        if (row.selection.has_value())
        {
            out += "G" + std::to_string(row.number.value) + "." + std::to_string(row.row) + ":" +
                   std::to_string(row.selection.value().begin) + "-" +
                   std::to_string(row.selection.value().end) + (row.newline_selected ? "+" : "") +
                   ";";
        }
    }
    return out;
}

// 1 升 10 画素（ScriptedTextLayouts）で 8 升の幅。200 字の行は折り返して 25 画面行になる。
constexpr core::TextViewGeometry narrow_geometry{85, 20, 96};

// VISUAL の選択を作ってから `:` を打ち、VISUAL の frame と入力行の frame の選択の区間を返す。
[[nodiscard]] std::pair<std::string, std::string>
colon_over_visual(app::EditorController &controller, std::string_view keys)
{
    vim_replay(controller, keys);
    const auto visual = drawn_selection(controller.frame());
    const auto opened = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}});
    expect(opened.command_line.has_value() && opened.command_line.value().text == "'<,'>" &&
               opened.vim_mode == VimMode::normal,
           "VISUAL : opens the '<,'> line in NORMAL (#1526)");
    return {visual, drawn_selection(opened)};
}

// VISUAL・行単位・矩形・折り返す行・格子から開いた `:` の入力行の間、frame は VISUAL のときと
// 同じ選択の区間を載せる（#1572）。入力行を書き換えても残り、閉じたら消える。
void verify_ex_visual_range_keeps_selection()
{
    const auto check = [](std::string_view keys, bool narrow, bool grid, const char *label)
    {
        Editing editor;
        open_vim_document(editor,
                          narrow ? std::string(200, 'a') + "\nb\n" : std::string(four_lines));
        auto &controller = editor.controller();
        if (narrow)
        {
            static_cast<void>(controller.apply_frame(VisibleLines{3, narrow_geometry}));
        }
        if (grid)
        {
            static_cast<void>(controller.apply_frame(app::SelectDisplay{core::DisplayForm::grid}));
        }
        expect(drawn_selection(controller.frame()).empty(), "NORMAL draws no selection");
        const auto [visual, opened] = colon_over_visual(controller, keys);
        expect(!visual.empty() && opened == visual, label);
        static_cast<void>(controller.apply_frame(app::CommandText{"s/a/b/"}));
        expect(drawn_selection(controller.frame()) == visual,
               "typing on the line keeps the previous selection drawn (#1572)");
        static_cast<void>(controller.apply_frame(app::CancelCommand{}));
        expect(drawn_selection(controller.frame()).empty(),
               "the selection is gone once the line closes (#1572)");
    };
    check("jlvj", false, false, "v : keeps the characterwise selection drawn (#1572)");
    check("jlVj", false, false, "V : keeps the linewise selection drawn (#1572)");
    check("jl<C-v>jl", false, false, "<C-v> : keeps the block drawn row by row (#1572)");
    check("jl<C-v>j$", false, false, "<C-v>$ : keeps the ragged block drawn (#1572)");
    check("3lv12l", true, false, "a wrapped line keeps the selection drawn (#1572)");
    check("3lv20l", true, true, "grid rows keep the selection drawn (#1572)");
    check("3lV", true, true, "grid rows keep the linewise selection drawn (#1572)");
}

// 入力行を閉じる 1 つの道で選択の区間が消え、閉じた後に戻らないか。タブ 1 にも別の前の選択（1〜3
// 行目）を置き、タブ 1 にいる間の frame がそれを描かないことも見る（#1583 L2）。
void check_selection_closes(const std::function<void(app::EditorController &)> &leave,
                            const char *label)
{
    Editing editor;
    open_vim_document(editor, std::string(four_lines));
    auto &controller = editor.controller();
    editor.files().hold_at("C:\\work\\other.txt", Bytes{std::string(four_lines)});
    static_cast<void>(controller.apply_frame(
        app::OpenDocument{core::FilePath::parse("C:\\work\\other.txt").value()}));
    vim_replay(controller, "vjjy");
    static_cast<void>(controller.apply_frame(app::SwitchTab{0}));
    const auto [visual, opened] = colon_over_visual(controller, "jlvj");
    expect(!opened.empty() && opened == visual, "the line opens with the selection drawn");
    leave(controller);
    expect(drawn_selection(controller.frame()).empty(), label);
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    expect(drawn_selection(controller.frame()).empty(), label);
}

// 入力行が閉じる道のどれでも選択の区間は消え、閉じた後に戻らない（#1572）。
void verify_ex_visual_range_selection_closes()
{
    const auto check = check_selection_closes;
    check([](app::EditorController &controller)
          { static_cast<void>(controller.apply_frame(app::SubmitCommand{})); },
          "Enter on '<,'> drops the drawn selection");
    check([](app::EditorController &controller)
          { static_cast<void>(controller.apply_frame(app::CancelCommand{})); },
          "Esc drops the drawn selection");
    check(
        [](app::EditorController &controller)
        {
            for (std::size_t typed = 0; typed <= std::string_view{"'<,'>"}.size(); ++typed)
            {
                static_cast<void>(
                    controller.apply_frame(app::EditCommand{core::CommandEdit::backspace}));
            }
        },
        "Backspace on the empty line drops the drawn selection");
    check([](app::EditorController &controller)
          { static_cast<void>(controller.apply_frame(app::OpenCommandPalette{})); },
          "Ctrl+P over the line drops the drawn selection");
    check([](app::EditorController &controller)
          { static_cast<void>(controller.apply_frame(app::OpenTabList{})); },
          "the tab list over the line drops the drawn selection");
    // ui は本文のクリックの前に CancelCommand を送る（EditorWindowPointer.cpp の順を写したもの）
    // ので、この形は Esc と同じ道を通る。
    check(
        [](app::EditorController &controller)
        {
            static_cast<void>(controller.apply_frame(app::CancelCommand{}));
            static_cast<void>(controller.apply_frame(
                app::PlaceCaret{core::TextPosition{core::LineNumber{1}, core::Column{1}},
                                core::SelectionAnchoring::collapse}));
        },
        "a click drops the drawn selection");
    check(
        [](app::EditorController &controller)
        {
            static_cast<void>(controller.apply_frame(app::SwitchTab{1}));
            static_cast<void>(controller.apply_frame(app::SwitchTab{0}));
        },
        "switching tabs drops the drawn selection");
    check([](app::EditorController &controller)
          { static_cast<void>(controller.apply_frame(SelectEditMode{EditMode::ordinary})); },
          "leaving Vim drops the drawn selection");
}

// タブ 1 にいる間の frame・Ctrl+Tab の歩き・アクティブなタブを閉じる道でも消える（読みでは全部
// leave_document で倒れる・#1583 L2）。
void verify_ex_visual_range_selection_leaves_tab()
{
    const auto check = check_selection_closes;
    check([](app::EditorController &controller)
          { static_cast<void>(controller.apply_frame(app::SwitchTab{1})); },
          "the frame on the other tab draws neither selection (#1583)");
    check(
        [](app::EditorController &controller)
        {
            static_cast<void>(controller.apply_frame(app::WalkRecentTab{core::TabStep::next}));
            expect(drawn_selection(controller.frame()).empty(),
                   "the frame while walking tabs draws no selection (#1583)");
            static_cast<void>(controller.apply_frame(app::SettleRecentTab{}));
        },
        "Ctrl+Tab drops the drawn selection (#1583)");
    check([](app::EditorController &controller)
          { static_cast<void>(controller.apply_frame(app::CloseTab{0})); },
          "closing the active tab drops the drawn selection (#1583)");
}

// NORMAL の `:` と `d:` は前の選択があっても描かない。`:'<,'>s` を確定した後も描かない（#1572）。
void verify_ex_visual_range_selection_only_from_visual()
{
    Editing editor;
    open_vim_document(editor, std::string(four_lines));
    auto &controller = editor.controller();
    vim_replay(controller, "jlvjy");
    expect(controller.vim_state().mode == VimMode::normal,
           "the previous selection is remembered in NORMAL");
    auto frame = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}});
    expect(frame.command_line.has_value() && drawn_selection(frame).empty(),
           "NORMAL : does not draw the previous selection (#1572)");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    vim_replay(controller, "d");
    frame = controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}});
    expect(frame.command_line.has_value() && drawn_selection(frame).empty(),
           "d: does not draw the previous selection (#1572)");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    vim_replay(controller, "ggVj");
    static_cast<void>(controller.apply_frame(app::VimKeyPress{core::VimCharacter{U':'}}));
    static_cast<void>(controller.apply_frame(app::CommandText{"s/o/0/g"}));
    frame = controller.apply_frame(app::SubmitCommand{});
    expect(whole_vim_body(controller) == "0ne\ntw0\nthree\nfour" &&
               drawn_selection(controller.frame()).empty() && drawn_selection(frame).empty(),
           "`:'<,'>s` replaces the lines and leaves no drawn selection (#1572)");
    vim_replay(controller, "gv");
    expect(controller.vim_state().mode == VimMode::visual_line &&
               !drawn_selection(controller.frame()).empty(),
           "gv still reselects the previous selection through the shared conversion");
}

void verify_ex_tab_names()
{
    using core::ExTabVerb;
    using Row = std::pair<std::string_view, ExTabVerb>;
    const std::array<Row, 17> names{{{"tabn", ExTabVerb::next},
                                     {"tabne", ExTabVerb::next},
                                     {"tabnex", ExTabVerb::next},
                                     {"tabnext", ExTabVerb::next},
                                     {"tabp", ExTabVerb::previous},
                                     {"tabpr", ExTabVerb::previous},
                                     {"tabprev", ExTabVerb::previous},
                                     {"tabprevious", ExTabVerb::previous},
                                     {"tabN", ExTabVerb::previous},
                                     {"tabNe", ExTabVerb::previous},
                                     {"tabNext", ExTabVerb::previous},
                                     {"tabc", ExTabVerb::close},
                                     {"tabcl", ExTabVerb::close},
                                     {"tabclose", ExTabVerb::close},
                                     {"tabnew", ExTabVerb::open},
                                     {"tabs", ExTabVerb::list},
                                     {"  tabs  ", ExTabVerb::list}}};
    for (const auto &[text, verb] : names)
    {
        expect(tab_request_is(text, verb, std::nullopt),
               "a tab command name and its abbreviations name one verb");
    }
    for (const std::string_view text :
         {"tab", "tabf", "tabnexts", "tabnewx", "Tabnext", "tabpreviouss"})
    {
        expect(ex_fails_with(text, core::ExFailure::unknown_command),
               "names outside the table stay unknown commands");
    }
}

void verify_ex_tab_arguments()
{
    using core::ExTabVerb;
    expect(tab_request_is("tabnext 2", ExTabVerb::next, 2) &&
               tab_request_is("tabn 9", ExTabVerb::next, 9) &&
               tab_request_is("tabnext 0", ExTabVerb::next, 0) &&
               tab_request_is("tabprevious 4", ExTabVerb::previous, 4) &&
               tab_request_is("tabN 1", ExTabVerb::previous, 1),
           "tabnext and tabprevious take one decimal number and leave its range to the caller");
    for (const std::string_view text :
         {"tabnext +1", "tabnext -1", "tabnext $", "4tabnext", "2tabnew", "tabnext!", "tabclose!",
          "tabclose 2", "tabs 1", "tabnext 1 2", "tabnext x", "tabnext 99999999999999999999999"})
    {
        expect(ex_fails_with(text, core::ExFailure::unsupported_argument),
               "forms Vim accepts but Nib does not yet are unsupported");
    }
    const auto result =
        core::evaluate_ex("tabnext +1", core::default_editor_settings(), Appearance::dark);
    expect(!result.has_value() && core::ex_failure_message(result.error(), " tabnext +1 ").text() ==
                                      "Not supported: tabnext +1",
           "the unsupported message names the input without a Vim error number");
    expect(
        core::ex_failure_message(core::ExEvaluationFailure{core::ExFailure::unknown_command}, "tab")
                .text() == "Unknown command",
        "other failures keep their own message");
    expect(core::ex_failure_message(core::ExFailure::unsupported_argument).text() ==
               "Not supported",
           "the bare message has no input");
}

// `:set clipboard=` の値（ADR 0051 の追補（#848）の決定 A）。`unnamed` と `unnamedplus` の `,`
// 区切りの組はオン、空はオフ。設定には載せず、表示は Vim の `:set clipboard?` と同じ形。
[[nodiscard]] bool clipboard_set_to(std::string_view text, core::ExClipboardRequest request)
{
    const auto result = core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
    if (!result.has_value())
    {
        return false;
    }
    const auto &value = result.value();
    return value.clipboard == std::optional<core::ExClipboardRequest>{request} &&
           !value.settings.has_value() && !value.highlight.has_value() &&
           !value.incsearch.has_value();
}

void verify_ex_clipboard_option()
{
    for (const std::string_view text :
         {"set clipboard=unnamed", "set clipboard=unnamedplus", "set clipboard=unnamed,unnamedplus",
          "set clipboard=unnamedplus,unnamed"})
    {
        expect(clipboard_set_to(text, core::ExClipboardRequest::enable),
               "unnamed and unnamedplus turn the sync on");
    }
    expect(clipboard_set_to("set clipboard=", core::ExClipboardRequest::disable),
           "an empty clipboard= turns the sync off");
    expect(clipboard_set_to("set clipboard?", core::ExClipboardRequest::show),
           "clipboard? asks for the current value");
    for (const std::string_view text :
         {"set clipboard=foo", "set clipboard=exclude:cons", "set clipboard=unnamed,",
          "set clipboard=,unnamed", "set clipboard=unnamed,html", "set noclipboard"})
    {
        expect(ex_fails_with(text, core::ExFailure::unsupported_argument),
               "other clipboard values are not supported");
    }
    const auto other =
        core::evaluate_ex("set hlsearch", core::default_editor_settings(), Appearance::dark);
    expect(other.has_value() && !other.value().clipboard.has_value(),
           "other options leave the clipboard sync alone");
}

// Ex の答えの settings（無ければ既定）と文言。
core::EditorSettings
settings_of(const std::expected<core::ExResult, core::ExEvaluationFailure> &result)
{
    return result.has_value() ? result.value().settings.value_or(core::default_editor_settings())
                              : core::default_editor_settings();
}

bool carries_settings(const std::expected<core::ExResult, core::ExEvaluationFailure> &result)
{
    return result.has_value() && result.value().settings.has_value();
}

std::string_view message_of(const std::expected<core::ExResult, core::ExEvaluationFailure> &result)
{
    return result.has_value() ? result.value().message.text() : std::string_view{};
}

// エクスプローラーの表示（ADR 0162 の決定 7）。`explorer` は保存する設定で settings に載り、問いは
// settings を空のまま返す。
void verify_ex_explorer_switch()
{
    const auto defaults = core::default_editor_settings();
    const auto shown = core::evaluate_ex("set explorer", defaults, Appearance::dark);
    expect(carries_settings(shown) && settings_of(shown).explorer &&
               message_of(shown) == "explorer=on",
           "set explorer shows the panel through the saved settings");
    auto on = defaults;
    on.explorer = true;
    const auto hidden = core::evaluate_ex("set noexplorer", on, Appearance::dark);
    expect(carries_settings(hidden) && !settings_of(hidden).explorer &&
               message_of(hidden) == "explorer=off",
           "set noexplorer hides the panel");
    const auto asked = core::evaluate_ex("set explorer?", on, Appearance::dark);
    expect(asked.has_value() && !carries_settings(asked) && message_of(asked) == "explorer=on",
           "explorer? tells the current value without changing settings");
    const auto other = core::evaluate_ex("set wrap", defaults, Appearance::dark);
    expect(other.has_value() && !other.value().root.has_value(),
           "other options carry no root request");
}

// 検索の大小（#1041）。`ic` `scs` と長い名前・`no` の形は保存する設定に載り、問いは settings を
// 空のまま今の値を `ignorecase=on` の形で返す。
void verify_ex_search_case()
{
    const auto defaults = core::default_editor_settings();
    expect(!defaults.ignorecase && !defaults.smartcase &&
               core::search_case(defaults) == core::VimPatternCase::sensitive,
           "both options are off by default like Vim");
    for (const auto text : {"set ic", "set ignorecase"})
    {
        const auto on = core::evaluate_ex(text, defaults, Appearance::dark);
        expect(carries_settings(on) && settings_of(on).ignorecase && !settings_of(on).smartcase &&
                   message_of(on) == "ignorecase=on",
               "set ic and set ignorecase turn ignorecase on through the saved settings");
    }
    auto ignoring = defaults;
    ignoring.ignorecase = true;
    expect(core::search_case(ignoring) == core::VimPatternCase::ignore,
           "ignorecase alone ignores the case");
    for (const auto text : {"set noic", "set noignorecase"})
    {
        const auto off = core::evaluate_ex(text, ignoring, Appearance::dark);
        expect(carries_settings(off) && !settings_of(off).ignorecase &&
                   message_of(off) == "ignorecase=off",
               "set noic turns it off");
    }
    for (const auto text : {"set ic?", "set ignorecase?"})
    {
        const auto asked = core::evaluate_ex(text, ignoring, Appearance::dark);
        expect(asked.has_value() && !carries_settings(asked) &&
                   message_of(asked) == "ignorecase=on",
               "ic? tells the current value without changing settings");
    }
}

// `scs` の 3 つと、ほかの綴りの拒否（#1041）。
void verify_ex_smartcase()
{
    const auto defaults = core::default_editor_settings();
    auto ignoring = defaults;
    ignoring.ignorecase = true;
    for (const auto text : {"set scs", "set smartcase"})
    {
        const auto on = core::evaluate_ex(text, ignoring, Appearance::dark);
        expect(carries_settings(on) && settings_of(on).smartcase && settings_of(on).ignorecase &&
                   message_of(on) == "smartcase=on" &&
                   core::search_case(settings_of(on)) == core::VimPatternCase::smart,
               "set scs turns smartcase on and keeps ignorecase");
    }
    auto smart_alone = defaults;
    smart_alone.smartcase = true;
    expect(core::search_case(smart_alone) == core::VimPatternCase::sensitive,
           "smartcase without ignorecase keeps the case like Vim");
    const auto asked = core::evaluate_ex("set scs?", smart_alone, Appearance::dark);
    expect(asked.has_value() && !carries_settings(asked) && message_of(asked) == "smartcase=on",
           "scs? tells the current value");
    const auto off = core::evaluate_ex("set nosmartcase", smart_alone, Appearance::dark);
    expect(carries_settings(off) && !settings_of(off).smartcase &&
               message_of(off) == "smartcase=off",
           "set nosmartcase turns it off");
    // `ic!` `invic` は反転、`noic?` は問いとして受ける（#1525・#1561・verify_ex_set_toggle）。
    for (const auto text : {"set icase", "set ignorecas"})
    {
        const auto refused = core::evaluate_ex(text, defaults, Appearance::dark);
        expect(!refused.has_value(), "other spellings are refused");
    }
}

// 行番号の相対表示（#1041）。`rnu` と長い名前・`no` の形は保存する設定に載り、問いは settings を
// 空のまま返す。
void verify_ex_relativenumber()
{
    const auto defaults = core::default_editor_settings();
    expect(!defaults.relativenumber && defaults.scrolloff == 0,
           "relativenumber is off and scrolloff is 0 by default like Vim");
    for (const auto text : {"set rnu", "set relativenumber"})
    {
        const auto on = core::evaluate_ex(text, defaults, Appearance::dark);
        expect(carries_settings(on) && settings_of(on).relativenumber &&
                   message_of(on) == "relativenumber=on",
               "set rnu turns relativenumber on through the saved settings");
    }
    auto relative = defaults;
    relative.relativenumber = true;
    for (const auto text : {"set nornu", "set norelativenumber"})
    {
        const auto off = core::evaluate_ex(text, relative, Appearance::dark);
        expect(carries_settings(off) && !settings_of(off).relativenumber &&
                   message_of(off) == "relativenumber=off",
               "set nornu turns it off");
    }
    const auto asked = core::evaluate_ex("set rnu?", relative, Appearance::dark);
    expect(asked.has_value() && !carries_settings(asked) &&
               message_of(asked) == "relativenumber=on",
           "rnu? tells the current value without changing settings");
    // `rnu!` は反転、`nornu?` は問いとして受ける（#1525・#1561・verify_ex_set_toggle）。
    for (const auto text : {"set rn", "set rnux"})
    {
        expect(!core::evaluate_ex(text, defaults, Appearance::dark).has_value(),
               "other spellings of relativenumber are refused");
    }
}

// `^=` は掛け算（Vim の OP_PREPENDING）。0 を掛けると 0、32 ビットの long を超える答えと `+=` の
// あふれは E474 と同じ失敗（#1561・#2013）。
void verify_ex_scrolloff_operations()
{
    auto margin = core::default_editor_settings();
    margin.scrolloff = 7;
    const auto zero = core::evaluate_ex("set so^=0", margin, Appearance::dark);
    const auto twice = core::evaluate_ex("set so^=2", margin, Appearance::dark);
    expect(carries_settings(zero) && settings_of(zero).scrolloff == 0 && carries_settings(twice) &&
               settings_of(twice).scrolloff == 14,
           "^= multiplies the current margin");
    for (const auto text : {"set so^=2147483647", "set so+=2147483647"})
    {
        const auto refused = core::evaluate_ex(text, margin, Appearance::dark);
        expect(!refused.has_value() && std::holds_alternative<core::ExFailure>(refused.error()) &&
                   std::get<core::ExFailure>(refused.error()) == core::ExFailure::invalid_argument,
               "an answer past the 32-bit long is an invalid argument");
    }
}

// 数の書き方は Vim の vim_str2nr（`010` は 8 進・`08` は 10 進・`0x10` は 16 進・実測・#1561）。
void verify_ex_scrolloff_numbers()
{
    const auto defaults = core::default_editor_settings();
    // `0X` `0b` `0B` と 9 を含む `09`（10 進）も同じ vim_str2nr（#2013）。
    for (const auto &[text, value] :
         std::array<std::pair<std::string_view, std::size_t>, 8>{{{"set so=010", 8},
                                                                  {"set so=08", 8},
                                                                  {"set so=0x10", 16},
                                                                  {"set so:3", 3},
                                                                  {"set so=0X10", 16},
                                                                  {"set so=0b11", 3},
                                                                  {"set so=0B11", 3},
                                                                  {"set so=09", 9}}})
    {
        const auto read = core::evaluate_ex(text, defaults, Appearance::dark);
        expect(carries_settings(read) && settings_of(read).scrolloff == value,
               (std::string(text) + " reads the number the Vim way").c_str());
    }
    for (const auto text : {"set so=-1", "set so=", "set so=3x", "set so=x", "set so=2147483648"})
    {
        const auto refused = core::evaluate_ex(text, defaults, Appearance::dark);
        expect(!refused.has_value() && std::holds_alternative<core::ExFailure>(refused.error()) &&
                   std::get<core::ExFailure>(refused.error()) == core::ExFailure::invalid_argument,
               "a negative or non-decimal margin is an invalid argument");
    }
    verify_ex_scrolloff_operations();
}

// 追従の余白（#1041）。`so=N` は 0〜999 を置き、`so?` と名前だけの `so` は問い。
void verify_ex_scrolloff()
{
    verify_ex_scrolloff_numbers();
    const auto defaults = core::default_editor_settings();
    for (const auto text : {"set so=5", "set scrolloff=5"})
    {
        const auto set = core::evaluate_ex(text, defaults, Appearance::dark);
        expect(carries_settings(set) && settings_of(set).scrolloff == 5 &&
                   message_of(set) == "scrolloff=5",
               "set so=5 stores the margin through the saved settings");
    }
    const auto widest = core::evaluate_ex("set so=999", defaults, Appearance::dark);
    expect(carries_settings(widest) && settings_of(widest).scrolloff == 999,
           "999 is the largest stored margin");
    auto margin = defaults;
    margin.scrolloff = 7;
    for (const auto text : {"set so?", "set so", "set scrolloff?", "set scrolloff"})
    {
        const auto asked = core::evaluate_ex(text, margin, Appearance::dark);
        expect(asked.has_value() && !carries_settings(asked) && message_of(asked) == "scrolloff=7",
               "so? and so tell the current margin without changing settings");
    }
    // Vim 9.1 は 999 を超える値も受け、画面の半分で切り詰める（#1561）。保存は上限に畳む。
    const auto wider = core::evaluate_ex("set so=1000", defaults, Appearance::dark);
    expect(carries_settings(wider) && settings_of(wider).scrolloff == 999 &&
               message_of(wider) == "scrolloff=999",
           "a margin above 999 is stored as 999");
    expect(core::scrolloff_of("0") == std::optional<std::size_t>{0} &&
               core::scrolloff_of("42") == std::optional<std::size_t>{42} &&
               !core::scrolloff_of("4a").has_value(),
           "the one scrolloff reader is shared by Ex and the settings codec");
}

// `:set {name}&`（`&vim` `&vi`）と `{name}!` `no{name}!` `inv{name}`（#1525・Vim 9.1 の実測）。
// 既定値は保存する設定の正本 default_editor_settings と、検索の強調・incsearch の既定。数の
// option の `!`（E488）・`inv`（E474）・`no{num}&`（E474）・`invno{bool}`（E518）・`{name}!?`
// `{name}&?`（E488）は断る。文書の値（filetype など）の `&` はまだ受けない（残る違い）。hlsearch・
// incsearch の反転と短い名前の `hls&` `is&` は Vim の状態（ExWindowState）の今の値と初期値から
// 引く（レビュー V-1552 の L4・Vim 9.1 の実測 D:/NeNeNib/scripts/20261112/c10b/h.vim: `hls!`
// `invhls` `nohls!` `is!` `invis` `nois!` はどれも反転、`hls&` `is&` は既定値へ）。
core::EditorSettings changed_from_defaults()
{
    auto changed = core::default_editor_settings();
    changed.scrolloff = 5;
    changed.wrapping = core::LineWrapping::no_wrap;
    changed.guide = core::GuideVisibility::hidden;
    changed.ignorecase = true;
    changed.relativenumber = true;
    changed.explorer = true;
    changed.font_size = core::FontSize::parse("20").value();
    return changed;
}

void verify_ex_set_default()
{
    const auto defaults = core::default_editor_settings();
    const auto changed = changed_from_defaults();
    for (const auto text : {"set so&", "set so&vim", "set so&vi", "set scrolloff&"})
    {
        const auto reset = core::evaluate_ex(text, changed, Appearance::dark);
        expect(carries_settings(reset) && settings_of(reset).scrolloff == defaults.scrolloff &&
                   message_of(reset) == "scrolloff=0",
               "so& puts the margin back to the default");
    }
    const auto wrap = core::evaluate_ex("set wrap&", changed, Appearance::dark);
    expect(carries_settings(wrap) && settings_of(wrap).wrapping == defaults.wrapping,
           "wrap& puts wrapping back to the default");
    const auto guide = core::evaluate_ex("set guide&", changed, Appearance::dark);
    expect(carries_settings(guide) && settings_of(guide).guide == defaults.guide,
           "guide& puts the guide back to the default");
    const auto ic = core::evaluate_ex("set ic&", changed, Appearance::dark);
    expect(carries_settings(ic) && !settings_of(ic).ignorecase, "ic& turns ignorecase off");
}

void verify_ex_set_default_values()
{
    const auto defaults = core::default_editor_settings();
    const auto changed = changed_from_defaults();
    const auto font = core::evaluate_ex("set fontsize&", changed, Appearance::dark);
    expect(carries_settings(font) &&
               settings_of(font).font_size.points() == defaults.font_size.points() &&
               message_of(font) == "fontsize=13.5",
           "fontsize& puts the size back to the default");
    const auto family = core::evaluate_ex("set guifont&", changed, Appearance::dark);
    expect(carries_settings(family) &&
               settings_of(family).font_family.text() == defaults.font_family.text() &&
               settings_of(family).font_size.points() == defaults.font_size.points(),
           "guifont& puts the family and the size back to the default");
    const auto highlight = core::evaluate_ex("set hlsearch&", changed, Appearance::dark);
    expect(highlight.has_value() &&
               highlight.value().highlight == std::optional{core::vim_default_highlight},
           "hlsearch& asks for the default highlight");
    const auto incsearch = core::evaluate_ex("set incsearch&", changed, Appearance::dark);
    expect(incsearch.has_value() &&
               incsearch.value().incsearch == std::optional{core::vim_default_incsearch},
           "incsearch& asks for the default incsearch");
    const core::ExWindowState cleared{Appearance::dark, core::VimSearchHighlight::off, false};
    const auto hls = core::evaluate_ex("set hls&", changed, cleared);
    expect(hls.has_value() && hls.value().highlight == std::optional{core::vim_default_highlight},
           "hls& asks for the default highlight");
    const auto is = core::evaluate_ex("set is&", changed, cleared);
    expect(is.has_value() && is.value().incsearch == std::optional{core::vim_default_incsearch},
           "is& asks for the default incsearch");
    const auto clipboard = core::evaluate_ex("set clipboard&", changed, Appearance::dark);
    expect(clipboard.has_value() &&
               clipboard.value().clipboard == std::optional{core::ExClipboardRequest::disable},
           "clipboard& turns the clipboard sync off");
    const auto lsp = core::evaluate_ex("set lsp!", defaults, Appearance::dark);
    expect(lsp.has_value() && lsp.value().lsp == std::optional{core::ExLspRequest::enable},
           "lsp! turns the off language server on");
}

// hlsearch と incsearch の反転は Vim の状態の今の値から（`:noh` の後の suspended も立っている）。
void verify_ex_set_search_toggle()
{
    const auto defaults = core::default_editor_settings();
    using core::VimSearchHighlight;
    for (const auto text : {"set hls!", "set invhls", "set nohls!", "set hlsearch!",
                            "set invhlsearch", "set nohlsearch!"})
    {
        for (const auto current : {VimSearchHighlight::on, VimSearchHighlight::suspended})
        {
            const auto off = core::evaluate_ex(
                text, defaults, core::ExWindowState{Appearance::dark, current, true});
            expect(off.has_value() &&
                       off.value().highlight == std::optional{VimSearchHighlight::off},
                   (std::string(text) + " turns a set hlsearch off").c_str());
        }
        const auto on = core::evaluate_ex(
            text, defaults, core::ExWindowState{Appearance::dark, VimSearchHighlight::off, true});
        expect(on.has_value() && on.value().highlight == std::optional{VimSearchHighlight::on},
               (std::string(text) + " turns hlsearch on").c_str());
    }
    for (const auto text : {"set is!", "set invis", "set nois!", "set incsearch!"})
    {
        const auto off = core::evaluate_ex(
            text, defaults, core::ExWindowState{Appearance::dark, VimSearchHighlight::on, true});
        const auto on = core::evaluate_ex(
            text, defaults, core::ExWindowState{Appearance::dark, VimSearchHighlight::on, false});
        expect(off.has_value() && off.value().incsearch == std::optional{false} && on.has_value() &&
                   on.value().incsearch == std::optional{true},
               (std::string(text) + " toggles incsearch").c_str());
    }
}

void verify_ex_set_toggle()
{
    const auto defaults = core::default_editor_settings();
    const auto changed = changed_from_defaults();
    for (const auto text : {"set wrap!", "set invwrap", "set nowrap!"})
    {
        const auto toggled = core::evaluate_ex(text, defaults, Appearance::dark);
        expect(carries_settings(toggled) &&
                   settings_of(toggled).wrapping == core::LineWrapping::no_wrap &&
                   message_of(toggled) == "wrap=off",
               "wrap! invwrap nowrap! toggle wrapping");
    }
    for (const auto text : {"set ic!", "set invic", "set ignorecase!", "set invignorecase"})
    {
        const auto toggled = core::evaluate_ex(text, changed, Appearance::dark);
        expect(carries_settings(toggled) && !settings_of(toggled).ignorecase,
               "ic! and invic toggle ignorecase");
    }
    const auto rnu = core::evaluate_ex("set rnu!", defaults, Appearance::dark);
    expect(carries_settings(rnu) && settings_of(rnu).relativenumber, "rnu! toggles");
    const auto explorer = core::evaluate_ex("set invexplorer", changed, Appearance::dark);
    expect(carries_settings(explorer) && !settings_of(explorer).explorer, "invexplorer toggles");
    const auto minimap = core::evaluate_ex("set minimap!", defaults, Appearance::dark);
    expect(carries_settings(minimap) &&
               core::minimap_shown(settings_of(minimap)) != core::minimap_shown(defaults),
           "minimap! toggles");
    verify_ex_set_search_toggle();
}

void verify_ex_set_refused()
{
    const auto defaults = core::default_editor_settings();
    for (const auto text :
         {"set so!", "set invso", "set noso&", "set invnowrap", "set so!?", "set so&?",
          "set wrap!?", "set ft&", "set hls!?", "set fontsize!", "set noso!"})
    {
        expect(!core::evaluate_ex(text, defaults, Appearance::dark).has_value(),
               (std::string(text) + " is refused").c_str());
    }
}

// ルート（ADR 0162 の決定 7）。`root=<経路>` と `root=` は settings に載り、`root?` と `root=.` は
// settings を空のまま返す。`root=.` は controller が解く要求。
void verify_ex_explorer_root()
{
    const auto defaults = core::default_editor_settings();
    const auto rooted =
        core::evaluate_ex("set root=C:\\work\\my\\ dir", defaults, Appearance::dark);
    expect(carries_settings(rooted) &&
               settings_of(rooted).root == core::FilePath::parse("C:\\work\\my dir").value() &&
               message_of(rooted) == "root=C:\\work\\my dir",
           "set root= saves the path with the escaped space unescaped");
    auto with_root = defaults;
    with_root.root = core::FilePath::parse("D:\\src").value();
    const auto cleared = core::evaluate_ex("set root=", with_root, Appearance::dark);
    expect(carries_settings(cleared) && !settings_of(cleared).root.has_value() &&
               message_of(cleared) == "root=",
           "an empty root= forgets the root");
    const auto root_query = core::evaluate_ex("set root?", with_root, Appearance::dark);
    expect(root_query.has_value() && !carries_settings(root_query) &&
               message_of(root_query) == "root=D:\\src",
           "root? tells the saved root");
    const auto none = core::evaluate_ex("set root?", defaults, Appearance::dark);
    expect(message_of(none) == "root=", "root? without a root shows an empty value");
    const auto here = core::evaluate_ex("set root=.", defaults, Appearance::dark);
    expect(here.has_value() && !carries_settings(here) &&
               here.value().root == core::ExRootRequest::active_document_folder,
           "root=. asks the controller for the folder of the active document");
    expect(ex_fails_with("set root=C:\\%temp%", core::ExFailure::unsupported_argument) &&
               ex_fails_with("set root=~\\w", core::ExFailure::unsupported_argument),
           "root= does not expand names");
    auto long_root = defaults;
    long_root.root = core::FilePath::parse("C:\\" + std::string(300, 'a')).value();
    const auto long_query = core::evaluate_ex("set root?", long_root, Appearance::dark);
    const auto long_message = message_of(long_query);
    expect(long_message.size() <= core::DisplayText::maximum_bytes &&
               long_message.starts_with("root=C:\\aaa") && long_message.ends_with("…"),
           "a long root is cut with an ellipsis");
    expect(core::command_completions("set ro") ==
               std::vector<std::string>{"set root=", "set root=."},
           "completion lists the two root rows");
}

const auto completion_ordinary = std::vector<std::string>{"colorscheme",
                                                          "set fontsize=",
                                                          "set guifont=",
                                                          "set incsearch",
                                                          "set noincsearch",
                                                          "set hlsearch",
                                                          "set nohlsearch",
                                                          "set guide",
                                                          "set noguide",
                                                          "tabs",
                                                          "tabnew",
                                                          "tabnext",
                                                          "tabprevious",
                                                          "tabclose",
                                                          "set wrap",
                                                          "set nowrap",
                                                          "set display=grid",
                                                          "set display=text",
                                                          "nohlsearch",
                                                          "only",
                                                          "set filetype=",
                                                          "set ft=",
                                                          "syntax on",
                                                          "syntax off",
                                                          "set clipboard=unnamed",
                                                          "set clipboard=",
                                                          "set explorer",
                                                          "set noexplorer",
                                                          "set root=",
                                                          "set root=.",
                                                          "set lsp",
                                                          "set nolsp",
                                                          "set ignorecase",
                                                          "set noignorecase",
                                                          "set smartcase",
                                                          "set nosmartcase",
                                                          "set wrapscan",
                                                          "set nowrapscan",
                                                          "set relativenumber",
                                                          "set norelativenumber",
                                                          "set autoindent",
                                                          "set noautoindent",
                                                          "set shiftwidth=",
                                                          "set expandtab",
                                                          "set noexpandtab",
                                                          "set shiftround",
                                                          "set noshiftround",
                                                          "set smartindent",
                                                          "set nosmartindent",
                                                          "set restorewindow",
                                                          "set norestorewindow",
                                                          "set caretmotion",
                                                          "set nocaretmotion",
                                                          "set caretmotiontime=",
                                                          "set caretsparks",
                                                          "set nocaretsparks",
                                                          "set paneresizestep=",
                                                          "set paneresizestepvim",
                                                          "set nopaneresizestepvim",
                                                          "set indentguidestyle=rainbow",
                                                          "set indentguidestyle=plain",
                                                          "set indentguidecolorcount=",
                                                          "set indentguidehighlightcurrent",
                                                          "set noindentguidehighlightcurrent",
                                                          "set indentguidewidth=",
                                                          "set scrolloff=",
                                                          "set language=ja",
                                                          "set language=en",
                                                          "set language=zh-hans",
                                                          "set language=system",
                                                          "set finderpreview=auto",
                                                          "set finderpreview=right",
                                                          "set finderpreview=below",
                                                          "set finderpreview=off",
                                                          "preview full",
                                                          "preview side",
                                                          "preview off",
                                                          "hardcopy",
                                                          "version",
                                                          "LspLog",
                                                          "set listeol",
                                                          "set nolisteol",
                                                          "set listtab",
                                                          "set nolisttab",
                                                          "set listwidespace",
                                                          "set nolistwidespace",
                                                          "set listspace=none",
                                                          "set listspace=trail",
                                                          "set listspace=all",
                                                          "set minimap",
                                                          "set nominimap",
                                                          "set indentguides",
                                                          "set noindentguides",
                                                          "set list",
                                                          "set nolist",
                                                          "set bracketcolors",
                                                          "set nobracketcolors",
                                                          "set ghosttext",
                                                          "set noghosttext",
                                                          "set idleplay",
                                                          "set noidleplay",
                                                          "set idleplay_ink",
                                                          "set noidleplay_ink",
                                                          "set idleplay_pen",
                                                          "set noidleplay_pen",
                                                          "set idleplay_unravel",
                                                          "set noidleplay_unravel",
                                                          "set dragdrop",
                                                          "set nodragdrop",
                                                          "set snippets",
                                                          "set nosnippets",
                                                          "set quicksuggest",
                                                          "set noquicksuggest",
                                                          "set quicksuggestvim",
                                                          "set noquicksuggestvim",
                                                          "set snippettab",
                                                          "set nosnippettab",
                                                          "set snippettabvim",
                                                          "set nosnippettabvim",
                                                          "set autoimport",
                                                          "set noautoimport",
                                                          "edit",
                                                          "buffer",
                                                          "ls",
                                                          "files",
                                                          "buffers",
                                                          "marks",
                                                          "map",
                                                          "noremap",
                                                          "nmap",
                                                          "nnoremap",
                                                          "imap",
                                                          "inoremap",
                                                          "vmap",
                                                          "vnoremap",
                                                          "xmap",
                                                          "xnoremap",
                                                          "omap",
                                                          "onoremap",
                                                          "unmap",
                                                          "nunmap",
                                                          "iunmap",
                                                          "vunmap",
                                                          "xunmap",
                                                          "ounmap",
                                                          "let mapleader=",
                                                          "write",
                                                          "quit",
                                                          "quit!",
                                                          "qall",
                                                          "qall!",
                                                          "quitall",
                                                          "quitall!",
                                                          "wq",
                                                          "xit",
                                                          "exit",
                                                          "update",
                                                          "saveas"};
const auto completion_themes = expected_theme_commands();

std::vector<std::string> expected_all_commands()
{
    auto result = completion_ordinary;
    result.insert(result.end(), completion_themes.begin(), completion_themes.end());
    return result;
}
const auto completion_all = expected_all_commands();

void verify_completion_candidate_boundaries()
{
    expect(core::ex_command_candidates() == completion_all,
           "all candidates list builtin themes in name order");
    expect(core::command_completions("") == completion_ordinary,
           "empty prefix retains only ordinary names");
    expect(core::command_completions("col") == std::vector<std::string>{"colorscheme"},
           "raw prefix boundary col");
    expect(core::command_completions("colorscheme") == std::vector<std::string>{"colorscheme"},
           "raw prefix boundary colorscheme");
    expect(core::command_completions("colorscheme ") == completion_themes,
           "raw prefix boundary colorscheme ");
    expect(core::command_completions("colorscheme d") ==
               std::vector<std::string>{"colorscheme darcula", "colorscheme darkblue",
                                        "colorscheme default", "colorscheme delek",
                                        "colorscheme desert", "colorscheme desert-oracle",
                                        "colorscheme dracula"},
           "raw prefix boundary colorscheme d");
    // 引数は ASCII の大文字小文字を無視し、候補の綴りが勝つ（#696・Vim 9.1 と同じ）。
    expect(core::command_completions("colorscheme DRAC") ==
               std::vector<std::string>{"colorscheme dracula"},
           "theme argument ignores ASCII case");
    expect(core::command_completions("colorscheme De") ==
               std::vector<std::string>{"colorscheme default", "colorscheme delek",
                                        "colorscheme desert", "colorscheme desert-oracle"},
           "mixed-case theme argument keeps name order");
    expect(core::command_completions("colorscheme SYS") ==
               std::vector<std::string>{"colorscheme system"},
           "system argument ignores ASCII case");
    expect(core::command_completions("COLORSCHEME d").empty() &&
               core::command_completions("Colorscheme d").empty(),
           "command names stay case sensitive");
    expect(core::command_completions("colorscheme dracula") ==
               std::vector<std::string>{"colorscheme dracula"},
           "raw prefix boundary colorscheme dracula");
    expect(core::command_completions("colorscheme draculax") == std::vector<std::string>{},
           "raw prefix boundary colorscheme draculax");
    expect(core::command_completions("Colorscheme") == std::vector<std::string>{},
           "raw prefix boundary Colorscheme");
    expect(core::command_completions(" colorscheme") == std::vector<std::string>{},
           "raw prefix boundary  colorscheme");
    expect(core::command_completions(":colorscheme") == std::vector<std::string>{},
           "raw prefix boundary :colorscheme");
    expect(core::command_completions("q") ==
               std::vector<std::string>{"quit", "quit!", "qall", "qall!", "quitall", "quitall!"},
           "raw prefix boundary q");
    expect(core::command_completions("quit!") == std::vector<std::string>{"quit!"},
           "raw prefix boundary quit!");
    expect(core::command_completions("quit!!") == std::vector<std::string>{},
           "raw prefix boundary quit!!");
    expect(core::command_completions("colorscheme system") ==
               std::vector<std::string>{"colorscheme system"},
           "raw prefix boundary colorscheme system");
    expect(core::command_completions("colorscheme systemx") == std::vector<std::string>{},
           "raw prefix boundary colorscheme systemx");
}
// 入力の履歴の表（#725・ADR 0022 決定 2 の追補）。足す・重複・上限。
void verify_input_history_entries()
{
    auto history = core::InputHistory::empty().remembered("set fontsize=12");
    history = history.remembered("").remembered("set fontsize=12").remembered("colorscheme");
    expect(history.size() == 2 && history.at(0) == "set fontsize=12" &&
               history.at(1) == "colorscheme",
           "history skips empty input and the same input as the last one");
    history = history.remembered("set fontsize=12");
    expect(history.size() == 3, "a repeated input that is not the last one is kept again");
    auto full = core::InputHistory::empty();
    for (std::size_t index = 0; index < core::InputHistory::limit + 5; ++index)
    {
        full = full.remembered("e" + std::to_string(index));
    }
    expect(full.size() == core::InputHistory::limit && full.at(0) == "e5" &&
               full.at(core::InputHistory::limit - 1) == "e104",
           "history keeps the newest 100 inputs and drops the oldest");
    const auto grown = full.remembered("more");
    expect(full.size() == core::InputHistory::limit && full.at(0) == "e5" && grown.at(0) == "e6",
           "history values are immutable");
}

// 入力欄の編集の数と、履歴の歩きか。編集を足すとこの switch がコンパイルで落ちる（-Wswitch-enum・
// CPP-002）ので、数と最後の値を直してから下の試験を見直す（#2016 のレビュー 推奨 2）。
constexpr std::size_t command_edit_count = 24;

[[nodiscard]] constexpr bool history_edit(core::CommandEdit edit) noexcept
{
    switch (edit)
    {
    case core::CommandEdit::history_previous:
    case core::CommandEdit::history_next:
    case core::CommandEdit::history_older:
    case core::CommandEdit::history_newer:
        return true;
    case core::CommandEdit::line_start:
    case core::CommandEdit::line_end:
    case core::CommandEdit::word_left:
    case core::CommandEdit::word_right:
    case core::CommandEdit::register_paste:
    case core::CommandEdit::cursor_big_word:
    case core::CommandEdit::left:
    case core::CommandEdit::right:
    case core::CommandEdit::home:
    case core::CommandEdit::end:
    case core::CommandEdit::backspace:
    case core::CommandEdit::erase:
    case core::CommandEdit::erase_word:
    case core::CommandEdit::erase_to_start:
    case core::CommandEdit::complete_next:
    case core::CommandEdit::complete_previous:
    case core::CommandEdit::page_previous:
    case core::CommandEdit::page_next:
    case core::CommandEdit::list_first:
    case core::CommandEdit::list_last:
        return false;
    }
    std::unreachable();
}

static_assert(!history_edit(core::CommandEdit::cursor_big_word) &&
                  std::to_underlying(core::CommandEdit::cursor_big_word) + 1U == command_edit_count,
              "the command edits are counted to their last value");

[[nodiscard]] constexpr std::array<bool, command_edit_count> history_edits_table()
{
    std::array<bool, command_edit_count> table{};
    for (std::size_t value = 0; value < command_edit_count; ++value)
    {
        table.at(value) = history_edit(static_cast<core::CommandEdit>(value));
    }
    return table;
}

constexpr auto history_edits = history_edits_table();

// 接頭辞の歩き・端で止まる・末尾の次は歩きを始めたときの入力。
void verify_input_history_walk()
{
    using core::CommandEdit;
    const auto history = core::InputHistory::empty()
                             .remembered("set fontsize=12")
                             .remembered("colorscheme desert")
                             .remembered("set guifont=Consolas:h11");
    const core::InputText typed{"set", core::Offset{3}};
    expect(!history.stepped(typed, std::nullopt, CommandEdit::history_next).has_value(),
           "Down before walking does nothing");
    auto walk = history.stepped(typed, std::nullopt, CommandEdit::history_previous);
    expect(walk.has_value() && history.shown(walk.value()).text == "set guifont=Consolas:h11" &&
               history.shown(walk.value()).caret.value == 24,
           "Up recalls the newest entry with the typed prefix and puts the caret at its end");
    walk = history.stepped(typed, walk, CommandEdit::history_previous);
    expect(walk.has_value() && history.shown(walk.value()).text == "set fontsize=12",
           "Up skips entries without the prefix");
    expect(!history.stepped(typed, walk, CommandEdit::history_previous).has_value(),
           "Up at the oldest match does not move and does not wrap");
    walk = history.stepped(typed, walk, CommandEdit::history_next);
    expect(walk.has_value() && history.shown(walk.value()).text == "set guifont=Consolas:h11",
           "Down goes to the next match");
    walk = history.stepped(typed, walk, CommandEdit::history_next);
    expect(walk.has_value() && !walk.value().at.has_value() &&
               history.shown(walk.value()).text == "set" &&
               history.shown(walk.value()).caret.value == 3,
           "Down past the newest returns to the input typed before the walk");
    // 上下と Ctrl-P / Ctrl-N のほかの編集は 20 種類とも歩かない（歩きの途中でも・#2013・#2192）。
    std::size_t others = 0;
    for (std::size_t value = 0; value < command_edit_count; ++value)
    {
        if (history_edits.at(value))
        {
            continue;
        }
        ++others;
        const auto edit = static_cast<CommandEdit>(value);
        expect(!history.stepped(typed, std::nullopt, edit).has_value() &&
                   !history.stepped(typed, walk, edit).has_value(),
               "other edits are not history steps");
    }
    expect(others == 20, "the twenty other edits are all tried");
    const core::InputText none{"zz", core::Offset{2}};
    expect(!history.stepped(none, std::nullopt, CommandEdit::history_previous).has_value(),
           "no entry with the prefix leaves the input");
}

// Tab と履歴の歩き（#725 のレビュー I-3・Q-3）。候補が無い Tab も歩きを終え、巡回の途中の Up は
// 巡回を終えてその内容を接頭辞に歩く。
void verify_command_line_history_and_completion()
{
    using core::CommandEdit;
    const auto unmatched = core::InputHistory::empty().remembered("zz one").remembered("zz two");
    auto line = core::CommandLine::empty()
                    .inserted("zz")
                    .value()
                    .recalled(unmatched, CommandEdit::history_previous)
                    .edited(CommandEdit::complete_next);
    expect(line.text() == "zz two" &&
               line.recalled(unmatched, CommandEdit::history_previous).text() == "zz two",
           "Tab without candidates ends the walk and its text is the next prefix");
    const auto cycling = core::CommandLine::empty()
                             .inserted("colorscheme ")
                             .value()
                             .edited(CommandEdit::complete_next);
    const std::string shown(cycling.text());
    expect(cycling.completion_index().has_value(), "the first Tab after a full prefix cycles");
    const auto history =
        core::InputHistory::empty().remembered("colorscheme zz").remembered(shown + " x");
    line = cycling.recalled(history, CommandEdit::history_previous);
    expect(line.text() == shown + " x" && !line.completion_index().has_value(),
           "Up in a completion cycle ends the cycle and walks with the cycled text as the prefix");
}

// `:` の行の歩き（CommandLine::recalled）。文字を打つ・Backspace・Tab は歩きを終える。
void verify_command_line_history()
{
    using core::CommandEdit;
    const auto history = core::InputHistory::empty()
                             .remembered("colorscheme desert")
                             .remembered("set fontsize=12")
                             .remembered("colorscheme blue");
    auto line = core::CommandLine::empty().inserted("color").value();
    line = line.recalled(history, CommandEdit::history_previous);
    expect(line.text() == "colorscheme blue" && line.caret().value == 16,
           "Up on the Ex line recalls the newest matching entry");
    line = line.recalled(history, CommandEdit::history_previous);
    expect(line.text() == "colorscheme desert", "the walk keeps the first typed prefix");
    line = line.recalled(history, CommandEdit::history_next)
               .recalled(history, CommandEdit::history_next);
    expect(line.text() == "color", "Down past the newest restores the typed input");
    line = line.recalled(history, CommandEdit::history_previous).inserted("x").value();
    expect(line.text() == "colorscheme bluex", "typing keeps the recalled text");
    expect(line.recalled(history, CommandEdit::history_previous).text() == "colorscheme bluex",
           "typing ends the walk and the new text is the next prefix");
    line = core::CommandLine::empty()
               .inserted("set")
               .value()
               .recalled(history, CommandEdit::history_previous)
               .edited(CommandEdit::backspace);
    expect(line.text() == "set fontsize=1" &&
               line.recalled(history, CommandEdit::history_next).text() == "set fontsize=1",
           "Backspace ends the walk");
    line = core::CommandLine::empty()
               .inserted("colorscheme deser")
               .value()
               .edited(CommandEdit::complete_next)
               .recalled(history, CommandEdit::history_previous);
    expect(line.text() == "colorscheme desert",
           "Up after a completion walks from the completed text");
    expect(core::CommandLine::empty().edited(CommandEdit::history_previous).text().empty(),
           "edited alone does not walk history");
    verify_command_line_history_and_completion();
}

// application: Enter で足す・Esc と面の確定は足さない・`:` と検索は別の履歴。
void verify_command_history_controller()
{
    using core::CommandEdit;
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(app::SelectEditMode{EditMode::vim}));
    static_cast<void>(run_ex(controller, "colorscheme"));
    static_cast<void>(controller.apply_frame(VimKeyPress{VimCharacter{U':'}}));
    static_cast<void>(controller.apply_frame(app::CommandText{"set fontsize=13"}));
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    static_cast<void>(controller.apply_frame(VimKeyPress{VimCharacter{U':'}}));
    auto frame = controller.apply_frame(app::EditCommand{CommandEdit::history_previous});
    expect(frame.command_line.value_or(core::InputLineView{}).text == "colorscheme",
           "Enter remembers the Ex input and Esc does not");
    frame = controller.apply_frame(app::EditCommand{CommandEdit::history_previous});
    expect(frame.command_line.value_or(core::InputLineView{}).text == "colorscheme",
           "Up at the oldest entry stays");
    frame = controller.apply_frame(app::EditCommand{CommandEdit::history_next});
    expect(frame.command_line.has_value() &&
               frame.command_line.value_or(core::InputLineView{}).text.empty(),
           "Down returns to the empty input");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    static_cast<void>(controller.apply_frame(VimKeyPress{VimCharacter{U'/'}}));
    frame = controller.apply_frame(app::EditCommand{CommandEdit::history_previous});
    expect(frame.command_line.has_value() &&
               frame.command_line.value_or(core::InputLineView{}).text.empty(),
           "the search line does not see the Ex history");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{":colorscheme desert"}));
    static_cast<void>(controller.apply_frame(app::SubmitCommand{}));
    static_cast<void>(controller.apply_frame(VimKeyPress{VimCharacter{U':'}}));
    frame = controller.apply_frame(app::EditCommand{CommandEdit::history_previous});
    expect(frame.command_line.value_or(core::InputLineView{}).text == "colorscheme",
           "a command run from the palette is not remembered");
    static_cast<void>(controller.apply_frame(app::CancelCommand{}));
}

// Ex の解析関数の表（Issue #1199）。候補の命令はどれも表のどれかの行に当たり、表の各行は境目の
// 入力 1 つで当たる欄を返す（`hardcopy` は `document` の前・数字だけの行は範囲だけの行で
// 表の外・#2048）。
[[nodiscard]] bool ex_result_has(std::string_view text, auto field)
{
    const auto result = core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
    return result.has_value() && field(result.value());
}

void verify_ex_command_table()
{
    const auto settings = core::default_editor_settings();
    for (const auto &candidate : core::ex_command_candidates())
    {
        const auto result = core::evaluate_ex(candidate, settings, Appearance::dark);
        expect(result.has_value() ||
                   result.error() != core::ExEvaluationFailure{core::ExFailure::unknown_command},
               "every Ex candidate reaches a row of the parser table");
    }
    expect(ex_result_has("3", [](const core::ExResult &r) { return r.line.has_value(); }) &&
               ex_result_has("$", [](const core::ExResult &r) { return r.line.has_value(); }),
           "line numbers reach the line row");
    expect(ex_result_has("noh", [](const core::ExResult &r)
                         { return r.highlight == core::VimSearchHighlight::suspended; }),
           ":noh suspends the highlight");
    expect(ex_fails_with("noh x", core::ExFailure::unknown_command),
           ":noh with an argument stays unknown");
    expect(ex_result_has("nmap", [](const core::ExResult &r) { return r.map.has_value(); }),
           ":nmap reaches the map row");
    expect(ex_result_has("sy", [](const core::ExResult &r) { return r.syntax.has_value(); }),
           ":sy reaches the syntax row");
    expect(ex_result_has("preview", [](const core::ExResult &r) { return r.preview.has_value(); }),
           ":preview reaches the preview row");
    expect(ex_result_has("tabs", [](const core::ExResult &r) { return r.tab.has_value(); }),
           ":tabs reaches the tab row");
    expect(ex_result_has("on", [](const core::ExResult &r) { return r.window.has_value(); }),
           ":on reaches the window row");
    expect(ex_result_has("ls", [](const core::ExResult &r) { return r.palette.has_value(); }),
           ":ls reaches the palette row");
    expect(ex_result_has("ha", [](const core::ExResult &r) { return r.print.has_value(); }),
           ":ha reaches the print row");
    expect(ex_fails_with("3ha", core::ExFailure::unsupported_argument),
           "a range on :hardcopy is unsupported");
    expect(ex_result_has("w", [](const core::ExResult &r) { return r.document.has_value(); }),
           ":w reaches the document row");
}

// Ex の候補にある `set …` の option は、全部が「決め直す」か「決め直さない」のどちらかに分類されて
// いる（レビュー V-1553 の L2）。option を候補に足して分類を書き忘れると落ちる。分類は Vim 9.1 の
// optiondefs.h の旗（`P_RWIN` `P_RALL` が決め直す・ADR 0019 の #1524 の追補の決定 2 の表）。値まで
// 書いた候補（`set wrap` `set display=grid` など）は、評価した答えの `rechecks_window`
// が分類と同じ。
constexpr std::array<std::string_view, 4> window_rechecking_options{"wrap", "relativenumber",
                                                                    "hlsearch", "scrolloff"};
constexpr std::array<std::string_view, 51> window_keeping_options{"fontsize",
                                                                  "guifont",
                                                                  "incsearch",
                                                                  "guide",
                                                                  "display",
                                                                  "filetype",
                                                                  "ft",
                                                                  "clipboard",
                                                                  "explorer",
                                                                  "root",
                                                                  "lsp",
                                                                  "ignorecase",
                                                                  "smartcase",
                                                                  "minimap",
                                                                  "language",
                                                                  "wrapscan",
                                                                  "autoindent",
                                                                  "finderpreview",
                                                                  "caretmotion",
                                                                  "caretmotiontime",
                                                                  "caretsparks",
                                                                  "paneresizestep",
                                                                  "paneresizestepvim",
                                                                  "indentguides",
                                                                  "indentguidestyle",
                                                                  "indentguidecolorcount",
                                                                  "indentguidehighlightcurrent",
                                                                  "indentguidewidth",
                                                                  "list",
                                                                  "listeol",
                                                                  "listtab",
                                                                  "listwidespace",
                                                                  "listspace",
                                                                  "bracketcolors",
                                                                  "ghosttext",
                                                                  "idleplay",
                                                                  "idleplay_ink",
                                                                  "idleplay_pen",
                                                                  "idleplay_unravel",
                                                                  "dragdrop",
                                                                  "snippets",
                                                                  "quicksuggest",
                                                                  "quicksuggestvim",
                                                                  "snippettab",
                                                                  "snippettabvim",
                                                                  "autoimport",
                                                                  "shiftwidth",
                                                                  "expandtab",
                                                                  "shiftround",
                                                                  "smartindent",
                                                                  "restorewindow"};

[[nodiscard]] bool listed_in(const auto &rows, std::string_view name)
{
    for (const std::string_view row : rows)
    {
        if (row == name)
        {
            return true;
        }
    }
    return false;
}

void verify_ex_window_recheck_closed()
{
    const auto settings = core::default_editor_settings();
    const auto classified = [](std::string_view name)
    {
        return listed_in(window_rechecking_options, name) ||
               listed_in(window_keeping_options, name);
    };
    for (const auto &candidate : core::ex_command_candidates())
    {
        const std::string_view text = candidate;
        if (!text.starts_with("set "))
        {
            continue;
        }
        const std::string_view option = text.substr(4);
        std::string_view name = option.substr(0, option.find('='));
        if (!classified(name) && name.starts_with("no"))
        {
            name = name.substr(2);
        }
        expect(classified(name),
               "every :set option among the Ex candidates is classified for the window re-check");
        if (option.ends_with('='))
        {
            continue;
        }
        const auto result = core::evaluate_ex(text, settings, Appearance::dark);
        const bool rechecks = result.has_value() && result.value().rechecks_window;
        expect(rechecks == listed_in(window_rechecking_options, name),
               "a :set candidate re-checks the window exactly when its option is classified so");
    }
}

// Vim が窓を決め直す option の表（#1524・ADR 0019 の #1524 の追補）。値を置く形だけが真で、同じ
// 値の置き直しも真、問いと窓の旗を持たない option と Vim に無い option は偽（Vim 9.1 の実測）。
void verify_ex_window_recheck()
{
    const auto rechecks = [](const core::ExResult &r) { return r.rechecks_window; };
    for (const auto text : {"set wrap", "set nowrap", "set rnu", "set nornu", "set relativenumber",
                            "set norelativenumber", "set hlsearch", "set nohlsearch", "set so=0",
                            "set so=3", "set scrolloff=2"})
    {
        expect(ex_result_has(text, rechecks), "a P_RWIN / P_RALL option re-checks the window");
    }
    // 反転と既定値（#1525）も値を置くので、書き換えた後の名前で決め直す（Vim の do_set は `!` `inv`
    // `&` でも check_redraw を通る・まとめ枝 #1563 で #1524 と #1525 を重ねた形）。
    for (const auto text : {"set so&", "set hls!", "set invwrap", "set rnu&", "set nornu!"})
    {
        expect(ex_result_has(text, rechecks),
               "a toggled or reset P_RWIN / P_RALL option re-checks the window");
    }
    for (const auto text : {"set ic!", "set is&", "set invguide"})
    {
        const auto result =
            core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
        expect(result.has_value() && !result.value().rechecks_window,
               "a toggled or reset option without a window flag does not re-check the window");
    }
    for (const auto text :
         {"set rnu?", "set so", "set so?", "set scrolloff", "set ic", "set noic", "set scs",
          "set incsearch", "set noincsearch", "set guide", "set minimap", "set explorer",
          "set fontsize=12", "set clipboard=", "set ft=c", "set ff=unix", "noh", "syntax off"})
    {
        const auto result =
            core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
        expect(result.has_value() && !result.value().rechecks_window,
               "a query or an option without a window flag does not re-check the window");
    }
    verify_ex_window_recheck_closed();
}

// `:set` の形の表（#1561）。Vim 9.1 の実測で後ろの鍵が流れる形は受け（複数の引数は止まらずに
// 最後まで）、流れない形は断る。Nib が方針として断る形は nib_refused_set_forms の表だけ。
[[nodiscard]] bool nib_accepts_set(std::string_view text)
{
    const auto result = core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
    return result.has_value() && !result.value().stopped.has_value();
}

void verify_ex_set_form_table()
{
    for (const auto &[text, flows] : vim_set_forms)
    {
        const bool refused =
            std::ranges::find(nib_refused_set_forms, text) != nib_refused_set_forms.end();
        expect(nib_accepts_set(text) == (flows && !refused),
               (std::string(text) + (flows && !refused ? " is accepted as in Vim" : " is refused"))
                   .c_str());
    }
}

// 確定の後に比べるもの: 1 行の知らせ・ステータスバーの項目・表示形式（設定は same_settings）。
[[nodiscard]] std::string set_outcome(const app::EditorFrame &frame)
{
    std::string out = frame.command_message.has_value()
                          ? std::string(frame.command_message.value().text())
                          : std::string("-");
    for (const auto &item : frame.status_items)
    {
        out += "|" + std::string(item.text());
    }
    out += frame.display == core::DisplayForm::grid ? "|grid" : "|text";
    return out;
}

// 面の `:` から打った `:set` の形の確定は、Ex の入力行と同じに効く（#1527）。表は #1561 の
// Vim 9.1 の実測の形のうち Nib が受ける全部。確定は同じ evaluate_command → persist_settings の 1
// 本。
void verify_palette_set_forms()
{
    for (const auto &[text, flows] : vim_set_forms)
    {
        if (!nib_accepts_set(text))
        {
            continue;
        }
        Editing by_line;
        open_vim_document(by_line, std::string(four_lines));
        static_cast<void>(by_line.controller().apply_frame(VimKeyPress{VimCharacter{U':'}}));
        static_cast<void>(by_line.controller().apply_frame(app::CommandText{std::string(text)}));
        const auto line = by_line.controller().apply_frame(app::SubmitCommand{});
        Editing by_palette;
        open_vim_document(by_palette, std::string(four_lines));
        static_cast<void>(by_palette.controller().apply_frame(app::OpenCommandPalette{}));
        static_cast<void>(
            by_palette.controller().apply_frame(app::CommandText{":" + std::string(text)}));
        const auto palette = by_palette.controller().apply_frame(app::SubmitCommand{});
        expect(!palette.command_palette.has_value() &&
                   core::same_settings(line.settings, palette.settings) &&
                   set_outcome(line) == set_outcome(palette),
               (std::string(text) + ": the palette sets it as the Ex line does (#1527)").c_str());
    }
}

// 面の `:` の最初の候補が command で、その動きが kind か（候補が無ければ偽）。
[[nodiscard]] bool first_choice_is(std::string_view query, std::string_view command,
                                   core::CommandChoiceKind kind)
{
    const auto choices = choices_for(query);
    return !choices.empty() && choices.front().command == command && choices.front().kind == kind;
}

// 値を取る候補（`set root=`）は、Enter でもクリックでも選ぶだけでは設定も書き込みも動かない。
// もう一度の Enter で実行する（#2218・D161）。
void verify_palette_valued_paths()
{
    Editing again;
    open_vim_document(again, std::string(four_lines));
    auto &picker = again.controller();
    static_cast<void>(picker.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(picker.apply_frame(app::CommandText{":set root=C:\\proj"}));
    static_cast<void>(picker.apply_frame(app::SubmitCommand{}));
    const auto before = again.settings().writes();
    static_cast<void>(picker.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(picker.apply_frame(app::CommandText{":set root"}));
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
    open_vim_document(clicking, std::string(four_lines));
    auto &mouse = clicking.controller();
    static_cast<void>(mouse.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(mouse.apply_frame(app::CommandText{":set root"}));
    const auto clicked = mouse.apply_frame(app::ActivateCommandChoice{0});
    expect(clicked.command_palette.has_value() && clicked.command_line.has_value() &&
               clicked.command_line.value().text == ":set root=" &&
               clicking.settings().writes() == 0,
           "clicking a valued candidate stages it and writes nothing (#2218)");
}

// 値の無い候補（`set scrolloff=`）を選ぶと、`set fontsize=` と同じに入力欄をその文字に置き換えて
// 面を開いたままにし、設定を書かない。続けて値を打って確定すると効く（#1527）。
void verify_palette_set_value_staged()
{
    verify_palette_valued_paths();
    Editing editor;
    open_vim_document(editor, std::string(four_lines));
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{":set scrolloff="}));
    const auto staged = controller.apply_frame(app::SubmitCommand{});
    expect(staged.command_palette.has_value() && staged.command_line.has_value() &&
               staged.command_line.value().text == ":set scrolloff=" &&
               editor.settings().writes() == 0,
           "the value-less scrolloff stages the input and keeps the palette open (#1527)");
    static_cast<void>(controller.apply_frame(app::CommandText{"2"}));
    const auto set = controller.apply_frame(app::SubmitCommand{});
    expect(!set.command_palette.has_value() && set.settings.scrolloff == 2 &&
               editor.settings().writes() == 1,
           "typing the value after the staged input sets it (#1527)");
    for (const auto *staged_command : {"set ft=", "set filetype=", "set fontsize=", "set guifont="})
    {
        expect(first_choice_is(staged_command, staged_command, core::CommandChoiceKind::fill),
               (std::string(staged_command) + " stages the input (#1527)").c_str());
    }
    // 空の値に意味がある `set root=` `set clipboard=` も、選ぶだけでは差し込む（D161・#2218）。
    // 入力行の字が候補と同じ（差し込んだ後・打った行・短い名前つき）ときの確定は実行する。
    for (const std::string_view empty_value : {"set clipboard=", "set root="})
    {
        const auto choices = choices_for(empty_value.substr(0, empty_value.size() - 1));
        const auto found = std::ranges::find(choices, empty_value, &core::CommandChoice::command);
        expect(found != choices.end() && found->kind == core::CommandChoiceKind::fill,
               (std::string(empty_value) + " stages the input when only picked (#2218)").c_str());
        const auto typed = choices_for(empty_value);
        const auto again = std::ranges::find(typed, empty_value, &core::CommandChoice::command);
        expect(again != typed.end() && again->kind == core::CommandChoiceKind::execute,
               (std::string(empty_value) + " runs when the input already says it (#2218)").c_str());
    }
    expect(first_choice_is("se root=", "se root=", core::CommandChoiceKind::execute),
           "a typed short-name line is kept and runs as typed (#2218)");
    expect(first_choice_is("set display=g", "set display=grid", core::CommandChoiceKind::execute),
           "a refused typed line keeps the candidate it matches first (#1527)");
    const auto refused = choices_for("set so=abc");
    expect(std::ranges::find(refused, "set so=abc", &core::CommandChoice::command) == refused.end(),
           "a refused typed line is not offered, as before (#1527)");
}

// 面の `:` で打った行のうち、設定の族でない引数つきの行（ファイルを書く・閉じる・本文を変える・
// map・タブ・開く）は、打った行を候補にしない（V-1663 の M1・設計席の決め）。
// タブの移動・枠の大きさ・`:g` の行も同じ（#2013）。
constexpr std::array<std::string_view, 15> palette_unoffered_lines{"tabnext 2",
                                                                   "resize 10",
                                                                   "g/a b/d",
                                                                   "w! C:\\work\\other.txt",
                                                                   "saveas! C:\\work\\other.txt",
                                                                   "wq C:\\work\\new.txt",
                                                                   "x C:\\work\\new.txt",
                                                                   "%s/a b/x/g",
                                                                   "map x y",
                                                                   "nmap x dd",
                                                                   "tabnew C:\\work\\new.txt",
                                                                   "e C:\\work\\other.txt",
                                                                   "hardcopy x",
                                                                   "q!",
                                                                   "tabclose"};

// 面の候補の列に、表に無い（打った）行が入っていないか。
[[nodiscard]] bool only_table_choices(std::string_view query)
{
    const auto table = core::ex_command_candidates();
    return std::ranges::all_of(choices_for(query), [&table](const core::CommandChoice &choice)
                               { return std::ranges::find(table, choice.command) != table.end(); });
}

// 面から打っても main と同じ: 引数つきの行は候補が 0 で、Enter は何もしない（ファイル・本文・タブ・
// map と設定を書かない・閉じない）。`q!` `tabclose` は表の候補のままで、打った行は足さない。
void verify_palette_runs_only_settings()
{
    for (const auto line : palette_unoffered_lines)
    {
        expect(only_table_choices(line),
               (std::string(line) + ": the palette does not offer the typed line (#1527)").c_str());
        if (line.find(' ') == std::string_view::npos)
        {
            continue;
        }
        expect(choices_for(line).empty(),
               (std::string(line) + ": no candidate matches it, as on main (#1527)").c_str());
        Editing editor;
        open_vim_document(editor, "a b\ntwo");
        auto &controller = editor.controller();
        const auto before = controller.frame();
        static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
        static_cast<void>(controller.apply_frame(app::CommandText{":" + std::string(line)}));
        const auto after = controller.apply_frame(app::SubmitCommand{});
        expect(editor.files().written().empty() && editor.files().written_path().empty() &&
                   editor.settings().writes() == 0 && after.settings.maps.empty() &&
                   after.lines.size() == before.lines.size() &&
                   after.lines.front().text == before.lines.front().text &&
                   after.tabs.size() == before.tabs.size() && !after.closing &&
                   !after.close_request.has_value() && !after.operation_request.has_value(),
               (std::string(line) + ": Enter in the palette changes nothing, as on main (#1527)")
                   .c_str());
    }
}

// 通常モードの余白（ADR 0019 の #1432 の追補・V-1519 の R1 の通常モードの項）。通常モードは Vim の
// 印（follow_window_setting）を立てないが、画面行の追従（screen_followed_first）が余白を読むので、
// 面から余白を変えると確定の中の clamp_scroll と
// follow_caret（follow_after_settings）が新しい余白で その場で 1
// 回追い、次の移動も同じ余白で追う（実測・幅のある窓）。
void verify_palette_margin_in_ordinary_mode()
{
    Editing editor;
    std::string many;
    for (int number = 1; number <= 40; ++number)
    {
        many += "line " + std::to_string(number) + "\n";
    }
    editor.files().hold(Bytes{many});
    auto &controller = editor.controller();
    static_cast<void>(
        controller.apply_frame(VisibleLines{10, core::TextViewGeometry{400, 20, 96}}));
    static_cast<void>(controller.apply_frame(app::OpenDocument{sample_path()}));
    for (int step = 1; step < 10; ++step)
    {
        static_cast<void>(controller.apply_frame(
            app::MoveCaret{core::CaretMotion::next_line, core::SelectionAnchoring::collapse}));
    }
    const auto bottom = controller.frame();
    expect(bottom.first_visible.value == 1 && bottom.caret.position.line.value == 10,
           "the caret is on the last visible row in ordinary mode");
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{":set so=2"}));
    const auto set = controller.apply_frame(app::SubmitCommand{});
    expect(set.settings.scrolloff == 2 && set.first_visible.value == 3,
           "a margin set from the palette re-follows the ordinary-mode caret at once (#1527)");
    const auto moved = controller.apply_frame(
        app::MoveCaret{core::CaretMotion::next_line, core::SelectionAnchoring::collapse});
    expect(moved.first_visible.value == 4 && moved.caret.position.line.value == 11,
           "the next move in ordinary mode keeps the new margin (#1527)");
}

// 複数の引数は左から順に置き、次の引数は置いた後の値を読む。誤りの引数で止まって前の分は残す
// （Vim の do_set・実測）。
void verify_ex_set_arguments()
{
    const auto defaults = core::default_editor_settings();
    const auto both = core::evaluate_ex("set ic scs", defaults, Appearance::dark);
    expect(carries_settings(both) && settings_of(both).ignorecase && settings_of(both).smartcase &&
               message_of(both) == "ignorecase=on smartcase=on",
           "set ic scs places both in one answer");
    const auto twice = core::evaluate_ex("set ic ic!", defaults, Appearance::dark);
    expect(carries_settings(twice) && !settings_of(twice).ignorecase,
           "the second argument reads the value the first one placed");
    const auto partial = core::evaluate_ex("set ic bogus scs", defaults, Appearance::dark);
    expect(carries_settings(partial) && settings_of(partial).ignorecase &&
               !settings_of(partial).smartcase && partial.value().stopped.has_value(),
           "an unknown argument stops the line and keeps what was placed before it");
    const auto first = core::evaluate_ex("set bogus ic", defaults, Appearance::dark);
    expect(!first.has_value(), "a first unknown argument refuses the line");
    const auto request = core::evaluate_ex("set ic lsp", defaults, Appearance::dark);
    expect(carries_settings(request) && request.value().stopped.has_value(),
           "an argument the controller answers stops a line of several");
    const auto search = core::evaluate_ex(
        "set nohls nows", defaults,
        core::ExWindowState{Appearance::dark, core::VimSearchHighlight::on, true});
    expect(search.has_value() &&
               search.value().highlight == std::optional{core::VimSearchHighlight::off} &&
               search.value().wrapscan == std::optional{false},
           "Vim state options are placed together");
    const auto font = core::evaluate_ex("set ic guifont=MS Gothic:h12", defaults, Appearance::dark);
    expect(carries_settings(font) && settings_of(font).ignorecase &&
               settings_of(font).font_family.text() == "MS Gothic",
           "guifont= takes the rest of the line with its spaces");
    for (const auto text : {"se ic", "setl ic", "setlocal ic", "setg ic", "setglobal ic"})
    {
        const auto scoped = core::evaluate_ex(text, defaults, Appearance::dark);
        expect(carries_settings(scoped) && settings_of(scoped).ignorecase,
               (std::string(text) + " is :set").c_str());
    }
}

// `:set` の答えの見える所（文言・置いた設定・Vim の状態・controller の要求）を 1 行の文字列に。
std::string set_signature(const std::expected<core::ExResult, core::ExEvaluationFailure> &result)
{
    if (!result.has_value())
    {
        return "refused";
    }
    const core::ExResult &answer = result.value();
    std::string text(answer.message.text());
    if (answer.settings.has_value())
    {
        const core::EditorSettings &placed = answer.settings.value();
        text += " ic=" + std::to_string(int{placed.ignorecase}) +
                " scs=" + std::to_string(int{placed.smartcase}) +
                " rnu=" + std::to_string(int{placed.relativenumber}) +
                " so=" + std::to_string(placed.scrolloff) +
                " gfn=" + std::string(placed.font_family.text());
    }
    const auto number = [](auto value) { return std::to_string(static_cast<int>(value)); };
    text += " hls=" + (answer.highlight.has_value() ? number(answer.highlight.value()) : "-");
    text += " is=" + (answer.incsearch.has_value() ? number(answer.incsearch.value()) : "-");
    text += " ws=" + (answer.wrapscan.has_value() ? number(answer.wrapscan.value()) : "-");
    text += " cb=" + (answer.clipboard.has_value() ? number(answer.clipboard.value()) : "-");
    if (answer.indent.has_value())
    {
        const core::VimIndent &indent = answer.indent.value();
        text += " sw=" + std::to_string(indent.shift_width) + " et=" + number(indent.expand_tab) +
                " sr=" + number(indent.shift_round) + " si=" + number(indent.smart_indent);
    }
    return text + (answer.stopped.has_value() ? " stopped" : "");
}

// Vim の短い名前は、どの形でも長い名前と同じ答えになる（#1561・#1622 のレビュー L6: 短い名前を
// 別の option に結ぶ取り違えを捕まえる）。
void verify_ex_set_short_names()
{
    const auto defaults = core::default_editor_settings();
    const core::ExWindowState window{Appearance::dark, core::VimSearchHighlight::on, true, true};
    using Names = std::pair<std::string_view, std::string_view>;
    const auto same = [&](std::string_view short_form, std::string_view long_form)
    {
        const auto left = core::evaluate_ex(short_form, defaults, window);
        const auto right = core::evaluate_ex(long_form, defaults, window);
        expect(set_signature(left) == set_signature(right),
               (std::string(short_form) + " answers as " + std::string(long_form)).c_str());
    };
    for (const auto &[short_name, long_name] : std::array<Names, 8>{{{"ic", "ignorecase"},
                                                                     {"scs", "smartcase"},
                                                                     {"rnu", "relativenumber"},
                                                                     {"hls", "hlsearch"},
                                                                     {"is", "incsearch"},
                                                                     {"ws", "wrapscan"},
                                                                     {"et", "expandtab"},
                                                                     {"si", "smartindent"}}})
    {
        for (const auto &[head, tail] : std::array<Names, 6>{
                 {{"", ""}, {"no", ""}, {"", "!"}, {"inv", ""}, {"", "?"}, {"", "&"}}})
        {
            same("set " + std::string(head) + std::string(short_name) + std::string(tail),
                 "set " + std::string(head) + std::string(long_name) + std::string(tail));
        }
    }
    for (const auto &[short_name, long_name] :
         std::array<Names, 3>{{{"so", "scrolloff"}, {"sw", "shiftwidth"}, {"ts", "tabstop"}}})
    {
        for (const auto tail : {"=3", "=8", "?", "&", "+=0"})
        {
            same("set " + std::string(short_name) + tail, "set " + std::string(long_name) + tail);
        }
    }
    for (const auto tail : {"=Consolas:h11", "=MS Gothic:h12", "=Consolas"})
    {
        same(std::string("set gfn") + tail, std::string("set guifont") + tail);
    }
    for (const auto tail : {"=unnamed", "=", "?", "&"})
    {
        same(std::string("set cb") + tail, std::string("set clipboard") + tail);
    }
    expect(set_signature(core::evaluate_ex("set gfn=Consolas:h11", defaults, window))
               .contains("gfn=Consolas"),
           "set gfn= places the font family");
}

// 値を変えられない option と wrapscan（#1561）。
void verify_ex_set_fixed_options()
{
    const auto defaults = core::default_editor_settings();
    for (const auto &[text, message] : std::array<std::pair<std::string_view, std::string_view>, 6>{
             {{"set magic", "magic=on"},
              {"set magic?", "magic=on"},
              {"set noet", "expandtab=off"},
              {"set sw=8", "shiftwidth=8"},
              {"set ts?", "tabstop=8"},
              {"set sw&", "shiftwidth=8"}}})
    {
        const auto kept = core::evaluate_ex(text, defaults, Appearance::dark);
        expect(kept.has_value() && !carries_settings(kept) && message_of(kept) == message,
               (std::string(text) + " is accepted without changing anything").c_str());
    }
    for (const auto text : {"set nomagic", "set ts=2", "set ts+=1"})
    {
        const auto refused = core::evaluate_ex(text, defaults, Appearance::dark);
        expect(!refused.has_value() && std::holds_alternative<core::ExFailure>(refused.error()) &&
                   std::get<core::ExFailure>(refused.error()) ==
                       core::ExFailure::unsupported_argument,
               (std::string(text) + " is not supported").c_str());
    }
    const core::ExWindowState unwrapped{Appearance::dark, core::VimSearchHighlight::on, true,
                                        false};
    expect(core::evaluate_ex("set nows", defaults, Appearance::dark).value().wrapscan ==
                   std::optional{false} &&
               core::evaluate_ex("set ws!", defaults, unwrapped).value().wrapscan ==
                   std::optional{true} &&
               core::evaluate_ex("set ws&", defaults, unwrapped).value().wrapscan ==
                   std::optional{true} &&
               message_of(core::evaluate_ex("set ws?", defaults, unwrapped)) == "wrapscan=off",
           "wrapscan is a Vim state option toggled, reset and asked like incsearch");
}

// 'smartindent'（#2194）も sw et sr と同じ窓の記憶の値で、`si` `nosi` `si!` `si&` `si?`
// の形を取る。
void verify_ex_set_smart_indent()
{
    const auto defaults = core::default_editor_settings();
    const auto indent_of = [&](std::string_view text, const core::ExWindowState &window)
    {
        const auto answer = core::evaluate_ex(text, defaults, window);
        return answer.has_value() && !carries_settings(answer) ? answer.value().indent
                                                               : std::optional<core::VimIndent>{};
    };
    const core::ExWindowState plain{Appearance::dark};
    core::ExWindowState four{Appearance::dark};
    four.indent = core::VimIndent{4, true, true, false};
    expect(indent_of("set si", four) == std::optional{core::VimIndent{4, true, true, true}} &&
               indent_of("set smartindent sw=2", plain) ==
                   std::optional{core::VimIndent{2, false, false, true}} &&
               indent_of("set si!", four) == std::optional{core::VimIndent{4, true, true, true}},
           "set si places smartindent in the window indent values");
    core::ExWindowState smart{Appearance::dark};
    smart.indent = core::VimIndent{8, false, false, true};
    expect(indent_of("set nosi", smart) == std::optional{core::VimIndent{8, false, false, false}} &&
               indent_of("set si&", smart) ==
                   std::optional{core::VimIndent{8, false, false, false}} &&
               indent_of("set invsmartindent", smart) ==
                   std::optional{core::VimIndent{8, false, false, false}} &&
               message_of(core::evaluate_ex("set si?", defaults, smart)) == "smartindent=on" &&
               message_of(core::evaluate_ex("set si?", defaults, four)) == "smartindent=off",
           "nosi si& inv and si? read the current smartindent of the window");
}

// 字下げの値（#2088・ADR 0196 の段 1）。`sw` `et` `sr` は窓の記憶の値で、設定を載せずに答えの
// indent に置く。計算・反転・既定値・問いは窓の今の値を読み、負の値と数でない値は断る。
void verify_ex_set_indent_options()
{
    const auto defaults = core::default_editor_settings();
    const auto indent_of = [&](std::string_view text, const core::ExWindowState &window)
    {
        const auto answer = core::evaluate_ex(text, defaults, window);
        return answer.has_value() && !carries_settings(answer) ? answer.value().indent
                                                               : std::optional<core::VimIndent>{};
    };
    const core::ExWindowState plain{Appearance::dark};
    expect(
        indent_of("set sw=4 et", plain) == std::optional{core::VimIndent{4, true, false, false}} &&
            indent_of("set shiftwidth=2 expandtab sr", plain) ==
                std::optional{core::VimIndent{2, true, true, false}} &&
            indent_of("set sw=0", plain) == std::optional{core::VimIndent{0, false, false, false}},
        "set sw= et sr place the indent values without the saved settings");
    core::ExWindowState four{Appearance::dark};
    four.indent = core::VimIndent{4, true, true, false};
    expect(
        indent_of("set sw+=2", four) == std::optional{core::VimIndent{6, true, true, false}} &&
            indent_of("set et!", four) == std::optional{core::VimIndent{4, false, true, false}} &&
            indent_of("set invsr", four) == std::optional{core::VimIndent{4, true, false, false}} &&
            indent_of("set sw&", four) == std::optional{core::VimIndent{8, true, true, false}} &&
            indent_of("set et&", four) == std::optional{core::VimIndent{4, false, true, false}},
        "+= ! inv and & read the current indent values of the window");
    expect(message_of(core::evaluate_ex("set sw?", defaults, four)) == "shiftwidth=4" &&
               message_of(core::evaluate_ex("set sw", defaults, four)) == "shiftwidth=4" &&
               message_of(core::evaluate_ex("set et?", defaults, four)) == "expandtab=on" &&
               message_of(core::evaluate_ex("set nosr?", defaults, four)) == "shiftround=on" &&
               !core::evaluate_ex("set sw?", defaults, four).value().indent.has_value(),
           "a question answers the current value and places nothing");
    for (const auto text : {"set sw=abc", "set sw=", "set sw=4x", "set et=1", "set so=-1"})
    {
        expect(!core::evaluate_ex(text, defaults, four).has_value(),
               (std::string(text) + " is refused").c_str());
    }
    // 負・範囲の外の sw は Vim 9.1 と同じく E487 で断ったうえで sw を tabstop の 8 に戻す（R17 の
    // R3・実測 D:/NeNeNib/temp/r17-2091/measured.md）。答えは値と止まった理由の両方を持つ。
    for (const auto text :
         {"set sw=-1", "set sw-=100", "set sw=2147483648", "set ic sw=-1", "set sw=-1 sr!"})
    {
        const auto reset = core::evaluate_ex(text, defaults, four);
        expect(reset.has_value() && reset.value().stopped.has_value() &&
                   reset.value().indent == std::optional{core::VimIndent{8, true, true, false}},
               (std::string(text) + " is refused and puts shiftwidth back to 8").c_str());
    }
    verify_ex_set_smart_indent();
}

// `:set sw=4 et` は設定に置いて 1 回だけ保存する（settings.v8・ADR 0196 の 2026-12-09 の追補）。
// 問いは置いた値を答え、>> が 4 桁の空白で動く（#2088）。保存できなければ断って値を変えない。
void verify_ex_set_indent_controller()
{
    Editing editor;
    auto &controller = editor.controller();
    open_vim_document(editor, "a\nb");
    const auto writes = editor.settings().writes();
    static_cast<void>(run_ex(controller, "set sw=4 et"));
    const auto asked = run_ex(controller, "set sw? et?");
    expect(editor.settings().writes() == writes + 1 && asked.command_message.has_value() &&
               asked.command_message.value().text() == "shiftwidth=4 expandtab=on" &&
               editor.settings().written().value_or(core::default_editor_settings()).indent ==
                   core::VimIndent{.shift_width = 4, .expand_tab = true},
           "set sw=4 et saves the setting once and the query saves nothing");
    vim_replay(controller, ">>");
    expect(whole_vim_body(controller) == "    a\nb", ">> moves four spaces after set sw=4 et");
    const auto refused = run_ex(controller, "set sw=-1");
    const auto after = run_ex(controller, "set sw?");
    expect(refused.command_message.has_value() && after.command_message.has_value() &&
               after.command_message.value().text() == "shiftwidth=8",
           "a refused negative shiftwidth tells the failure and leaves shiftwidth at 8");
    editor.settings().fail(app::SettingsIssue{app::SettingsFailure::unwritable});
    static_cast<void>(run_ex(controller, "set sw=2 noet"));
    const auto kept = run_ex(controller, "set sw? et?");
    expect(kept.command_message.has_value() &&
               kept.command_message.value().text() == "shiftwidth=8 expandtab=on",
           "an indent that cannot be saved changes nothing");
}

// 保存する `:set`（字下げ・#2088 と 'whichwrap'・#2213・settings.v8 で保存に変えた）。
void verify_ex_set_window_memory()
{
    verify_ex_set_indent_controller();
    verify_ex_which_wrap();
    verify_ex_soft_tab();
}

// 複数の引数で 2 つ変えても保存は 1 回、止まった行は前の分を写してから断る（#1561）。
void verify_ex_set_arguments_controller()
{
    Editing editor;
    auto &controller = editor.controller();
    static_cast<void>(controller.apply_frame(app::SelectEditMode{EditMode::vim}));
    const auto both = run_ex(controller, "set ic scs");
    expect(both.settings.ignorecase && both.settings.smartcase && editor.settings().writes() == 1,
           "two arguments save once");
    const auto stopped = run_ex(controller, "set noic bogus");
    expect(!stopped.settings.ignorecase && editor.settings().writes() == 2 &&
               stopped.command_message.has_value(),
           "a stopped line keeps the earlier argument and tells the failure");
}

} // namespace

void verify_ex_settings()
{
    verify_ex_set_form_table();
    verify_palette_set_forms();
    verify_palette_set_value_staged();
    verify_palette_runs_only_settings();
    verify_palette_margin_in_ordinary_mode();
    verify_ex_set_arguments();
    verify_ex_set_short_names();
    verify_ex_set_indent_options();
    verify_ex_set_window_memory();
    verify_ex_set_fixed_options();
    verify_ex_set_arguments_controller();
    verify_font_sizes();
    verify_settings_loading();
    verify_settings_adjustment();
    verify_settings_failures();
    verify_ex_evaluation();
    verify_ex_rejections();
    verify_ex_long_set_arguments();
    verify_command_editing();
    verify_command_completions();
    verify_completion_common_prefix();
    verify_completion_window();
    verify_completion_candidate_boundaries();
    verify_input_history_entries();
    verify_input_history_walk();
    verify_command_line_history();
    verify_command_history_controller();
    verify_ex_controller();
    verify_guide_settings();
    verify_ex_input_isolation();
    verify_ex_tab_names();
    verify_ex_tab_arguments();
    verify_ex_clipboard_option();
    verify_ex_explorer_switch();
    verify_ex_explorer_root();
    verify_ex_search_case();
    verify_ex_smartcase();
    verify_ex_relativenumber();
    verify_ex_scrolloff();
    verify_ex_set_default();
    verify_ex_set_default_values();
    verify_ex_set_toggle();
    verify_ex_set_refused();
    verify_ex_command_table();
    verify_ex_window_recheck();
    verify_ex_ranges();
    verify_ex_range_only_requests();
    verify_ex_spaced_ranges();
    verify_ex_visual_range_refusal();
    verify_ex_range_only_lines();
    verify_ex_visual_range_cancel_and_count();
    verify_ex_operator_colon_typed();
    verify_ex_operator_colon_motion_and_cancel();
    verify_ex_operator_colon_refused_request();
    verify_ex_operator_colon_replaced_line();
    verify_ex_visual_range_keeps_selection();
    verify_ex_visual_range_selection_closes();
    verify_ex_visual_range_selection_leaves_tab();
    verify_ex_visual_range_selection_only_from_visual();
}
} // namespace nenenib::tests
