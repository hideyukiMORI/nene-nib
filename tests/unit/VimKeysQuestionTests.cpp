// scope `--vim-keys-question`（ADR 0210・#2476・施主決定 D162 / D170）。Vim のモードと Windows で
// 重なる 9 つの鍵の表・問いの面の配置・いつ聞くか・答えの保存と効き目を縛る。時計・ファイル・OS の
// クリップボードを使わない。
#include "AnswerVimKeys.hpp"
#include "AutosaveTick.hpp"
#include "BeginFind.hpp"
#include "CancelComposition.hpp"
#include "ChangeSetting.hpp"
#include "ClipboardAction.hpp"
#include "ClipboardOperation.hpp"
#include "CloseSettings.hpp"
#include "CloseVimKeys.hpp"
#include "CommandChoice.hpp"
#include "CommitText.hpp"
#include "ComposeText.hpp"
#include "Composition.hpp"
#include "ContextMenu.hpp"
#include "ContextMenuMode.hpp"
#include "DevicePixels.hpp"
#include "DisplayLanguage.hpp"
#include "Distribution.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorIntent.hpp"
#include "EditorOperation.hpp"
#include "EditorSettings.hpp"
#include "FocusVimKeysAnswer.hpp"
#include "ImeStance.hpp"
#include "IndentShift.hpp"
#include "InsertText.hpp"
#include "KeyChord.hpp"
#include "LayoutRect.hpp"
#include "MapRow.hpp"
#include "NewTab.hpp"
#include "Offset.hpp"
#include "OpenSettings.hpp"
#include "OperationBindings.hpp"
#include "OperationKey.hpp"
#include "OperationModes.hpp"
#include "PaletteMode.hpp"
#include "Scopes.hpp"
#include "ScrollVimKeys.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "SettingsFailure.hpp"
#include "SettingsRows.hpp"
#include "SettingsValue.hpp"
#include "ShiftIndent.hpp"
#include "StepSettings.hpp"
#include "TabCommand.hpp"
#include "TabKey.hpp"
#include "TabKeyTable.hpp"
#include "TestSupport.hpp"
#include "ToggleExplorer.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "VimKeyRows.hpp"
#include "VimKeysChoice.hpp"
#include "VimKeysColumns.hpp"
#include "VimKeysHeights.hpp"
#include "VimKeysLayout.hpp"
#include "VimKeysLayoutRequest.hpp"
#include "VimKeysPanel.hpp"
#include "VimKeysPart.hpp"
#include "VimKeysQuestion.hpp"
#include "VimMode.hpp"
#include "VimModeSet.hpp"
#include "VimTestSupport.hpp"
#include "WindowsTab.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <array>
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
namespace core = nenenib::core;
using core::EditorOperation;
using core::OperationModes;
using core::VimKeysChoice;

constexpr std::array<VimKeysChoice, 3> every_choice{VimKeysChoice::ask, VimKeysChoice::vim,
                                                    VimKeysChoice::windows};
constexpr app::SelectEditMode to_vim{core::EditMode::vim};
constexpr app::SelectEditMode to_ordinary{core::EditMode::ordinary};

[[nodiscard]] core::EditorSettings settings_with(VimKeysChoice choice)
{
    auto settings = core::default_editor_settings();
    settings.vim_keys = choice;
    return settings;
}

// ------------------------------------------------------------------ 鍵の表（決定 1）

// 面の表の 9 行のうち鍵のある 7 行と、鍵の表の vim_windows の行は同じ組。
void verify_rows_are_the_bindings()
{
    std::size_t bound = 0;
    for (const auto &row : core::vim_key_rows)
    {
        if (!row.binding.has_value())
        {
            continue;
        }
        ++bound;
        const auto &[chord, operation] = row.binding.value();
        expect(core::windows_operation_for(chord, VimKeysChoice::windows) ==
                   std::optional{operation},
               "a row of the question is a vim_windows row of the key table");
    }
    const auto windows_rows = std::ranges::count(
        core::operation_bindings, OperationModes::vim_windows, &core::OperationBinding::modes);
    expect(bound == 7 && windows_rows == 7, "the seven keys are the same in both tables");
}

[[nodiscard]] bool overlapping(const core::KeyChord &chord)
{
    return std::ranges::any_of(
        core::vim_key_rows, [&](const core::VimKeyRow &row)
        { return row.binding.has_value() && row.binding.value().first == chord; });
}

