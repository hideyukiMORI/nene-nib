// scope `--typing-sound`（ADR 0211・#2249 ）。タイプライターの音の純関数
// （`features=` の名前の読み書き・音の番号の選び・Vim の鍵の合図）と、
// どの打鍵で鳴るか・鳴らないかの表（通常モード・Vim・IME・入力行・再生・枠）、鳴らす時（frame
// の後）と port を呼ばない道。音は出さない（替え玉
// ScriptedTypingSound）。時計・乱数・ファイルを読まない。
#include "AdjustFontSize.hpp"
#include "Appearance.hpp"
#include "AutosaveTick.hpp"
#include "CancelComposition.hpp"
#include "CancelSelection.hpp"
#include "CaretMotion.hpp"
#include "ChangeSetting.hpp"
#include "ChooseCompletion.hpp"
#include "ClipboardAction.hpp"
#include "ClipboardOperation.hpp"
#include "CloseSettings.hpp"
#include "CommandText.hpp"
#include "CommitText.hpp"
#include "ComposeText.hpp"
#include "DeleteDirection.hpp"
#include "DeleteText.hpp"
#include "DeleteUnit.hpp"
#include "DisplayLanguage.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "ExResult.hpp"
#include "ExWindowState.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "FilterSettings.hpp"
#include "FirstFramePresented.hpp"
#include "FontFamilies.hpp"
#include "FontSizeAdjustment.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentShift.hpp"
#include "InsertDateTime.hpp"
#include "InsertText.hpp"
#include "KeyPress.hpp"
#include "MapRow.hpp"
#include "MapTimeout.hpp"
#include "MoveCaret.hpp"
#include "NewLine.hpp"
#include "Nibrc.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenCompletion.hpp"
#include "OpenDocument.hpp"
#include "OpenSettings.hpp"
#include "PasteCommand.hpp"
#include "Scopes.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "SettingsChoices.hpp"
#include "SettingsPreset.hpp"
#include "SettingsRow.hpp"
#include "SettingsRows.hpp"
#include "SettingsSubject.hpp"
#include "SettingsValue.hpp"
#include "SettingsView.hpp"
#include "ShiftIndent.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "SwitchPane.hpp"
#include "TestSupport.hpp"
#include "ThemeCatalog.hpp"
#include "TypingSound.hpp"
#include "TypingSoundCue.hpp"
#include "TypingSoundKind.hpp"
#include "TypingSoundMaterial.hpp"
#include "TypingSoundState.hpp"
#include "TypingSounds.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "UserSnippetRead.hpp"
#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimModeSet.hpp"
#include "VimOptions.hpp"
#include "VimSpecialKey.hpp"
#include "VimTestSupport.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
using core::TypingSoundCue;
using core::TypingSoundKind;
using core::TypingSoundMaterial;

[[nodiscard]] core::EditorSettings sound_on()
{
    return core::typewriter_switched(core::default_editor_settings(), true);
}

