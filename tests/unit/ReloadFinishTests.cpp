// 読み直し（`:e!`・聞かずの読み直し）の仕上げ（#2537・ADR 0202 の追補 6）。段の幅の推し当て直しと、
// 巨大な行の問いの判定し直し（答えを保つ・無くなったらふつうの表示・使う人が選んだ格子は保つ）。
#include "CancelCommand.hpp"
#include "CommandPaletteView.hpp"
#include "CommandText.hpp"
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
#include "NewTab.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "ReloadDocument.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectDisplay.hpp"
#include "SelectEditMode.hpp"
#include "SettleRecentTab.hpp"
#include "SwitchTab.hpp"
#include "TabStep.hpp"
#include "TestSupport.hpp"
#include "VimKeyPress.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WalkRecentTab.hpp"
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

[[nodiscard]] std::string notice(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string("none");
}

constexpr std::string_view reloaded_notice =
    "ファイルから読み直しました（Ctrl+Z か u で前の本文に戻せます）";
constexpr std::string_view noticed_notice =
    "外で変わったので読み直しました（Ctrl+Z か u で前の本文に戻せます）";

// 読み直しで立った問い（raised）に答える。
void verify_answer_after_reload(Editing &editing, const app::EditorFrame &raised,
                                std::string_view told, DisplayForm answer)
{
    expect(raised.display_question && notice(raised) == told,
           "a reload that asks says it reloaded");
    const auto answered = editing.controller().apply_frame(SelectDisplay{answer});
    expect(!answered.display_pending && answered.display == answer && notice(answered) == told,
           "the answer keeps the reload notice");
    expect(notice(editing.controller().apply_frame(SelectDisplay{answer})) == "none",
           "the next operation clears the notice and choosing again never says it");
}

// 読み直しから立った問いは、答えた後に答える前と同じ知らせを置き直す（追補 8・#2554）。`:e!` と
// 聞かずの読み直しは文が違う。はい・いいえのどちらも。
void verify_answer_keeps_reload_notice()
{
    for (const DisplayForm answer : {DisplayForm::grid, DisplayForm::text})
    {
        Editing asked;
        open_note(asked, "small\nfile");
        verify_answer_after_reload(asked, reloaded(asked, giant_text("head")), reloaded_notice,
                                   answer);
        Editing quiet;
        open_note(quiet, "small\nfile");
        verify_answer_after_reload(quiet, noticed(quiet, giant_text("head")), noticed_notice,
                                   answer);
    }
}

// 答えた後の `:mes` の行数。
[[nodiscard]] std::size_t recorded_after_answer(Editing &editing)
{
    applied(editing.controller(), SelectDisplay{DisplayForm::text});
    const auto listed = run_ex(editing.controller(), "mes");
    return listed.command_palette.has_value() ? listed.command_palette.value().total : 0;
}

// 置き直した 1 行は新しい知らせではないので、`:mes` には 1 回だけ載る。
void verify_reload_notice_recorded_once()
{
    Editing asked;
    open_note(asked, "small\nfile");
    applied(asked.controller(), app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(reloaded(asked, giant_text("head")));
    expect(recorded_after_answer(asked) == 1, "the reload notice is recorded once");
    Editing quiet;
    open_note(quiet, "small\nfile");
    applied(quiet.controller(), app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(noticed(quiet, giant_text("head")));
    expect(recorded_after_answer(quiet) == 1, "the notice of a reload unasked is recorded once");
}

// 答える前にもう一度読み直したら、答えた後の知らせは新しい方（答える前に出ていた文）。
void verify_last_reload_names_the_notice()
{
    Editing editing;
    open_note(editing, "small\nfile");
    static_cast<void>(noticed(editing, giant_text("head")));
    expect(notice(reloaded(editing, giant_text("other"))) == reloaded_notice,
           "the second reload says its own notice");
    expect(notice(editing.controller().apply_frame(SelectDisplay{DisplayForm::text})) ==
               reloaded_notice,
           "the answer keeps the notice of the last reload");
}

// 開いたときの問い・問いの無い `:set display=grid`・答えた後の選び直しでは出さない。
void verify_other_answers_stay_quiet()
{
    Editing opened;
    open_note(opened, giant_text("head"));
    expect(notice(opened.controller().apply_frame(SelectDisplay{DisplayForm::grid})) == "none",
           "answering the question of opening says nothing");
    Editing chosen;
    open_note(chosen, "small\nfile");
    applied(chosen.controller(), app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(reloaded(chosen, "small\nother"));
    const auto grid = run_ex(chosen.controller(), "set display=grid");
    expect(grid.display == DisplayForm::grid && notice(grid) != reloaded_notice,
           "choosing the grid without a question never says it reloaded");
    Editing answered;
    open_note(answered, "small\nfile");
    static_cast<void>(reloaded(answered, giant_text("head")));
    applied(answered.controller(), SelectDisplay{DisplayForm::text});
    expect(notice(answered.controller().apply_frame(SelectDisplay{DisplayForm::grid})) == "none",
           "choosing again after the answer says nothing");
}

// 印は文書の値: 答える前にほかのタブへ移っても付いていかず、戻って答えれば出る。
void verify_reload_cause_stays_with_document()
{
    Editing editing;
    open_note(editing, "small\nfile");
    static_cast<void>(reloaded(editing, giant_text("head")));
    applied(editing.controller(), app::NewTab{});
    expect(notice(editing.controller().apply_frame(SelectDisplay{DisplayForm::grid})) == "none",
           "another tab does not take the cause of the question");
    applied(editing.controller(), app::SwitchTab{0});
    expect(notice(editing.controller().apply_frame(SelectDisplay{DisplayForm::grid})) ==
               reloaded_notice,
           "the question answered after coming back still says it reloaded");
}

// Ctrl+Tab の歩きの途中に読みが届いても、問いは歩きの確定で立ち、答えの後に 1 行が出る。
void verify_walked_reload_says_after_answer()
{
    Editing editing;
    open_note(editing, "small\nfile");
    applied(editing.controller(), app::NewTab{});
    hold(editing, giant_text("head"), outside_stamp);
    applied(editing.controller(), app::WindowActivated{});
    editing.stamps().finish();
    applied(editing.controller(), app::WorkCompleted{});
    applied(editing.controller(), app::WalkRecentTab{core::TabStep::next});
    editing.reads().finish_all();
    expect(!editing.controller().apply_frame(app::WorkCompleted{}).display_question,
           "nothing is asked while walking");
    applied(editing.controller(), app::SettleRecentTab{});
    editing.reads().finish_all();
    applied(editing.controller(), app::WorkCompleted{});
    expect(editing.controller().frame().display_pending &&
               editing.controller().text().text() == giant_text("head"),
           "the settled tab reloads and waits for the answer");
    expect(notice(editing.controller().apply_frame(SelectDisplay{DisplayForm::text})) ==
               noticed_notice,
           "the answer after the walk says it reloaded");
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
    verify_answer_keeps_reload_notice();
    verify_reload_notice_recorded_once();
    verify_last_reload_names_the_notice();
    verify_other_answers_stay_quiet();
    verify_reload_cause_stays_with_document();
    verify_walked_reload_says_after_answer();
}
} // namespace nenenib::tests