// 答えで変わるのは 9 つの鍵だけ。ask と vim は同じで、通常モードは答えに依らない。
void verify_other_keys_do_not_change()
{
    for (const auto &row : core::operation_bindings)
    {
        if (!row.chord.has_value())
        {
            continue;
        }
        const auto chord = row.chord.value();
        const auto vim = core::operation_for(chord, core::EditMode::vim, VimKeysChoice::vim);
        expect(core::operation_for(chord, core::EditMode::vim, VimKeysChoice::ask) == vim,
               "an unanswered question keeps every Vim key");
        const auto windows =
            core::operation_for(chord, core::EditMode::vim, VimKeysChoice::windows);
        expect(overlapping(chord) || windows == vim, "the other keys do not change");
        for (const auto choice : every_choice)
        {
            expect(core::operation_for(chord, core::EditMode::ordinary, choice) ==
                       core::operation_for(chord, core::EditMode::ordinary),
                   "the ordinary mode does not read the answer");
        }
    }
}

// 表の行を 1 つ足しても operation_available は変わらない（同じ操作の Vim の行が必ずある）。見せる
// 鍵は windows なら Windows の鍵。
void verify_windows_rows_have_a_vim_row()
{
    for (const auto &row : core::operation_bindings)
    {
        if (row.modes != OperationModes::vim_windows)
        {
            continue;
        }
        expect(core::operation_available(row.operation, core::EditMode::vim) &&
                   core::shown_chord(row.operation, core::EditMode::vim, VimKeysChoice::windows) ==
                       row.chord,
               "the operation is also a Vim operation and shows the Windows key");
        expect(core::shown_chord(row.operation, core::EditMode::vim, VimKeysChoice::ask) ==
                   core::shown_chord(row.operation, core::EditMode::vim),
               "the shown key does not change before the answer");
    }
    expect(
        core::tab_command_for(core::TabKey::control_w, core::EditMode::vim,
                              VimKeysChoice::windows) ==
                core::tab_command_for(core::TabKey::control_w, core::EditMode::ordinary) &&
            !core::tab_command_for(core::TabKey::control_w, core::EditMode::vim, VimKeysChoice::ask)
                 .has_value(),
        "Ctrl+W closes the tab only on the Windows side");
}

// INSERT の Ctrl+E は Windows の側に合わせた人だけの Emmet の展開で、問いの 9
// つには数えない（D189・ #2507）。NORMAL と VISUAL は窓の送りのまま、INSERT
// でもほかのキーは変わらない。
constexpr core::KeyChord control_e{true, false, core::OperationKey::e};

void expect_control_e(core::VimMode mode, VimKeysChoice choice, bool expands)
{
    expect(core::operation_for(control_e, core::EditMode::vim, choice, mode) ==
               (expands ? std::optional{EditorOperation::expand_abbreviation} : std::nullopt),
           "Ctrl+E expands only in INSERT on the Windows side");
    expect(core::shown_chord(EditorOperation::expand_abbreviation, core::EditMode::vim, choice,
                             mode) == (expands ? std::optional{control_e} : std::nullopt),
           "the shown key is the key that works");
}

void verify_insert_only_key()
{
    for (const auto choice : every_choice)
    {
        expect_control_e(core::VimMode::insert, choice, choice == VimKeysChoice::windows);
        for (const auto mode : {core::VimMode::normal, core::VimMode::visual,
                                core::VimMode::visual_line, core::VimMode::visual_block})
        {
            expect_control_e(mode, choice, false);
        }
    }
    expect(!overlapping(control_e), "the question keeps its nine rows");
    const bool others_stay = std::ranges::all_of(
        core::operation_bindings,
        [](const core::OperationBinding &row)
        {
            const auto taken = [&row](core::VimMode mode)
            {
                return core::operation_for(row.chord.value(), core::EditMode::vim,
                                           VimKeysChoice::windows, mode);
            };
            return !row.chord.has_value() || row.chord == control_e ||
                   taken(core::VimMode::insert) == taken(core::VimMode::normal);
        });
    expect(others_stay, "no other key depends on INSERT");
}

// F1 の一覧の行のキー。INSERT から開いた Windows の側の一覧だけが Ctrl+E を見せる。
void verify_listed_emmet_key()
{
    using core::ContextMenuMode;
    const auto listed = [](ContextMenuMode menu, VimKeysChoice keys)
    {
        const auto choices = core::operation_choices(
            "Emmet の省略記法を展開",
            core::PaletteMode{core::EditMode::vim, menu, core::Distribution::unpackaged, keys},
            core::DisplayLanguage::japanese);
        return choices.empty() ? std::string("-") : choices.front().key;
    };
    expect(listed(ContextMenuMode::vim_insert, VimKeysChoice::windows) == "Ctrl+E",
           "the list opened from INSERT shows the key that works");
    expect(listed(ContextMenuMode::vim_normal, VimKeysChoice::windows).empty() &&
               listed(ContextMenuMode::vim_insert, VimKeysChoice::vim).empty() &&
               listed(ContextMenuMode::vim_insert, VimKeysChoice::ask).empty(),
           "the list shows no key where Ctrl+E does something else");
}