[[nodiscard]] SettingsReading reading_of(core::EditorSettings settings)
{
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

// frame を 1 枚出した後に鳴った音。k = 打鍵・e = 消し・n = 改行。
[[nodiscard]] std::string heard(Editing &editing)
{
    editing.controller().play_typing_sounds();
    std::string sounds;
    for (const core::TypingSound sound : editing.typing_sound().take_played())
    {
        switch (sound.cue)
        {
        case TypingSoundCue::key:
            sounds += 'k';
            break;
        case TypingSoundCue::erase:
            sounds += 'e';
            break;
        case TypingSoundCue::line_break:
            sounds += 'n';
            break;
        }
    }
    return sounds;
}

template <typename Intent> [[nodiscard]] std::string heard_after(Editing &editing, Intent intent)
{
    applied(editing.controller(), std::move(intent));
    return heard(editing);
}

// 1 鍵ごとに frame を 1 枚出す。
[[nodiscard]] std::string struck(Editing &editing, std::string_view keys)
{
    std::string sounds;
    for (const auto &key : vim_keys_of(keys))
    {
        sounds += heard_after(editing, app::VimKeyPress{key});
    }
    return sounds;
}

// ---------------------------------------------------------------- core

void verify_sound_names()
{
    const auto settings = core::default_editor_settings();
    expect(!core::typewriter_sound_of(settings).has_value() &&
               core::typewriter_kind_of(settings) == TypingSoundKind::portable,
           "the typewriter sound is off by default and the first kind is chosen");
    const auto on = core::typewriter_switched(settings, true);
    expect(on.features.back() == "typewriter" &&
               core::typewriter_sound_of(on) == std::optional{TypingSoundKind::portable},
           "features=typewriter alone sounds the first kind");
    const auto office = core::typewriter_kind_chosen(on, TypingSoundKind::office);
    const auto electric = core::typewriter_kind_chosen(office, TypingSoundKind::electric);
    expect(core::typewriter_sound_of(office) == std::optional{TypingSoundKind::office} &&
               core::typewriter_sound_of(electric) == std::optional{TypingSoundKind::electric} &&
               !core::feature_enabled(electric, core::EditorFeature::typewriter_office),
           "choosing a kind drops the names of the other kinds");
    expect(core::typewriter_kind_chosen(electric, TypingSoundKind::portable).features ==
               on.features,
           "choosing the first kind leaves no kind name");
    const auto silent = core::typewriter_switched(electric, false);
    expect(!core::typewriter_sound_of(silent).has_value() &&
               core::typewriter_kind_of(silent) == TypingSoundKind::electric,
           "turning the sound off keeps the chosen kind");
}

void verify_sound_names_by_hand()
{
    auto settings = core::default_editor_settings();
    settings.features = {"unknown_name", "typewriter_electric", "typewriter_office", "typewriter"};
    expect(core::typewriter_sound_of(settings) == std::optional{TypingSoundKind::office},
           "with two kinds written by hand the earlier row of the table wins");
    const auto chosen = core::typewriter_kind_chosen(settings, TypingSoundKind::electric);
    expect(chosen.features ==
               std::vector<std::string>{"unknown_name", "typewriter", "typewriter_electric"},
           "choosing a kind leaves one kind name and the unknown names");
    settings.features = {"typewriter_future", "typewriter"};
    expect(core::typewriter_sound_of(settings) == std::optional{TypingSoundKind::portable},
           "an unknown kind name reads as the first kind");
    settings.features = {"typewriter_office"};
    expect(!core::typewriter_sound_of(settings).has_value(), "a kind name alone stays silent");
}

[[nodiscard]] bool named_in(const std::vector<std::string> &names, std::string_view part)
{
    return std::ranges::any_of(names, [part](const std::string &name)
                               { return name.find(part) != std::string::npos; });
}

// `:set` と機能の表。種類は 1 つだけオンになる。
void verify_sound_options()
{
    const auto evaluated = [](std::string_view line, const core::EditorSettings &settings)
    { return core::evaluate_ex(line, settings, core::Appearance::dark); };
    const auto off = core::default_editor_settings();
    const auto on = evaluated("set typewriter", off);
    expect(on.has_value() && on.value().asks_typing_sound && on.value().settings.has_value() &&
               core::typewriter_sound_of(on.value().settings.value_or(off)).has_value(),
           ":set typewriter turns the sound on");
    const auto electric =
        evaluated("set typewriter_electric",
                  core::typewriter_kind_chosen(sound_on(), TypingSoundKind::office));
    expect(electric.has_value() && electric.value().asks_typing_sound &&
               electric.value().settings.value_or(off).features ==
                   std::vector<std::string>{"typewriter", "typewriter_electric"},
           ":set of a kind drops the other kind");
    const auto silent = evaluated("set notypewriter", sound_on());
    expect(silent.has_value() && !silent.value().asks_typing_sound &&
               silent.value().settings.value_or(sound_on()).features.empty(),
           ":set notypewriter turns the sound off without a notice");
    const auto asked = evaluated("set typewriter?", off);
    expect(asked.has_value() && !asked.value().asks_typing_sound &&
               !asked.value().settings.has_value(),
           "asking the value changes nothing");
    const auto several = evaluated("set typewriter nolist", off);
    expect(several.has_value() && several.value().asks_typing_sound,
           "the sound among several options is still told");
    expect(core::same_settings(core::preset_applied(sound_on(), core::SettingsPreset::speed_first),
                               core::preset_applied(sound_on(), core::SettingsPreset::all_on)) ==
                   false &&
               core::typewriter_sound_of(
                   core::preset_applied(sound_on(), core::SettingsPreset::speed_first))
                   .has_value() &&
               !core::typewriter_sound_of(core::preset_applied(off, core::SettingsPreset::all_on))
                    .has_value(),
           "no preset switches the sound");
}

// 音の入っていないビルドでは、候補・「〜ですか」・設定の行に出さない（ADR 0211・採用案 §3.3）。
void verify_sound_offers()
{
    const auto &themes = core::ThemeCatalog::builtins();
    expect(!named_in(core::ex_command_candidates(), "typewriter") &&
               !named_in(core::command_completions("set ty", themes), "typewriter") &&
               !named_in(core::vim_option_suggestions(), "typewriter"),
           "a build without sounds offers no typewriter name");
    const auto completed = core::command_completions(
        "set typewriter", themes, core::FontFamilies::none(), TypingSoundMaterial::included);
    expect(completed == std::vector<std::string>{"set typewriter", "set typewriter_office",
                                                 "set typewriter_electric"} &&
               named_in(core::ex_command_candidates(themes, TypingSoundMaterial::included),
                        "set notypewriter") &&
               named_in(core::vim_option_suggestions(TypingSoundMaterial::included), "typewriter"),
           "a build with sounds completes the typewriter names");
    std::size_t hidden = 0;
    bool every = true;
    for (const auto &row : core::settings_rows)
    {
        hidden += core::settings_row_offered(row, TypingSoundMaterial::absent) ? 0U : 1U;
        every = every && core::settings_row_offered(row, TypingSoundMaterial::included);
    }
    expect(every && hidden == 2, "a build without sounds hides exactly the two sound rows");
}

// 選ぶ欄と `.nibrc` の行の番号。
void verify_sound_kind_row()
{
    using core::SettingsValue;
    const auto value = SettingsValue::typing_sound_kind;
    const auto on = sound_on();
    const auto office = core::settings_value_stepped(on, value, true, std::nullopt);
    expect(core::typewriter_kind_of(office) == TypingSoundKind::office &&
               core::typewriter_kind_of(core::settings_value_stepped(
                   on, value, false, std::nullopt)) == TypingSoundKind::electric &&
               core::settings_choice_position(office, value, std::nullopt) ==
                   std::optional<std::size_t>{1},
           "the kind row walks the kinds and comes around");
    const auto chosen = core::settings_choice_applied(office, value, 2, std::nullopt);
    expect(core::typewriter_sound_of(chosen) == std::optional{TypingSoundKind::electric} &&
               core::settings_value_text(chosen, value, core::DisplayLanguage::english) ==
                   "Electric" &&
               core::settings_choice_texts(chosen, value, std::nullopt,
                                           core::DisplayLanguage::english) ==
                   std::vector<std::string>{"Portable", "Office", "Electric"},
           "a chosen kind is the only one and has its name");
    const auto lines =
        core::nibrc_settings_lines("set typewriter\nset typewriter_office\n"
                                   "set typewriter_electric\n",
                                   core::default_editor_settings(), core::ExWindowState{});
    const auto line_of = [&lines](const core::SettingsSubject &subject)
    {
        const auto row =
            std::ranges::find(core::settings_rows, subject, &core::SettingsRow::subject);
        return lines.at(static_cast<std::size_t>(row - core::settings_rows.begin()));
    };
    expect(line_of(core::EditorFeature::typewriter) == 1 && line_of(value) == 3,
           "the rows show the .nibrc line that decides them");
}

void verify_sound_variants()
{
    std::array<std::size_t, 4> counts{};
    std::optional<std::uint8_t> last;
    bool differs = true;
    for (std::uint32_t serial = 1; serial <= 400; ++serial)
    {
        const auto variant = core::typing_sound_variant(TypingSoundCue::key, serial, last);
        differs = differs && last != std::optional{variant};
        ++counts.at(variant);
        last = variant;
    }
    expect(differs, "the same key sound never comes twice in a row");
    expect(counts.at(0) > 50 && counts.at(1) > 50 && counts.at(2) > 50 && counts.at(3) > 50,
           "all four key sounds are used");
    expect(core::typing_sound_variant(TypingSoundCue::key, 7, std::nullopt) ==
               core::typing_sound_variant(TypingSoundCue::key, 7, std::nullopt),
           "the choice is decided by the keystroke number");
    expect(core::typing_sound_variant(TypingSoundCue::erase, 5, std::uint8_t{0}) == 0 &&
               core::typing_sound_variant(TypingSoundCue::line_break, 6, std::uint8_t{0}) == 0,
           "the erase and the line break have one sound each");
}

void verify_vim_key_cues()
{
    using core::VimSpecialKey;
    const auto cue = [](core::VimKey key) { return core::vim_typing_cue(key); };
    expect(cue(core::VimCharacter{U'あ'}) == std::optional{TypingSoundCue::key} &&
               cue(core::VimCharacter{U'\t'}) == std::optional{TypingSoundCue::key},
           "a character and a tab are key strokes");
    expect(cue(VimSpecialKey::enter) == std::optional{TypingSoundCue::line_break} &&
               cue(core::VimCharacter{U'\n'}) == std::optional{TypingSoundCue::line_break},
           "Enter and Ctrl-j break the line");
    for (const auto key : {VimSpecialKey::backspace, VimSpecialKey::delete_key,
                           VimSpecialKey::control_w, VimSpecialKey::control_u})
    {
        expect(cue(key) == std::optional{TypingSoundCue::erase}, "the erasing keys erase");
    }
    for (const auto key : {VimSpecialKey::escape, VimSpecialKey::arrow_left, VimSpecialKey::home,
                           VimSpecialKey::control_n, VimSpecialKey::control_r,
                           VimSpecialKey::control_t, VimSpecialKey::control_d})
    {
        expect(!cue(key).has_value(), "moving, completing, register and shift keys are silent");
    }
}

// ---------------------------------------------------------------- 通常モード

void verify_ordinary_typing()
{
    Editing editing(reading_of(sound_on()));
    expect(heard_after(editing, app::InsertText{"a"}) == "k", "a typed character sounds the key");
    expect(heard_after(editing, app::InsertText{""}).empty(),
           "a keystroke that leaves the text unchanged is silent");
    expect(heard_after(editing, app::NewLine{}) == "n", "Enter sounds the carriage and the bell");
    expect(heard_after(editing, app::DeleteText{core::DeleteDirection::backward,
                                                core::DeleteUnit::character}) == "e",
           "Backspace sounds the lighter erase");
    expect(heard_after(editing, app::DeleteText{core::DeleteDirection::backward,
                                                core::DeleteUnit::word}) == "e",
           "Ctrl+Backspace sounds the erase");
    expect(heard_after(editing, app::DeleteText{core::DeleteDirection::backward,
                                                core::DeleteUnit::character})
                   .empty() &&
               heard_after(editing, app::DeleteText{core::DeleteDirection::forward,
                                                    core::DeleteUnit::character})
                   .empty(),
           "Backspace and Delete with nothing to erase are silent");
}

void verify_ordinary_tab()
{
    Editing editing(reading_of(sound_on()));
    expect(heard_after(editing, app::ShiftIndent{core::IndentShift::deeper}) == "k",
           "Tab sounds the key");
    expect(heard_after(editing, app::ShiftIndent{core::IndentShift::shallower}) == "k",
           "Shift+Tab that removes an indent sounds the key");
    expect(heard_after(editing, app::ShiftIndent{core::IndentShift::shallower}).empty(),
           "Shift+Tab with no indent is silent");
    auto spaces = sound_on();
    spaces.indent.expand_tab = true;
    spaces.indent.shift_width = 4;
    Editing spaced(reading_of(std::move(spaces)));
    expect(heard_after(spaced, app::ShiftIndent{core::IndentShift::deeper}) == "k",
           "Tab that puts spaces sounds the key once");
}

// 使う人の打鍵でない変更と、動くだけの鍵。
void verify_ordinary_silence()
{
    Editing editing(reading_of(sound_on()));
    applied(editing.controller(), app::InsertText{"alpha al"});
    static_cast<void>(heard(editing));
    editing.clipboard().hold(std::string("pasted"));
    expect(heard_after(editing, app::PasteCommand{}).empty(), "a paste is silent");
    expect(heard_after(editing, app::HistoryAction{core::HistoryDirection::undo}).empty() &&
               heard_after(editing, app::HistoryAction{core::HistoryDirection::redo}).empty() &&
               heard_after(editing, app::HistoryAction{core::HistoryDirection::undo}).empty(),
           "undo and redo are silent");
    expect(heard_after(editing, app::MoveCaret{core::CaretMotion::previous_character,
                                               core::SelectionAnchoring::collapse})
                   .empty() &&
               heard_after(editing, app::MoveCaret{core::CaretMotion::line_end,
                                                   core::SelectionAnchoring::collapse})
                   .empty() &&
               heard_after(editing, app::CancelSelection{}).empty(),
           "keys that only move are silent");
    expect(heard_after(editing, app::InsertDateTime{}).empty(), "the inserted date is silent");
    applied(editing.controller(), app::SelectAll{});
    expect(heard_after(editing, app::ClipboardAction{app::ClipboardOperation::cut}).empty() &&
               editing.controller().text().text().empty(),
           "a cut is silent");
}

void open_html(Editing &editing, std::string_view text)
{
    constexpr std::string_view path = "C:\\work\\page.html";
    editing.files().hold_at(std::string(path), Bytes{std::string(text)});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(path).value()});
}

