// 読み直し（`:e!`・聞かずの読み直し）の仕上げ（#2537・ADR 0202 の追補 6）。段の幅の推し当て直しと、
// 巨大な行の問いの判定し直し（答えを保つ・無くなったらふつうの表示・使う人が選んだ格子は保つ）。
#include "CancelCommand.hpp"
#include "DisplayForm.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "FirstFramePresented.hpp"
#include "GiantLine.hpp"
#include "IndentGuides.hpp"
#include "InsertText.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "ReloadDocument.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectDisplay.hpp"
#include "SelectEditMode.hpp"
#include "TestSupport.hpp"
#include "VimKeyPress.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WindowActivated.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <cstddef>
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
using app::SelectDisplay;
using core::DisplayForm;

constexpr std::string_view note = "C:\\work\\note.txt";
constexpr app::FileStamp opened_stamp{6, 100};
constexpr app::FileStamp outside_stamp{19, 200};
constexpr core::TextViewGeometry geometry{85, 20, 96};
constexpr std::string_view two_space = "a\n  b\n    c\n  d\n";
constexpr std::string_view eight_space = "a\n        b\nc\n        d\n";

[[nodiscard]] core::EditorSettings guides_on()
{
    return core::feature_set(core::default_editor_settings(), core::EditorFeature::indent_guides,
                             true);
}

[[nodiscard]] std::string giant_text(std::string_view head)
{
    return std::string(head) + "\n" + std::string(core::giant_line_threshold + 1, 'x') + "\ntail";
}

void hold(Editing &editing, std::string bytes, app::FileStamp stamp)
{
    const std::string path(note);
    editing.files().hold_at(path, Bytes{std::move(bytes)});
    editing.files().hold_stamp(path, stamp);
    editing.reads().stamp_at(path, stamp);
    editing.stamps().hold(path, stamp);
}

void open_note(Editing &editing, std::string bytes)
{
    applied(editing.controller(), app::FirstFramePresented{});
    applied(editing.controller(), app::VisibleLines{10, geometry});
    hold(editing, std::move(bytes), opened_stamp);
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(note).value()});
}

// 外で書き換えて `:e!`（ui が送る意図）。
[[nodiscard]] app::EditorFrame reloaded(Editing &editing, std::string bytes)
{
    hold(editing, std::move(bytes), outside_stamp);
    return editing.controller().apply_frame(app::ReloadDocument{});
}

// 外で書き換えて窓が前面に戻り、比べの読みが合図で届く（聞かずの読み直し）。
[[nodiscard]] app::EditorFrame noticed(Editing &editing, std::string bytes)
{
    hold(editing, std::move(bytes), outside_stamp);
    applied(editing.controller(), app::WindowActivated{});
    editing.stamps().finish();
    applied(editing.controller(), app::WorkCompleted{});
    editing.reads().finish_all();
    return editing.controller().apply_frame(app::WorkCompleted{});
}

[[nodiscard]] std::size_t step_of(const app::EditorFrame &frame)
{
    const auto found = std::ranges::find_if(frame.lines, [](const app::LineView &line)
                                            { return line.indent_guides.has_value(); });
    return found == frame.lines.end()
               ? 0
               : found->indent_guides.value_or(app::IndentGuides{0, 0, 0}).step;
}

void verify_reload_guesses_unit()
{
    Editing asked(SettingsReading{guides_on()});
    open_note(asked, std::string(eight_space));
    expect(step_of(asked.controller().frame()) == 8, "the opened text guesses eight");
    expect(step_of(reloaded(asked, std::string(two_space))) == 2,
           "a reload guesses the indent unit of the new text");
    Editing quiet(SettingsReading{guides_on()});
    open_note(quiet, std::string(eight_space));
    const auto taken = noticed(quiet, std::string(two_space));
    expect(quiet.controller().text().text() == two_space && step_of(taken) == 2,
           "a reload without asking guesses the indent unit too");
}

// `:setlocal` の字下げの上書きは推し当てと別の値で、読み直しで消えない（決め 2）。
void verify_reload_keeps_local_indent()
{
    Editing editing(SettingsReading{guides_on()});
    open_vim_document(editing, "a\n\tb\n");
    static_cast<void>(run_ex(editing.controller(), "setlocal ts=3"));
    expect(editing.controller().text().tab_stop().columns() == 3, "setlocal sets the tab stop");
    editing.files().hold(Bytes{std::string(two_space)});
    const auto frame = editing.controller().apply_frame(app::ReloadDocument{});
    expect(editing.controller().text().text() == two_space && step_of(frame) == 2 &&
               editing.controller().text().tab_stop().columns() == 3,
           "a reload guesses the unit again and keeps the local tab stop");
}

// 巨大な行が新しく出来たら、開いたときと同じく文字組みより前に 1 回だけ聞く。
void verify_reload_asks_grid()
{
    Editing editing;
    open_note(editing, "small\nfile");
    const auto before = editing.text_layouts().requests();
    const auto asked = reloaded(editing, giant_text("head"));
    expect(asked.display_question && asked.display_pending && asked.lines.empty() &&
               editing.text_layouts().requests() == before,
           "a giant line that appeared on reload asks before the body is laid out");
    const auto answered = editing.controller().apply_frame(SelectDisplay{DisplayForm::grid});
    expect(!answered.display_question && !answered.display_pending &&
               answered.display == DisplayForm::grid && !answered.grid.empty(),
           "the answer yes shows the reloaded text as a grid");
    Editing plain;
    open_note(plain, "small\nfile");
    const auto small = reloaded(plain, "small\nother\n");
    expect(!small.display_question && !small.display_pending && small.display == DisplayForm::text,
           "a reload without giant lines asks nothing");
}