void verify_tab_and_ime_rules()
{
    for (const auto mode : {core::VimMode::normal, core::VimMode::visual,
                            core::VimMode::visual_line, core::VimMode::visual_block})
    {
        expect(core::windows_tab_shifts(mode, VimKeysChoice::windows) &&
                   !core::windows_tab_shifts(mode, VimKeysChoice::vim) &&
                   !core::windows_tab_shifts(mode, VimKeysChoice::ask),
               "Tab shifts the lines only on the Windows side");
        expect(app::ime_stance_of({core::EditMode::vim, mode, VimKeysChoice::windows}, std::nullopt,
                                  false) == app::ImeStance::as_left &&
                   app::ime_stance_of({core::EditMode::vim, mode, VimKeysChoice::ask}, std::nullopt,
                                      false) == app::ImeStance::closed,
               "the IME stays as the user left it only on the Windows side");
    }
    expect(!core::windows_tab_shifts(core::VimMode::insert, VimKeysChoice::windows),
           "Tab types a tab in INSERT");
    expect(app::ime_stance_of({core::EditMode::vim, core::VimMode::normal, VimKeysChoice::windows},
                              std::nullopt, true) == app::ImeStance::closed,
           "the explorer keeps the IME closed");
}

// ------------------------------------------------------------------ 配置（決定 6）

[[nodiscard]] core::VimKeysLayout layout_in(const core::LayoutRect &area, std::uint32_t dpi,
                                            std::int32_t scroll)
{
    const auto line = core::to_pixels(18, dpi);
    core::VimKeysHeights heights{};
    heights.title = line;
    heights.description = line * 2;
    heights.header = line;
    heights.rows.fill(line);
    heights.lost = line * 2;
    heights.escape = line;
    const auto columns = core::vim_keys_columns(area, dpi, core::to_pixels(70, dpi));
    const auto button = core::to_pixels(120, dpi);
    return core::vim_keys_layout(
        core::VimKeysLayoutRequest{area, dpi, columns, heights, {button, button}, scroll});
}

[[nodiscard]] bool inside(const core::LayoutRect &inner, const core::LayoutRect &outer)
{
    return inner.left >= outer.left && inner.top >= outer.top && inner.right <= outer.right &&
           inner.bottom <= outer.bottom && inner.left < inner.right && inner.top < inner.bottom;
}

[[nodiscard]] core::VimKeysPart part_at_centre(const core::VimKeysLayout &layout,
                                               const core::LayoutRect &box)
{
    return core::vim_keys_hit(layout, (box.left + box.right) / 2, (box.top + box.bottom) / 2);
}

void verify_fixed_parts(const core::VimKeysLayout &layout, const core::LayoutRect &area)
{
    expect(inside(layout.card, area) && inside(layout.close, layout.card) &&
               inside(layout.clip, layout.card) && inside(layout.buttons[0], layout.card) &&
               inside(layout.buttons[1], layout.card),
           "the card, the close box and both buttons are inside the band");
    expect(layout.clip.bottom <= std::min(layout.buttons[0].top, layout.buttons[1].top),
           "the text never runs under the buttons");
    expect(part_at_centre(layout, layout.close) == core::VimKeysPart::close &&
               part_at_centre(layout, layout.buttons[0]) == core::VimKeysPart::vim_button &&
               part_at_centre(layout, layout.buttons[1]) == core::VimKeysPart::windows_button &&
               core::vim_keys_hit(layout, layout.card.left - 1, layout.card.top) ==
                   core::VimKeysPart::outside &&
               core::vim_keys_hit(layout, layout.card.left + 1, layout.card.top + 1) ==
                   core::VimKeysPart::card,
           "the hit test reads the same boxes");
}

// 広い窓では全部が見え、狭い窓では送って最後の行まで見える。×とボタンはいつでも帯の中。
void verify_layouts()
{
    for (const std::uint32_t dpi : {96U, 120U, 144U, 192U})
    {
        const core::LayoutRect wide{0, core::to_pixels(40, dpi), core::to_pixels(1280, dpi),
                                    core::to_pixels(776, dpi)};
        const auto shown = layout_in(wide, dpi, 0);
        verify_fixed_parts(shown, wide);
        expect(shown.scroll_limit == 0 && inside(shown.title, shown.clip) &&
                   inside(shown.escape, shown.clip),
               "everything is visible in a usual window");
        const core::LayoutRect narrow{0, core::to_pixels(40, dpi), core::to_pixels(360, dpi),
                                      core::to_pixels(176, dpi)};
        const auto top = layout_in(narrow, dpi, 0);
        verify_fixed_parts(top, narrow);
        const auto end = layout_in(narrow, dpi, top.scroll_limit + 1000);
        expect(top.scroll_limit > 0 && end.scroll == end.scroll_limit &&
                   end.escape.bottom <= end.clip.bottom,
               "the smallest window scrolls down to the last line");
        expect(core::vim_keys_scrolled(top, 0, -1) == 0 && core::vim_keys_scrolled(top, 0, 1) > 0 &&
                   core::vim_keys_scrolled(top, top.scroll_limit, 1) == top.scroll_limit &&
                   core::vim_keys_paged(top, 0, true) > 0 &&
                   core::vim_keys_paged(top, top.scroll_limit, false) < top.scroll_limit,
               "the scroll stays between the two ends");
        for (std::size_t column = 1; column < 3; ++column)
        {
            expect(core::vim_keys_cell(shown, shown.rows[0], column).left >=
                       core::vim_keys_cell(shown, shown.rows[0], column - 1).right,
                   "the columns do not overlap");
        }
    }
}