// 1 回目の OpenCompletion はスニペットのフォルダを読ませるだけで、読み終えてから面が出る。
void verify_ordinary_completion()
{
    Editing editing(reading_of(sound_on()));
    open_html(editing, "");
    applied(editing.controller(), app::InsertText{"links li"});
    applied(editing.controller(), app::OpenCompletion{});
    editing.snippets().serve(core::user_snippet_book({}));
    applied(editing.controller(), app::WorkCompleted{});
    applied(editing.controller(), app::OpenCompletion{});
    static_cast<void>(heard(editing));
    const bool opened = editing.controller().completion_open();
    const auto chosen = heard_after(editing, app::ChooseCompletion{});
    expect(opened, "the completion list opens with the sound on");
    expect(chosen.empty(), "confirming a completion is silent");
    expect(editing.controller().text().text() == "links links",
           "the confirmed completion is in the text");
}

void verify_closing_tag_sounds_once()
{
    Editing editing(reading_of(sound_on()));
    open_html(editing, "");
    applied(editing.controller(), app::InsertText{"<b"});
    static_cast<void>(heard(editing));
    applied(editing.controller(), app::InsertText{">"});
    editing.controller().play_typing_sounds();
    expect(editing.typing_sound().take_played().size() == 1 &&
               editing.controller().text().text() == "<b></b>",
           "the closing tag put in by itself adds no sound to the typed >");
}