// 聞かずの読み直しは合図の道だが、裏で読んだ文書を開く道と同じ時機（使う人の操作の途中では
// 採らない・reads_held）なので、読み直した意図でそのまま聞く。次の合図は聞き直さない。
void verify_noticed_reload_asks_grid()
{
    Editing editing;
    open_note(editing, "small\nfile");
    const auto asked = noticed(editing, giant_text("head"));
    expect(asked.display_question && asked.display_pending &&
               asked.document.save_state == core::SaveState::saved,
           "a giant line taken without asking raises the question once");
    const auto next = editing.controller().apply_frame(app::WorkCompleted{});
    expect(!next.display_question && next.display_pending,
           "the next signal neither asks again nor answers");
}

// 留めている間（Vim の待ち・入力行の面）に届いた読みは採らず、問いも出さない。留めを終えた
// 使う人の意図の出口で採り、その frame で 1 回だけ聞く。
void verify_held_reload_asks_after()
{
    Editing waiting;
    open_note(waiting, "small\nfile");
    applied(waiting.controller(), app::SelectEditMode{core::EditMode::vim});
    const core::VimKey key = vim_keys_of("g").front();
    applied(waiting.controller(), app::VimKeyPress{key});
    const auto held = noticed(waiting, giant_text("head"));
    expect(!held.display_question && !held.display_pending &&
               waiting.controller().text().text() == "small\nfile",
           "a read that lands while Vim waits for a key neither reloads nor asks");
    const auto ended = waiting.controller().apply_frame(app::VimKeyPress{key});
    expect(ended.display_question && ended.display_pending &&
               waiting.controller().text().text() == giant_text("head"),
           "the key that ends the wait takes the read and raises the question");
    Editing typing;
    open_note(typing, "small\nfile");
    applied(typing.controller(), app::OpenCommandPalette{});
    expect(!noticed(typing, giant_text("head")).display_question,
           "a read that lands under the input line does not ask");
    const auto closed = typing.controller().apply_frame(app::CancelCommand{});
    expect(closed.display_question && closed.display_pending,
           "closing the input line takes the read and raises the question");
}

// 問いが立っている間の読み直しは、本文を替えても問いを立て直さない（箱は 1 回だけ）。
void verify_raised_question_is_not_repeated()
{
    Editing editing;
    open_note(editing, giant_text("head"));
    expect(editing.controller().frame().display_pending, "the opened giant line waits for answer");
    const auto again = reloaded(editing, giant_text("other"));
    expect(editing.controller().text().text() == giant_text("other") && !again.display_question &&
               again.display_pending,
           "a reload under a raised question does not raise it twice");
    const auto answered = editing.controller().apply_frame(SelectDisplay{DisplayForm::grid});
    expect(!answered.display_pending && answered.display == DisplayForm::grid &&
               !answered.grid.empty(),
           "the one answer settles the reloaded text");
}

// 答えた文書は、読み直した後も巨大な行が在れば答えを保って聞かない。
void verify_reload_keeps_answer()
{
    for (const DisplayForm answer : {DisplayForm::grid, DisplayForm::text})
    {
        Editing editing;
        open_note(editing, giant_text("head"));
        applied(editing.controller(), SelectDisplay{answer});
        const auto asked = reloaded(editing, giant_text("other"));
        expect(editing.controller().text().text() == giant_text("other") &&
                   !asked.display_question && !asked.display_pending && asked.display == answer &&
                   editing.controller().text().has_virtual_columns(),
               "a reload keeps the answer while a giant line remains");
        const auto quiet = noticed(editing, giant_text("third"));
        expect(!quiet.display_question && quiet.display == answer,
               "a reload without asking keeps the answer too");
    }
}

// 答えた文書から巨大な行が無くなったら、ふつうの表示に戻す。また出来たら聞く。
void verify_reload_forgets_answer()
{
    Editing editing;
    open_note(editing, giant_text("head"));
    applied(editing.controller(), SelectDisplay{DisplayForm::grid});
    const auto small = reloaded(editing, "small\nfile\n");
    expect(!small.display_question && !small.display_pending &&
               small.display == DisplayForm::text && small.grid.empty() &&
               small.lines.size() == 3 && !small.layout_failure.has_value(),
           "a reload that lost the giant line goes back to the text display");
    expect(reloaded(editing, giant_text("again")).display_question,
           "a giant line that came back asks again");
}

// `:set display=grid` で選んだ格子は問いの答えではないので、巨大な行の有る無しに依らず保つ。
void verify_reload_keeps_chosen_grid()
{
    Editing editing;
    open_note(editing, "small\nfile");
    applied(editing.controller(), SelectDisplay{DisplayForm::grid});
    const auto small = reloaded(editing, "small\nother\n");
    expect(small.display == DisplayForm::grid && !small.display_question,
           "a chosen grid stays over a reload");
    const auto giant = reloaded(editing, giant_text("head"));
    expect(giant.display == DisplayForm::grid && !giant.display_question && !giant.display_pending,
           "a document already shown as a grid is not asked");
    expect(reloaded(editing, "small\n").display == DisplayForm::grid,
           "the chosen grid stays after the giant line is gone");
}
} // namespace

void verify_reload_finish()
{
    verify_reload_guesses_unit();
    verify_reload_keeps_local_indent();
    verify_reload_asks_grid();
    verify_noticed_reload_asks_grid();
    verify_held_reload_asks_after();
    verify_raised_question_is_not_repeated();
    verify_reload_keeps_answer();
    verify_reload_forgets_answer();
    verify_reload_keeps_chosen_grid();
}
} // namespace nenenib::tests