// 焦点のあるボタン・送り・最後に書いた答え（無ければ値なし）。
[[nodiscard]] std::optional<VimKeysChoice> focus_of(const EditorController &controller)
{
    return controller.vim_keys_question().transform([](const auto &question)
                                                    { return question.focused; });
}

[[nodiscard]] std::optional<std::int32_t> scroll_of(const EditorController &controller)
{
    return controller.vim_keys_question().transform([](const auto &question)
                                                    { return question.scroll; });
}

[[nodiscard]] std::optional<VimKeysChoice> written_answer(Editing &editing)
{
    return editing.settings().written().transform([](const auto &settings)
                                                  { return settings.vim_keys; });
}

// ------------------------------------------------------------------ いつ聞くか（決定 5）

// 答えていない人が Vim のモードに入ったときに 1 回だけ。Esc は答えではなく、同じ起動ではもう
// 聞かない。
void verify_asked_once()
{
    Editing editing;
    auto &controller = editing.controller();
    expect(!controller.frame().vim_keys_question.has_value(), "the first frame has no question");
    const auto asked = controller.apply_frame(to_vim);
    expect(asked.mode == core::EditMode::vim && asked.vim_keys_question.has_value() &&
               asked.vim_keys_question.value().focused == VimKeysChoice::vim &&
               !asked.vim_keys_question.value().from_settings &&
               asked.ime == app::ImeStance::closed,
           "the first switch to the Vim mode asks with the focus on Vim");
    const auto closed = controller.apply_frame(app::CloseVimKeys{});
    expect(!closed.vim_keys_question.has_value() && closed.mode == core::EditMode::vim &&
               closed.settings.vim_keys == VimKeysChoice::ask && editing.settings().writes() == 0,
           "Esc closes without an answer and writes nothing");
    static_cast<void>(controller.apply(to_ordinary));
    expect(!controller.apply_frame(to_vim).vim_keys_question.has_value(),
           "it is asked once in one start");
    Editing again;
    expect(again.controller().apply_frame(to_vim).vim_keys_question.has_value(),
           "the next start asks again");
}

// 打った鍵の入口（契約の harness の press_vim_key(s)）も同じく、答えずに閉じてから鍵を流す。
void verify_vim_key_closes()
{
    Editing editing;
    auto &controller = editing.controller();
    static_cast<void>(controller.apply(to_vim));
    vim_replay(controller, "ia");
    expect(!controller.vim_keys_question_open() && whole_vim_body(controller).starts_with("a"),
           "a Vim key that reaches the engine closes the question first");
    Editing normal;
    static_cast<void>(normal.controller().apply(to_vim));
    vim_normal(normal.controller(), "ib");
    expect(!normal.controller().vim_keys_question_open(), "so do the keys of :normal!");
}

void verify_not_asked()
{
    for (const auto choice : {VimKeysChoice::vim, VimKeysChoice::windows})
    {
        Editing editing(SettingsReading{settings_with(choice)});
        expect(!editing.controller().apply_frame(to_vim).vim_keys_question.has_value(),
               "an answered user is not asked");
    }
    Editing editing;
    static_cast<void>(editing.controller().apply(to_ordinary));
    expect(!editing.controller().vim_keys_question_open(), "the ordinary mode does not ask");
}

void verify_answer_is_saved()
{
    for (const auto choice : {VimKeysChoice::vim, VimKeysChoice::windows})
    {
        Editing editing;
        auto &controller = editing.controller();
        static_cast<void>(controller.apply(to_vim));
        static_cast<void>(controller.apply(app::FocusVimKeysAnswer{choice}));
        expect(focus_of(controller) == choice, "the focus moves to the other button");
        const auto answered = controller.apply_frame(app::AnswerVimKeys{choice});
        expect(!answered.vim_keys_question.has_value() && answered.settings.vim_keys == choice &&
                   editing.settings().writes() == 1 && written_answer(editing) == choice,
               "the answer takes effect and is written once");
    }
}

// 書けなくても面は閉じ、答えはこの起動の間だけ効く。1 行で知らせる。
void verify_failed_save()
{
    Editing editing;
    auto &controller = editing.controller();
    editing.settings().fail(app::SettingsFailure::unwritable);
    static_cast<void>(controller.apply(to_vim));
    const auto answered = controller.apply_frame(app::AnswerVimKeys{VimKeysChoice::windows});
    expect(!answered.vim_keys_question.has_value() &&
               answered.settings.vim_keys == VimKeysChoice::windows &&
               answered.command_message.has_value() &&
               answered.command_message.value().text() ==
                   core::ui_text(core::UiMessage::settings_unsaved, answered.language),
           "a failed save closes the question, keeps the answer and tells it in one line");
}