void verify_expansions()
{
    Editing editing(reading_of(sound_on()));
    open_html(editing, "");
    applied(editing.controller(), app::InsertText{"ul>li*2"});
    static_cast<void>(heard(editing));
    expect(heard_after(editing, app::ShiftIndent{core::IndentShift::deeper}).empty() &&
               editing.controller().text().text().starts_with("<ul>"),
           "Tab that expands an abbreviation is silent");
    expect(heard_after(editing, app::ShiftIndent{core::IndentShift::deeper}).empty(),
           "Tab that walks the fields is silent");
}

// 時刻 at の通知でキーを押し（続け）、意図を 1
// つ流して鳴った音。時刻は値で与える（時計は読まない）。
template <typename Intent>
[[nodiscard]] std::string held_at(Editing &editing, app::KeyPress press, std::uint32_t at,
                                  const Intent &intent)
{
    editing.controller().hold_key(press, at);
    return heard_after(editing, intent);
}

// 1 度押し、500 ms 後から step ごとに count 回繰り返した間に鳴った音。
template <typename Intent>
[[nodiscard]] std::string held_down(Editing &editing, std::uint32_t step, std::uint32_t count,
                                    const Intent &intent)
{
    constexpr std::uint32_t pressed_at = 1000;
    constexpr std::uint32_t repeat_delay = 500;
    std::string sounds = held_at(editing, app::KeyPress::first, pressed_at, intent);
    for (std::uint32_t turn = 0; turn < count; ++turn)
    {
        const std::uint32_t at = pressed_at + repeat_delay + (turn * step);
        sounds += held_at(editing, app::KeyPress::repeated, at, intent);
    }
    return sounds;
}

void verify_held_gap()
{
    constexpr std::uint32_t last = 0xFFFFFFF0U;
    for (const auto cue : {TypingSoundCue::key, TypingSoundCue::erase})
    {
        expect(!core::held_typing_sound_due(cue, 1049, 1000U) &&
                   core::held_typing_sound_due(cue, 1050, 1000U) &&
                   core::held_typing_sound_due(cue, 1000, std::nullopt),
               "a repeat sounds from 50 ms after the last sound");
        expect(!core::held_typing_sound_due(cue, 33, last) &&
                   core::held_typing_sound_due(cue, 34, last),
               "the gap is counted across the end of the 32-bit time");
    }
    expect(!core::held_typing_sound_due(TypingSoundCue::line_break, 9000, 1000U) &&
               !core::held_typing_sound_due(TypingSoundCue::line_break, 9000, std::nullopt),
           "a held Enter never rings again");
}