// 合図は閉じない。面が知らない使う人の操作は、答えずに閉じてから今までどおり動く。
void verify_other_intents()
{
    Editing editing;
    auto &controller = editing.controller();
    static_cast<void>(controller.apply(to_vim));
    static_cast<void>(controller.apply(app::WorkCompleted{}));
    static_cast<void>(controller.apply(app::AutosaveTick{}));
    static_cast<void>(controller.apply(app::ScrollVimKeys{12}));
    expect(scroll_of(controller) == 12, "a signal keeps the question open");
    const auto tabs = controller.apply_frame(app::NewTab{});
    expect(!tabs.vim_keys_question.has_value() && tabs.settings.vim_keys == VimKeysChoice::ask &&
               editing.settings().writes() == 0,
           "another operation closes it without an answer");
    static_cast<void>(controller.apply(app::AnswerVimKeys{VimKeysChoice::windows}));
    expect(controller.frame().settings.vim_keys == VimKeysChoice::ask,
           "an answer without the question does nothing");
}

// ------------------------------------------------------------------ 設定の面（決定 7）

void focus_setting(EditorController &controller, core::SettingsValue value)
{
    for (std::size_t step = 0; step < core::settings_rows.size() * 4; ++step)
    {
        const auto frame = controller.frame();
        const auto &panel = frame.settings_panel;
        if (panel.has_value() && panel.value().focused.has_value() &&
            panel.value().rows.at(panel.value().focused.value()).row.subject ==
                core::SettingsSubject{value})
        {
            return;
        }
        static_cast<void>(controller.apply(app::StepSettings{true}));
    }
    expect(false, "the settings panel has the row");
}

// 設定の面から開いた一覧は設定の面の上に重なり、答えても閉じても設定の面へ戻る。書くのは設定の面を
// 閉じるときの 1 回。
void verify_list_from_settings()
{
    Editing editing;
    auto &controller = editing.controller();
    static_cast<void>(controller.apply(app::OpenSettings{}));
    focus_setting(controller, core::SettingsValue::vim_keys_list);
    const auto listed = controller.apply_frame(app::ChangeSetting{true});
    expect(listed.vim_keys_question.has_value() && listed.vim_keys_question.value().from_settings &&
               listed.settings_panel.has_value(),
           "the list opens over the settings panel");
    const auto back = controller.apply_frame(app::CloseVimKeys{});
    expect(!back.vim_keys_question.has_value() && back.settings_panel.has_value(),
           "Esc returns to the settings panel");
    static_cast<void>(controller.apply(app::ChangeSetting{true}));
    const auto answered = controller.apply_frame(app::AnswerVimKeys{VimKeysChoice::windows});
    expect(answered.settings_panel.has_value() &&
               answered.settings.vim_keys == VimKeysChoice::windows &&
               editing.settings().writes() == 0,
           "the answer takes effect and the panel stays");
    static_cast<void>(controller.apply(app::CloseSettings{}));
    expect(editing.settings().writes() == 1, "closing the panel writes once");
    static_cast<void>(controller.apply(to_vim));
    expect(!controller.vim_keys_question_open(), "an answer from the settings is an answer");
}

void verify_setting_row()
{
    Editing editing;
    auto &controller = editing.controller();
    static_cast<void>(controller.apply(app::OpenSettings{}));
    focus_setting(controller, core::SettingsValue::vim_keys);
    const auto shown = controller.frame();
    const auto value = shown.settings_panel.transform(
        [](const auto &panel) { return panel.rows.at(panel.focused.value_or(0)).value; });
    expect(value.value_or("") ==
               core::ui_text(core::UiMessage::settings_vim_keys_vim, shown.language),
           "an unanswered row shows the keys in force");
    const auto changed = controller.apply_frame(app::ChangeSetting{true});
    expect(changed.settings.vim_keys == VimKeysChoice::windows, "the row changes the answer");
}

// ------------------------------------------------------------------ 効き目（決定 2〜4）

// 本文 body を Vim のモードで開き、答えを choice にした足場。
void open_with(Editing &editing, std::string body)
{
    open_vim_document(editing, std::move(body));
    expect(!editing.controller().vim_keys_question_open(), "an answered user sees no question");
}

[[nodiscard]] core::VimMode mode_of(EditorController &controller)
{
    return controller.vim_state().mode;
}

void verify_waits_keep_vim()
{
    Editing editing(SettingsReading{settings_with(VimKeysChoice::windows)});
    auto &controller = editing.controller();
    open_with(editing, "one two\nthree\n");
    expect(controller.vim_keys_in_effect() == VimKeysChoice::windows, "NORMAL reads the answer");
    // 次の 1 字・オペレータ・レジスタの名前の後・回数・イージーモーションの種類の途中。
    for (const std::string_view keys :
         {"f", "r", "\"", "<C-w>", "g", "d", "\"a", "3", "d2", "vi", "v3", "\\\\", "i<C-r>"})
    {
        vim_replay(controller, keys);
        expect(controller.vim_keys_in_effect() == VimKeysChoice::vim,
               "a pending key keeps the Vim keys");
        vim_replay(controller, "<Esc><Esc>");
        expect(controller.vim_keys_in_effect() == VimKeysChoice::windows,
               "the answer is back after the wait");
    }
    vim_replay(controller, "\\\\w");
    expect(controller.vim_state().easy_motion.has_value() &&
               controller.vim_keys_in_effect() == VimKeysChoice::vim,
           "the shown jump labels keep the Vim keys");
    vim_replay(controller, "<Esc>");
    vim_replay(controller, "i");
    expect(controller.vim_keys_in_effect() == VimKeysChoice::windows, "INSERT reads the answer");
    static_cast<void>(controller.apply(to_ordinary));
    expect(controller.vim_keys_in_effect() == VimKeysChoice::vim,
           "the ordinary mode does not read it");
}

// `map` の左辺の途中と、エクスプローラーに焦点がある間（決定 2）。
void verify_other_waits_keep_vim()
{
    auto settings = settings_with(VimKeysChoice::windows);
    settings.explorer = true;
    settings.maps = {
        core::MapRow{core::VimModeSet{false, true, false, false, false}, "jj", "<Esc>", false}};
    Editing editing(SettingsReading{settings});
    auto &controller = editing.controller();
    open_with(editing, "one\n");
    vim_replay(controller, "ij");
    expect(controller.vim_keys_in_effect() == VimKeysChoice::vim,
           "the first key of a mapped pair keeps the Vim keys");
    vim_replay(controller, "j");
    expect(mode_of(controller) == core::VimMode::normal &&
               controller.vim_keys_in_effect() == VimKeysChoice::windows,
           "the answer is back after the mapped pair");
    static_cast<void>(controller.apply(app::ToggleExplorer{}));
    expect(controller.explorer_focused() && controller.vim_keys_in_effect() == VimKeysChoice::vim,
           "the focused explorer does not read the answer");
}

// `Ctrl-w` の待ち（#2219・ADR 0148 の 2026-12-25 の追補）は重なる鍵の答えより先。窓の press_key は
// 待ちの鍵を先に engine へ送り、答えを引く後ろの表も待ちの間は Vim の側を答える。
void verify_window_wait_comes_first()
{
    auto settings = settings_with(VimKeysChoice::windows);
    settings.maps = {
        core::MapRow{core::VimModeSet{true, false, false, false, false}, "<C-w>m", "x", false}};
    for (const bool mapped : {false, true})
    {
        Editing editing(SettingsReading{mapped ? settings : settings_with(VimKeysChoice::windows)});
        auto &controller = editing.controller();
        open_with(editing, "one two\nthree\n");
        vim_replay(controller, "<C-w>");
        const auto keys = controller.vim_keys_in_effect();
        expect(controller.vim_window_waits() && keys == VimKeysChoice::vim,
               "the wait of control-w comes before the Windows keys");
        for (const auto &row : core::vim_key_rows)
        {
            expect(!row.binding.has_value() ||
                       !core::windows_operation_for(row.binding.value().first, keys).has_value(),
                   "no overlapping key leaves for Windows during the wait");
        }
        vim_replay(controller, "<C-w>");
        expect(!controller.vim_window_waits() &&
                   controller.vim_keys_in_effect() == VimKeysChoice::windows,
               "the answer is back after the window command");
    }
}

// ------------------------------------------------------------------ 開いたままの IME（決定 3）

constexpr std::string_view no_notice = "-";

[[nodiscard]] app::ComposeText composing(std::string utf8)
{
    return app::ComposeText{core::Composition{std::move(utf8), {}, core::Offset{0}}};
}

[[nodiscard]] std::string notice_after(EditorController &controller,
                                       const app::EditorIntent &intent)
{
    static_cast<void>(controller.apply(intent));
    const auto message = controller.frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string(no_notice);
}

[[nodiscard]] std::string ime_notice(std::string_view mode)
{
    return core::ui_text_filled(core::UiMessage::notice_ime_ignored,
                                core::DisplayLanguage::japanese, {mode});
}