// 押しっぱなしの間も鳴る（D191）。33 ms の繰り返しは 2 回に 1 回（1 秒に 15 回）。
void verify_held_keys()
{
    const app::DeleteText erase{core::DeleteDirection::backward, core::DeleteUnit::character};
    const app::DeleteText forward{core::DeleteDirection::forward, core::DeleteUnit::character};
    Editing editing(reading_of(sound_on()));
    expect(held_down(editing, 33, 30, app::InsertText{"a"}) == std::string(16, 'k'),
           "a key held for a second sounds 15 times after the press");
    expect(held_down(editing, 33, 30, erase) == std::string(16, 'e'),
           "a held Backspace sounds the same way");
    expect(editing.controller().text().text().empty(), "the held Backspace erased every letter");
    expect(held_down(editing, 33, 30, erase).empty(),
           "a held Backspace that leaves the text unchanged is silent");
    expect(held_down(editing, 100, 10, app::InsertText{"a"}) == std::string(11, 'k'),
           "with slow repeats every repeat sounds");
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::line_start, core::SelectionAnchoring::collapse});
    expect(held_down(editing, 33, 4, forward) == "eee", "a held Delete sounds the same way");
    expect(held_down(editing, 100, 10, app::NewLine{}) == "n",
           "a held Enter rings the bell only once");
}

// 押し直しは前の音から何 ms でも鳴る。間は打鍵と消しで 1 つで、鳴らなかった繰り返しは数えない。
void verify_held_and_pressed()
{
    const app::DeleteText erase{core::DeleteDirection::backward, core::DeleteUnit::character};
    const app::InsertText letter{"a"};
    constexpr auto first = app::KeyPress::first;
    constexpr auto repeated = app::KeyPress::repeated;
    Editing editing(reading_of(sound_on()));
    expect(held_at(editing, first, 100, letter) == "k" &&
               held_at(editing, first, 101, letter) == "k" &&
               held_at(editing, first, 102, erase) == "e",
           "new presses sound however close they are");
    expect(held_at(editing, repeated, 151, letter).empty() &&
               held_at(editing, repeated, 152, letter) == "k" &&
               held_at(editing, repeated, 185, erase).empty() &&
               held_at(editing, repeated, 202, erase) == "e",
           "a repeat waits 50 ms from the last key or erase that sounded");
    expect(held_at(editing, first, 250, app::NewLine{}) == "n" &&
               held_at(editing, repeated, 252, letter) == "k",
           "the line break does not hold the repeats back");
    editing.controller().hold_key(first, 1000);
    expect(heard_after(editing, app::ComposeText{composed_of("あ", {}, 3)}) == "k" &&
               held_at(editing, repeated, 1033, app::ComposeText{composed_of("ああ", {}, 6)})
                   .empty() &&
               held_at(editing, repeated, 1066, app::ComposeText{composed_of("あああ", {}, 9)}) ==
                   "k",
           "the repeats that change the composition are thinned out the same way");
}

// Vim の INSERT の繰り返しも同じ間引き。オフなら繰り返しでも port に触れない。
void verify_held_in_vim_and_off()
{
    Editing editing(reading_of(sound_on()));
    open_vim_document(editing, "abc\n");
    editing.controller().hold_key(app::KeyPress::first, 0);
    std::string sounds = struck(editing, "ix");
    for (const std::uint32_t at : {500U, 533U, 566U, 599U, 632U})
    {
        editing.controller().hold_key(app::KeyPress::repeated, at);
        sounds += struck(editing, "x");
    }
    expect(sounds == "kkkk", "a held letter in INSERT is thinned out");
    Editing off(reading_of(core::default_editor_settings()));
    expect(held_down(off, 100, 10, app::InsertText{"a"}).empty() &&
               off.typing_sound().touches() == 0,
           "with the sound off a held key never touches the port");
}

// ---------------------------------------------------------------- IME

void verify_composition()
{
    Editing editing(reading_of(sound_on()));
    expect(heard_after(editing, app::ComposeText{composed_of("k", {}, 1)}) == "k" &&
               heard_after(editing, app::ComposeText{composed_of("か", {}, 3)}) == "k" &&
               heard_after(editing, app::ComposeText{composed_of("蚊", {}, 3)}) == "k",
           "every change of the composed text sounds the key");
    expect(heard_after(editing, app::ComposeText{composed_of("蚊", {}, 0)}).empty(),
           "moving inside the composition is silent");
    expect(heard_after(editing, app::CommitText{"蚊"}).empty() &&
               editing.controller().text().text() == "蚊",
           "committing the composition is silent, without the bell");
    static_cast<void>(heard_after(editing, app::ComposeText{composed_of("k", {}, 1)}));
    expect(heard_after(editing, app::CancelComposition{}).empty(),
           "cancelling the composition is silent");
}

void verify_vim_composition()
{
    Editing editing(reading_of(sound_on()));
    open_vim_document(editing, "abc\n");
    expect(heard_after(editing, app::ComposeText{composed_of("k", {}, 1)}).empty(),
           "a composition in NORMAL is silent");
    static_cast<void>(struck(editing, "i"));
    expect(heard_after(editing, app::ComposeText{composed_of("か", {}, 3)}) == "k" &&
               heard_after(editing, app::CommitText{"か"}).empty() &&
               whole_vim_body(editing.controller()) == "かabc\n",
           "in INSERT the composed text sounds and the commit does not");
}

// ---------------------------------------------------------------- 入力行