// 捨てられる変換の始まりに 1 行だけ。続きと確定では出し直さず、消しもしない。
void verify_ime_notice_once()
{
    Editing editing(SettingsReading{settings_with(VimKeysChoice::windows)});
    auto &controller = editing.controller();
    open_with(editing, "one\n");
    const auto normal = ime_notice("NORMAL");
    expect(notice_after(controller, composing("あ")) == normal && !controller.is_composing() &&
               controller.dropping_composition(),
           "a composition dropped in NORMAL is told");
    static_cast<void>(controller.apply(app::EditorIntent{app::CancelComposition{}}));
    expect(!controller.dropping_composition(), "the end of the composition is noted");
    static_cast<void>(notice_after(controller, composing("あ")));
    expect(notice_after(controller, composing("あい")) == normal &&
               notice_after(controller, app::CommitText{"愛"}) == normal &&
               !controller.dropping_composition() && whole_vim_body(controller) == "one\n",
           "the same composition keeps the one notice and the body stays");
    vim_replay(controller, "l");
    expect(!controller.frame().command_message.has_value(), "the next key takes the notice away");
    expect(notice_after(controller, app::CommitText{"愛"}) == normal,
           "a commit without a composition is told too");
    vim_replay(controller, "v");
    expect(notice_after(controller, composing("あ")) == ime_notice("VISUAL"),
           "the notice names the mode of the status bar");
    static_cast<void>(controller.apply(app::CancelComposition{}));
    vim_replay(controller, "<Esc>i");
    expect(notice_after(controller, composing("あ")) == no_notice && controller.is_composing() &&
               notice_after(controller, app::CommitText{"あ"}) == no_notice &&
               whole_vim_body(controller) != "one\n",
           "INSERT takes the text without a notice");
}

// 今までの答えの人と、面に焦点がある間は、今までどおり黙って捨てる。
void verify_ime_stays_quiet()
{
    for (const auto choice : {VimKeysChoice::ask, VimKeysChoice::vim})
    {
        Editing editing(SettingsReading{settings_with(choice)});
        auto &controller = editing.controller();
        open_vim_document(editing, "one\n");
        expect(notice_after(controller, composing("あ")) == no_notice &&
                   notice_after(controller, app::CommitText{"あ"}) == no_notice &&
                   whole_vim_body(controller) == "one\n",
               "the Vim side drops the text without a notice");
    }
    auto settings = settings_with(VimKeysChoice::windows);
    settings.explorer = true;
    Editing editing(SettingsReading{settings});
    auto &controller = editing.controller();
    open_with(editing, "one\n");
    static_cast<void>(controller.apply(app::ToggleExplorer{}));
    expect(controller.explorer_focused() &&
               notice_after(controller, composing("あ")) == no_notice &&
               notice_after(controller, app::CommitText{"あ"}) == no_notice,
           "the focused explorer drops the text without a notice");
}

void verify_select_all_and_cut()
{
    Editing editing(SettingsReading{settings_with(VimKeysChoice::windows)});
    auto &controller = editing.controller();
    open_with(editing, "one\ntwo\n");
    static_cast<void>(controller.apply(app::SelectAll{}));
    expect(mode_of(controller) == core::VimMode::visual, "Ctrl+A selects in VISUAL");
    static_cast<void>(controller.apply(app::ClipboardAction{app::ClipboardOperation::cut}));
    expect(mode_of(controller) == core::VimMode::normal &&
               editing.clipboard().read() == Content{std::string("one\ntwo")} &&
               whole_vim_body(controller) == "\n",
           "Ctrl+X cuts every character but the last line break (Vim's v$ on the last line)");
    vim_replay(controller, "u");
    vim_replay(controller, "i");
    static_cast<void>(controller.apply(app::SelectAll{}));
    expect(mode_of(controller) == core::VimMode::visual, "Ctrl+A in INSERT also selects");
}

// 選択の無い切り取りは通常モードの 1 本（設計席の決め 2）と同じ結果。
void verify_cut_without_selection()
{
    Editing vim(SettingsReading{settings_with(VimKeysChoice::windows)});
    open_with(vim, "one\ntwo\n");
    static_cast<void>(vim.controller().apply(app::ClipboardAction{app::ClipboardOperation::cut}));
    Editing ordinary;
    open_vim_document(ordinary, "one\ntwo\n");
    static_cast<void>(ordinary.controller().apply(to_ordinary));
    static_cast<void>(
        ordinary.controller().apply(app::ClipboardAction{app::ClipboardOperation::cut}));
    expect(whole_vim_body(vim.controller()) == whole_vim_body(ordinary.controller()) &&
               vim.clipboard().read() == ordinary.clipboard().read(),
           "Ctrl+X without a selection does what the ordinary mode does");
}

void verify_paste()
{
    Editing editing(SettingsReading{settings_with(VimKeysChoice::windows)});
    auto &controller = editing.controller();
    open_with(editing, "ab\n");
    editing.clipboard().hold(Content{std::string("XY")});
    static_cast<void>(controller.apply(app::ClipboardAction{app::ClipboardOperation::paste}));
    expect(whole_vim_body(controller).starts_with("aXYb"), "Ctrl+V pastes in NORMAL");
    vim_replay(controller, "0v");
    static_cast<void>(controller.apply(app::ClipboardAction{app::ClipboardOperation::paste}));
    expect(whole_vim_body(controller).starts_with("XYXYb") &&
               mode_of(controller) == core::VimMode::normal,
           "Ctrl+V replaces the VISUAL selection");
    expect(editing.clipboard().read() == Content{std::string("XY")},
           "the replaced text does not go to the clipboard");
    vim_replay(controller, "0i");
    static_cast<void>(controller.apply(app::ClipboardAction{app::ClipboardOperation::paste}));
    expect(whole_vim_body(controller).starts_with("XYXYXYb") &&
               mode_of(controller) == core::VimMode::insert,
           "Ctrl+V pastes in INSERT");
}

// Tab の字下げは Vim の `>>` `<<` `>` `<` と同じ 1 本（undo も 1 回）。
void verify_tab()
{
    Editing editing(SettingsReading{settings_with(VimKeysChoice::windows)});
    auto &controller = editing.controller();
    open_with(editing, "one\ntwo\n");
    const app::ShiftIndent deeper{core::IndentShift::deeper};
    const app::ShiftIndent shallower{core::IndentShift::shallower};
    static_cast<void>(controller.apply(deeper));
    expect(whole_vim_body(controller).starts_with("\tone\ntwo"), "Tab indents the line");
    static_cast<void>(controller.apply(shallower));
    expect(whole_vim_body(controller).starts_with("one\ntwo"), "Shift+Tab takes it back");
    vim_replay(controller, "Vj");
    static_cast<void>(controller.apply(deeper));
    expect(whole_vim_body(controller).starts_with("\tone\n\ttwo"), "Tab indents the selection");
    vim_replay(controller, "u");
    expect(whole_vim_body(controller).starts_with("one\ntwo"), "one undo takes both lines back");
}

// 録画と `.` には Vim の鍵の列として残り、同じ字下げを繰り返す。
void verify_macro_and_dot()
{
    Editing editing(SettingsReading{settings_with(VimKeysChoice::windows)});
    auto &controller = editing.controller();
    open_with(editing, "one\ntwo\nthree\n");
    vim_replay(controller, "qa");
    static_cast<void>(controller.apply(app::ShiftIndent{core::IndentShift::deeper}));
    vim_replay(controller, "jq@a");
    expect(whole_vim_body(controller).starts_with("\tone\n\ttwo\nthree"),
           "a recorded Tab indents again when the macro runs");
    vim_replay(controller, ".");
    expect(whole_vim_body(controller).starts_with("\tone\n\ttwo\n\tthree"),
           "the dot repeats the indent");
}

// `/` の行を開くのは今までの「探す」と同じ 1 本。
void verify_find()
{
    Editing editing(SettingsReading{settings_with(VimKeysChoice::windows)});
    auto &controller = editing.controller();
    open_with(editing, "one two\n");
    vim_replay(controller, "i");
    const auto shown = controller.apply_frame(app::BeginFind{});
    expect(shown.command_line.has_value() && mode_of(controller) == core::VimMode::normal,
           "Ctrl+F in INSERT opens the search line");
}

// 一覧と右クリックのメニューの鍵も同じ表から出る。
void verify_shown_menu_keys()
{
    const auto shown = [](EditorOperation operation, VimKeysChoice keys)
    { return core::context_menu_key(operation, core::ContextMenuMode::vim_normal, keys); };
    expect(shown(EditorOperation::paste, VimKeysChoice::windows) == "Ctrl+V" &&
               shown(EditorOperation::select_all, VimKeysChoice::windows) == "Ctrl+A" &&
               shown(EditorOperation::paste, VimKeysChoice::ask) ==
                   shown(EditorOperation::paste, VimKeysChoice::vim) &&
               shown(EditorOperation::paste, VimKeysChoice::vim) != "Ctrl+V",
           "the menu shows the key that works");
}
} // namespace

void verify_vim_keys_question_scope()
{
    verify_rows_are_the_bindings();
    verify_other_keys_do_not_change();
    verify_windows_rows_have_a_vim_row();
    verify_insert_only_key();
    verify_listed_emmet_key();
    verify_tab_and_ime_rules();
    verify_layouts();
    verify_asked_once();
    verify_vim_key_closes();
    verify_not_asked();
    verify_answer_is_saved();
    verify_failed_save();
    verify_other_intents();
    verify_list_from_settings();
    verify_setting_row();
    verify_waits_keep_vim();
    verify_other_waits_keep_vim();
    verify_window_wait_comes_first();
    verify_ime_notice_once();
    verify_ime_stays_quiet();
    verify_select_all_and_cut();
    verify_cut_without_selection();
    verify_paste();
    verify_tab();
    verify_macro_and_dot();
    verify_find();
    verify_shown_menu_keys();
}
} // namespace nenenib::tests