void verify_input_lines()
{
    Editing palette(reading_of(sound_on()));
    applied(palette.controller(), app::OpenCommandPalette{});
    expect(heard_after(palette, app::CommandText{"a"}).empty() &&
               heard_after(palette, app::ComposeText{composed_of("か", {}, 3)}).empty() &&
               heard_after(palette, app::CommitText{"か"}).empty(),
           "typing and composing in the Ctrl+P panel are silent");
    for (const std::string_view opener : {":", "/"})
    {
        Editing editing(reading_of(sound_on()));
        open_vim_document(editing, "abc\n");
        std::string sounds = struck(editing, opener);
        const bool open = editing.controller().command_line_active();
        sounds += heard_after(editing, app::CommandText{"b"});
        sounds += heard_after(editing, app::ComposeText{composed_of("か", {}, 3)});
        expect(open && sounds.empty(), "typing and composing on the : and / lines are silent");
    }
}

// ---------------------------------------------------------------- Vim

// 前もって流す鍵・打つ鍵・鳴る音・打った後の本文・説明。文書は "abc\n" で始まる。
using VimRow = std::tuple<std::string_view, std::string_view, std::string_view, std::string_view,
                          const char *>;

constexpr std::array<VimRow, 15> vim_rows{{
    {"", "ixy", "kk", "xyabc\n", "characters typed in INSERT sound, the i does not"},
    {"i", "<CR>", "n", "\nabc\n", "Enter in INSERT sounds the bell"},
    {"i", "<NL>", "n", "\nabc\n", "Ctrl-j in INSERT sounds the bell"},
    {"i", "<Tab>", "k", "\tabc\n", "Tab in INSERT sounds the key"},
    {"ixy", "<BS>", "e", "xabc\n", "Backspace in INSERT sounds the erase"},
    {"i", "<Del>", "e", "bc\n", "Delete in INSERT sounds the erase"},
    {"ixy z", "<C-w><C-u>", "ee", "abc\n", "Ctrl-w and Ctrl-u in INSERT sound the erase"},
    {"i", "<BS>", "", "abc\n", "Backspace at the start of the text is silent"},
    {"i", "<C-t><Right><Esc>", "", "\tabc\n", "shifting, moving and leaving INSERT are silent"},
    {"", "xddu<C-r>", "", "", "commands that change the text in NORMAL are silent"},
    {"", "o", "", "abc\n\n", "opening a line with o does not ring the bell"},
    {"ix<Esc>", ".", "", "xxabc\n", "the dot repeat is silent"},
    {"qaix<Esc>q", "@a", "", "xxabc\n", "a played macro is silent"},
    {"yiwi", "<C-r>0", "", "abcabc\n", "text put in from a register is silent"},
    {"", "rx", "", "xbc\n", "replacing one character is silent"},
}};

void verify_vim_typing()
{
    for (const auto &[before, keys, sounds, after, description] : vim_rows)
    {
        Editing editing(reading_of(sound_on()));
        open_vim_document(editing, "abc\n");
        static_cast<void>(struck(editing, before));
        const std::string got = struck(editing, keys);
        expect(got == sounds, description);
        expect(whole_vim_body(editing.controller()) == after, description);
    }
}

void verify_vim_sources()
{
    Editing normal(reading_of(sound_on()));
    open_vim_document(normal, "abc\n");
    static_cast<void>(normal.controller().press_vim_keys(vim_keys_of("ix<CR><BS>")));
    expect(heard(normal).empty(), "keys fed as :normal! are silent");
    auto settings = sound_on();
    settings.maps = {
        core::MapRow{core::VimModeSet{false, true, false, false, false}, "x", "y", false},
        core::MapRow{core::VimModeSet{false, true, false, false, false}, "jk", "<Esc>", false}};
    Editing mapped(reading_of(std::move(settings)));
    open_vim_document(mapped, "abc\n");
    expect(struck(mapped, "ix").empty() && whole_vim_body(mapped.controller()) == "yabc\n",
           "the right side of a map is silent");
    expect(struck(mapped, "j").empty() && struck(mapped, "z") == "k" &&
               whole_vim_body(mapped.controller()) == "yjzabc\n",
           "a key held back by a map sounds together with the key that lets it go");
    expect(struck(mapped, "j").empty() && heard_after(mapped, app::MapTimeout{}).empty() &&
               whole_vim_body(mapped.controller()) == "yjzjabc\n",
           "a key let go by the map timeout is silent");
    expect(heard_after(mapped, app::CommitText{"か"}).empty() &&
               heard_after(mapped, app::InsertDateTime{}).empty(),
           "the IME commit and the date in INSERT are silent");
}

void verify_vim_completion()
{
    Editing editing(reading_of(sound_on()));
    open_vim_document(editing, "alpha\n");
    expect(struck(editing, "oal") == "kk" && struck(editing, "<C-n>").empty() &&
               struck(editing, "<C-y>").empty() &&
               whole_vim_body(editing.controller()) == "alpha\nalpha\n",
           "completing a word in INSERT is silent");
    expect(struck(editing, "<CR>") == "n", "Enter after the completion rings the bell");
}

void verify_vim_closing_tag()
{
    Editing editing(reading_of(sound_on()));
    open_html(editing, "\n");
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    expect(struck(editing, "i<b>") == "kkk", "the closing tag in INSERT adds no sound");
    expect(whole_vim_body(editing.controller()) == "<b></b>\n",
           "the closing tag in INSERT is in the text");
}

// ---------------------------------------------------------------- 時・port・枠

void verify_sounds_after_the_frame()
{
    Editing editing(reading_of(sound_on()));
    auto &controller = editing.controller();
    applied(controller, app::InsertText{"a"});
    applied(controller, app::InsertText{"b"});
    applied(controller, app::NewLine{});
    applied(controller, app::InsertText{"c"});
    applied(controller, app::AutosaveTick{});
    static_cast<void>(controller.frame());
    expect(editing.typing_sound().take_played().empty(), "nothing sounds before the frame is out");
    expect(heard(editing) == "kn", "keys folded into one frame sound once per kind");
    expect(heard(editing).empty(), "the next frame repeats nothing");
}

void verify_panes()
{
    Editing editing(reading_of(sound_on()));
    auto &controller = editing.controller();
    applied(controller, app::InsertText{"a"});
    static_cast<void>(heard(editing));
    applied(controller, app::SplitPane{core::SplitLayout::vertical});
    expect(heard_after(editing, app::InsertText{"b"}) == "k",
           "the same document in two panes sounds one key");
    expect(heard_after(editing, app::SwitchPane{}).empty() &&
               heard_after(editing, app::InsertText{"c"}) == "k",
           "changing the pane is silent and typing in the other pane sounds");
}

void verify_preparation()
{
    auto settings = core::typewriter_kind_chosen(sound_on(), TypingSoundKind::office);
    Editing editing(reading_of(std::move(settings)));
    expect(editing.typing_sound().prepared().empty(), "nothing is prepared before the first frame");
    applied(editing.controller(), app::FirstFramePresented{});
    applied(editing.controller(), app::InsertText{"a"});
    applied(editing.controller(), app::AdjustFontSize{core::FontSizeAdjustment::increase, 1});
    expect(editing.typing_sound().prepared() == std::vector{TypingSoundKind::office} &&
               editing.typing_sound().released() == 0,
           "the chosen kind is prepared once after the first frame and other settings leave it");
    static_cast<void>(run_ex(editing.controller(), "set notypewriter"));
    expect(editing.typing_sound().released() == 1 && heard(editing).empty() &&
               heard_after(editing, app::InsertText{"b"}).empty(),
           "a sound that is turned off is released with its waiting key");
}

// 既定のオフと、名前はあるが音の入っていないビルド。
void verify_untouched_port()
{
    Editing off;
    auto &controller = off.controller();
    applied(controller, app::FirstFramePresented{});
    static_cast<void>(heard_after(off, app::InsertText{"a"}));
    static_cast<void>(heard_after(off, app::NewLine{}));
    static_cast<void>(heard_after(off, app::ComposeText{composed_of("か", {}, 3)}));
    static_cast<void>(heard_after(off, app::CommitText{"か"}));
    applied(controller, app::AdjustFontSize{core::FontSizeAdjustment::increase, 1});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(struck(off, "ix<CR><BS><Esc>"));
    expect(off.typing_sound().touches() == 0 && controller.frame().typed == 0,
           "with the sound off no path touches the port");
    auto sparks = sound_on();
    sparks.caret_sparks = true;
    Editing both(reading_of(std::move(sparks)));
    expect(heard_after(both, app::InsertText{"a"}) == "k" && both.controller().frame().typed == 1,
           "the sparks and the sound work together");
    Editing alone(reading_of(sound_on()));
    expect(heard_after(alone, app::InsertText{"a"}) == "k" && alone.controller().frame().typed == 0,
           "the sound alone does not count the sparks");
}

// ---------------------------------------------------------------- 段 S2 のつなぎ（#2505）

using app::TypingSoundState;

[[nodiscard]] std::string message_of(Editing &editing)
{
    const auto message = editing.controller().frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

void set_option(Editing &editing, std::string_view line)
{
    static_cast<void>(run_ex(editing.controller(), std::string(line)));
}

void sounds_arrive(Editing &editing, TypingSoundState state)
{
    editing.typing_sound().arrive(state);
    applied(editing.controller(), app::WorkCompleted{});
}

void verify_absent_build()
{
    Editing editing(std::nullopt, TypingSoundMaterial::absent);
    applied(editing.controller(), app::FirstFramePresented{});
    const auto rows_with = [&editing](std::string_view query)
    {
        applied(editing.controller(), app::OpenSettings{});
        applied(editing.controller(), app::FilterSettings{std::string(query)});
        const auto frame = editing.controller().frame();
        const auto count =
            frame.settings_panel.has_value() ? frame.settings_panel.value().rows.size() : 99;
        applied(editing.controller(), app::CloseSettings{});
        return count;
    };
    expect(rows_with("typewriter") == 0 && rows_with("タイプライター") == 0 &&
               rows_with("音の種類") == 0,
           "a build without sounds shows no sound row");
    set_option(editing, "set typewriter");
    expect(message_of(editing) == core::ui_text(core::UiMessage::notice_typing_sound_absent,
                                                core::DisplayLanguage::japanese) &&
               editing.settings().writes() == 1 &&
               core::typewriter_sound_of(editing.controller().frame().settings).has_value(),
           "turning the sound on in a build without sounds saves it and says so");
    applied(editing.controller(), app::InsertText{"a"});
    applied(editing.controller(), app::AutosaveTick{});
    applied(editing.controller(), app::WorkCompleted{});
    expect(heard(editing).empty() && editing.typing_sound().touches() == 0,
           "a build without sounds never touches the port even with the sound on");
    set_option(editing, "set notypewriter");
    expect(message_of(editing) == "typewriter=off", "turning it off is the plain answer");
}

void verify_introduction()
{
    Editing editing;
    applied(editing.controller(), app::FirstFramePresented{});
    set_option(editing, "set typewriter");
    expect(message_of(editing) == "typewriter=on" &&
               editing.typing_sound().prepared() == std::vector{TypingSoundKind::portable},
           "turning the sound on prepares it");
    sounds_arrive(editing, TypingSoundState::ready);
    expect(editing.typing_sound().take_played().empty(), "turning the sound on is silent");
    set_option(editing, "set typewriter_electric");
    expect(editing.typing_sound().prepared().back() == TypingSoundKind::electric &&
               editing.typing_sound().take_played().empty(),
           "a new kind is prepared first");
    sounds_arrive(editing, TypingSoundState::ready);
    expect(editing.typing_sound().take_played().size() == 1, "the chosen kind sounds once");
    sounds_arrive(editing, TypingSoundState::ready);
    expect(editing.typing_sound().take_played().empty(), "a later answer is silent");
    set_option(editing, "set typewriter_office");
    sounds_arrive(editing, TypingSoundState::no_device);
    expect(message_of(editing) == core::ui_text(core::UiMessage::notice_typing_sound_unheard,
                                                core::DisplayLanguage::japanese) &&
               editing.typing_sound().take_played().empty(),
           "a kind that cannot sound says so in one line");
}

void verify_panel_introduction()
{
    Editing editing(reading_of(sound_on()));
    applied(editing.controller(), app::FirstFramePresented{});
    sounds_arrive(editing, TypingSoundState::ready);
    applied(editing.controller(), app::OpenSettings{});
    applied(editing.controller(), app::FilterSettings{"音の種類"});
    applied(editing.controller(), app::ChangeSetting{true});
    sounds_arrive(editing, TypingSoundState::ready);
    expect(editing.typing_sound().prepared() ==
                   std::vector{TypingSoundKind::portable, TypingSoundKind::office} &&
               editing.typing_sound().take_played().size() == 1,
           "a kind chosen in the settings panel sounds once");
    Editing silent;
    applied(silent.controller(), app::FirstFramePresented{});
    applied(silent.controller(), app::OpenSettings{});
    applied(silent.controller(), app::FilterSettings{"音の種類"});
    applied(silent.controller(), app::ChangeSetting{true});
    applied(silent.controller(), app::WorkCompleted{});
    expect(
        core::typewriter_kind_of(silent.controller().frame().settings) == TypingSoundKind::office &&
            silent.typing_sound().prepared().empty() && silent.typing_sound().take_played().empty(),
        "choosing a kind with the sound off neither prepares nor plays");
}

// 起動と打鍵の途中の失敗は知らせない。30 秒の合図は休みを頼み、鳴らせない間は、鳴らしたい打鍵が
// あったときだけ 1 回作り直す（採用案 §1.6・§1.7）。
void verify_rest_and_rebuild()
{
    Editing editing(reading_of(sound_on()));
    auto &controller = editing.controller();
    auto &sound = editing.typing_sound();
    applied(controller, app::FirstFramePresented{});
    sounds_arrive(editing, TypingSoundState::no_device);
    expect(message_of(editing).empty(), "a missing device at the start is not told");
    applied(controller, app::AutosaveTick{});
    expect(sound.prepared().size() == 1 && sound.rested() == 0,
           "without a wanted sound nothing is rebuilt");
    sound.answer(TypingSoundState::no_device);
    static_cast<void>(heard_after(editing, app::InsertText{"a"}));
    applied(controller, app::AutosaveTick{});
    applied(controller, app::AutosaveTick{});
    expect(sound.prepared().size() == 2 && message_of(editing).empty(),
           "a wanted sound asks for one rebuild at the next signal");
    sound.answer(TypingSoundState::ready);
    sounds_arrive(editing, TypingSoundState::ready);
    static_cast<void>(heard_after(editing, app::InsertText{"b"}));
    const auto rested = sound.rested();
    applied(controller, app::AutosaveTick{});
    expect(sound.prepared().size() == 2 && sound.rested() == rested + 1,
           "a sounding engine is only offered a rest");
    sound.answer(TypingSoundState::failed);
    static_cast<void>(heard_after(editing, app::InsertText{"c"}));
    applied(controller, app::AutosaveTick{});
    expect(sound.prepared().size() == 3 && message_of(editing).empty(),
           "a sound that failed while typing is rebuilt without a notice");
}

// INSERT の `Ctrl-v` は字を待たない（窓では貼り付け・ADR 0035 の決定 9）。後の字はただの字で鳴る。
void verify_vim_control_v()
{
    Editing editing(reading_of(sound_on()));
    open_vim_document(editing, "abc\n");
    static_cast<void>(struck(editing, "i"));
    expect(struck(editing, "<C-v>").empty() && struck(editing, "x") == "k" &&
               struck(editing, "<C-v><CR>") == "n",
           "the key after Ctrl-v in INSERT sounds as typed");
}
} // namespace

void verify_typing_sound_contracts()
{
    verify_sound_names();
    verify_sound_names_by_hand();
    verify_sound_options();
    verify_sound_offers();
    verify_sound_kind_row();
    verify_sound_variants();
    verify_vim_key_cues();
    verify_ordinary_typing();
    verify_ordinary_tab();
    verify_ordinary_silence();
    verify_ordinary_completion();
    verify_closing_tag_sounds_once();
    verify_expansions();
    verify_held_gap();
    verify_held_keys();
    verify_held_and_pressed();
    verify_held_in_vim_and_off();
    verify_composition();
    verify_vim_composition();
    verify_input_lines();
    verify_vim_typing();
    verify_vim_sources();
    verify_vim_completion();
    verify_vim_closing_tag();
    verify_sounds_after_the_frame();
    verify_panes();
    verify_preparation();
    verify_untouched_port();
    verify_absent_build();
    verify_introduction();
    verify_panel_introduction();
    verify_rest_and_rebuild();
    verify_vim_control_v();
}
} // namespace nenenib::tests
