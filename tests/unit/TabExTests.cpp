// タブとバッファの Ex と `Ctrl-^` `g<Tab>`（#2191・ADR 0057 の 2026-12-08 の追補）。期待値は
// Vim 9.1 の実測（`-es` で tabpagenr() と帯の名前を書き出した・依頼書の報告 done-2191.md
// に写した）。
#include "Appearance.hpp"
#include "AutosaveId.hpp"
#include "AutosaveRemnant.hpp"
#include "AutosaveTick.hpp"
#include "ClosePane.hpp"
#include "CloseTab.hpp"
#include "Column.hpp"
#include "DisplayLanguage.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "EditorState.hpp"
#include "EndSession.hpp"
#include "ExFailure.hpp"
#include "ExResult.hpp"
#include "ExTabCommand.hpp"
#include "ExTabMove.hpp"
#include "ExTabMoveBy.hpp"
#include "ExTabRequest.hpp"
#include "ExTabVerb.hpp"
#include "ExWindowCommand.hpp"
#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "NewTab.hpp"
#include "OpenDocument.hpp"
#include "PaneFrame.hpp"
#include "PaneSide.hpp"
#include "PreviewFrame.hpp"
#include "RestoreAutosave.hpp"
#include "SaveDocument.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "ScriptedAutosave.hpp"
#include "ScriptedDocumentReads.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedHistory.hpp"
#include "ScriptedSession.hpp"
#include "SelectEditMode.hpp"
#include "Session.hpp"
#include "SessionEnd.hpp"
#include "SessionTab.hpp"
#include "SettleRecentTab.hpp"
#include "SplitLayout.hpp"
#include "SwitchPane.hpp"
#include "SwitchTab.hpp"
#include "TabMove.hpp"
#include "TabStep.hpp"
#include "TabTitle.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "TogglePreview.hpp"
#include "VimCharacter.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimSpecialKey.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WalkRecentTab.hpp"
#include "WorkCompleted.hpp"

#include <array>
#include <cstddef>
#include <expected>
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
using nenenib::application::CloseTab;
using nenenib::application::EditorController;
using nenenib::application::EditorFrame;
using nenenib::application::EndSession;
using nenenib::application::InsertText;
using nenenib::application::NewTab;
using nenenib::application::OpenDocument;
using nenenib::application::SelectEditMode;
using nenenib::application::Session;
using nenenib::application::SessionEnd;
using nenenib::application::SessionTab;
using nenenib::application::SettleRecentTab;
using nenenib::application::SwitchTab;
using nenenib::application::VisibleLines;
using nenenib::application::WalkRecentTab;
using nenenib::core::Column;
using nenenib::core::ExFailure;
using nenenib::core::ExTabMove;
using nenenib::core::ExTabMoveBy;
using nenenib::core::ExTabVerb;
using nenenib::core::FilePath;
using nenenib::core::LineNumber;
using nenenib::core::TextPosition;

// ------------------------------------------------------------------ 読み（core）

[[nodiscard]] std::optional<nenenib::core::ExTabRequest> tab_of(std::string_view text)
{
    const auto result = nenenib::core::evaluate_ex(text, nenenib::core::default_editor_settings(),
                                                   nenenib::core::Appearance::dark);
    if (!result.has_value())
    {
        return std::nullopt;
    }
    return result.value().tab;
}

[[nodiscard]] std::optional<ExFailure> failure_of(std::string_view text)
{
    const auto result = nenenib::core::evaluate_ex(text, nenenib::core::default_editor_settings(),
                                                   nenenib::core::Appearance::dark);
    if (result.has_value())
    {
        return std::nullopt;
    }
    const auto *const failure = std::get_if<ExFailure>(&result.error());
    return failure == nullptr ? std::nullopt : std::optional{*failure};
}

[[nodiscard]] bool verb_is(std::string_view text, ExTabVerb verb)
{
    const auto tab = tab_of(text);
    return tab.has_value() && tab.value().verb == verb;
}

[[nodiscard]] bool moves_by(std::string_view text, ExTabMoveBy by, std::size_t number)
{
    const auto tab = tab_of(text);
    return tab.has_value() && tab.value().verb == ExTabVerb::move && tab.value().move.has_value() &&
           tab.value().move.value().by == by &&
           (by == ExTabMoveBy::last || tab.value().move.value().number == number);
}

// 読めなかったときに比べる値（どの欄も期待と違う）。
const nenenib::core::ExTabRequest blank_request{ExTabVerb::list, std::nullopt};

// 名前の省略は Vim 9.1 の最短の形（`:help :tabfirst` ほか）。`tabf` `tabfi` は `:tabfind`。
void verify_tab_names()
{
    expect(verb_is("tabe", ExTabVerb::open) && verb_is("tabedit", ExTabVerb::open) &&
               verb_is("tabfir", ExTabVerb::first) && verb_is("tabr", ExTabVerb::first) &&
               verb_is("tabrewind", ExTabVerb::first) && verb_is("tabl", ExTabVerb::last) &&
               verb_is("tablast", ExTabVerb::last) && verb_is("tabo", ExTabVerb::only) &&
               verb_is("tabm", ExTabVerb::move),
           "the tab names read from their shortest Vim form");
    expect(failure_of("tabf") == ExFailure::unknown_command &&
               failure_of("tabfi") == ExFailure::unknown_command &&
               failure_of("tab") == ExFailure::unknown_command,
           ":tabfind and a bare :tab stay unknown");
    expect(verb_is("bn", ExTabVerb::next) && verb_is("bnext", ExTabVerb::next) &&
               verb_is("bp", ExTabVerb::previous) && verb_is("bN", ExTabVerb::previous) &&
               verb_is("bf", ExTabVerb::first) && verb_is("br", ExTabVerb::first) &&
               verb_is("bl", ExTabVerb::last) && verb_is("bd", ExTabVerb::delete_buffer) &&
               verb_is("ene", ExTabVerb::open) && verb_is("enew", ExTabVerb::open),
           "the buffer names map to the tab verbs");
    expect(!tab_of("b").has_value() && !tab_of("ls").has_value() && failure_of("b") == std::nullopt,
           ":b and :ls still open the tab list");
}

// 引数と `!` と範囲（Vim の誤りの番号・受けない形は Nib の unsupported_argument）。
void verify_tab_arguments()
{
    const auto edited = tab_of("tabedit C:\\work\\a.txt");
    expect(edited.has_value() && edited.value().path.has_value() &&
               edited.value().path.value().text() == "C:\\work\\a.txt" &&
               !tab_of("tabnew").value_or(blank_request).path.has_value() &&
               verb_is("tabe!", ExTabVerb::open),
           ":tabedit takes a file name and the bang");
    expect(failure_of("tabe %") == ExFailure::unsupported_argument &&
               failure_of("tabe +1 a") == ExFailure::unsupported_argument,
           "file name expansion and +cmd are not supported yet");
    expect(failure_of("tablast!") == ExFailure::no_bang_allowed &&
               failure_of("tabfirst 2") == ExFailure::trailing_characters &&
               failure_of("2tabfirst") == ExFailure::no_range_allowed &&
               failure_of("2enew") == ExFailure::no_range_allowed &&
               failure_of("2tabmove") == ExFailure::unsupported_argument &&
               failure_of("tabm!") == ExFailure::no_bang_allowed,
           "tabfirst and tablast refuse the bang, arguments and ranges like Vim");
    expect(tab_of("tabo!").value_or(blank_request).forced &&
               !tab_of("tabo").value_or(blank_request).forced &&
               failure_of("tabonly 2") == ExFailure::unsupported_argument,
           ":tabonly takes the bang and not a number yet");
    expect(failure_of("bn 2") == ExFailure::unsupported_argument &&
               tab_of("bN 2").value_or(blank_request).number == std::optional<std::size_t>{2} &&
               verb_is("bn!", ExTabVerb::next) &&
               failure_of("bf x") == ExFailure::trailing_characters &&
               failure_of("enew x") == ExFailure::trailing_characters &&
               failure_of("bd 2") == ExFailure::unsupported_argument &&
               tab_of("bd!").value_or(blank_request).forced,
           "the buffer commands take the forms that mean the same on tabs");
}

// `:tabmove` の引数（実測: 空と `$` は末尾・`+` `-` は 1 つ・`#` は Nib がまだ受けない）。
void verify_tab_move_arguments()
{
    expect(moves_by("tabm", ExTabMoveBy::last, 0) && moves_by("tabm $", ExTabMoveBy::last, 0) &&
               moves_by("tabm 0", ExTabMoveBy::after, 0) &&
               moves_by("tabm 01", ExTabMoveBy::after, 1) &&
               moves_by("tabm +", ExTabMoveBy::right, 1) &&
               moves_by("tabm -2", ExTabMoveBy::left, 2),
           ":tabmove reads the measured argument forms");
    for (const std::string_view text : {"tabm x", "tabm +x", "tabm ++1", "tabm + 1", "tabm 1 2"})
    {
        const auto tab = tab_of(text);
        expect(tab.has_value() && !tab.value().move.has_value() &&
                   tab.value().argument == text.substr(5),
               "an unreadable :tabmove argument is kept for the E475 message");
    }
    expect(failure_of("tabm #") == ExFailure::unsupported_argument,
           ":tabmove # is not supported yet");
}

// 行き先の表（Vim 9.1 の実測・帯は 4 本）。
void verify_tab_moved_to()
{
    using nenenib::core::tab_moved_to;
    expect(
        tab_moved_to(ExTabMove{ExTabMoveBy::after, 0}, 3, 4) == std::optional<std::size_t>{0} &&
            tab_moved_to(ExTabMove{ExTabMoveBy::after, 1}, 3, 4) == std::optional<std::size_t>{1} &&
            tab_moved_to(ExTabMove{ExTabMoveBy::after, 4}, 3, 4) == std::optional<std::size_t>{3} &&
            tab_moved_to(ExTabMove{ExTabMoveBy::after, 4}, 1, 4) == std::optional<std::size_t>{3} &&
            tab_moved_to(ExTabMove{ExTabMoveBy::after, 2}, 3, 4) == std::optional<std::size_t>{2} &&
            tab_moved_to(ExTabMove{ExTabMoveBy::after, 1}, 0, 4) == std::optional<std::size_t>{0} &&
            !tab_moved_to(ExTabMove{ExTabMoveBy::after, 5}, 3, 4).has_value(),
        ":tabmove N puts the tab after tab N counted before the move");
    expect(tab_moved_to(ExTabMove{ExTabMoveBy::right, 1}, 2, 4) == std::optional<std::size_t>{3} &&
               tab_moved_to(ExTabMove{ExTabMoveBy::left, 1}, 1, 4) ==
                   std::optional<std::size_t>{0} &&
               !tab_moved_to(ExTabMove{ExTabMoveBy::right, 1}, 3, 4).has_value() &&
               !tab_moved_to(ExTabMove{ExTabMoveBy::left, 3}, 1, 4).has_value() &&
               !tab_moved_to(ExTabMove{ExTabMoveBy::right, 0}, 0, 4).has_value() &&
               !tab_moved_to(ExTabMove{ExTabMoveBy::left, 0}, 3, 4).has_value() &&
               tab_moved_to(ExTabMove{ExTabMoveBy::last, 0}, 0, 4) == std::optional<std::size_t>{3},
           "+N and -N stay inside the band and refuse zero like Vim");
}

// ------------------------------------------------------------------ controller

[[nodiscard]] FilePath work_path(std::string_view name)
{
    auto parsed = FilePath::parse("C:\\work\\" + std::string(name) + ".txt");
    expect(parsed.has_value(), "the tab ex contract path parses");
    return std::move(parsed).value();
}

// a.txt 〜 d.txt の中身はそれぞれ名前の 1 文字。
void hold_four(ScriptedFiles &files)
{
    for (const std::string_view name : {"a", "b", "c", "d"})
    {
        files.hold_at("C:\\work\\" + std::string(name) + ".txt", Bytes{std::string(name)});
    }
}

// a b c d の 4 本を開く。アクティブは右端の d。
void open_four(Editing &editing)
{
    hold_four(editing.files());
    applied(editing.controller(), VisibleLines{10});
    for (const std::string_view name : {"a", "b", "c", "d"})
    {
        applied(editing.controller(), OpenDocument{work_path(name)});
    }
}

// 帯を「名前…>アクティブ」で読む（無題は「無題」）。
[[nodiscard]] std::string band(const EditorFrame &frame)
{
    std::string text;
    for (const auto &tab : frame.tabs)
    {
        std::string title(tab.title.text());
        if (title.ends_with(".txt"))
        {
            title.resize(title.size() - 4);
        }
        text += title + " ";
    }
    return text + ">" + std::to_string(frame.active_tab);
}

[[nodiscard]] std::string notice(const EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string("none");
}

// `:tabfirst` `:tablast` とバッファの次・前・最初・最後は帯の順（tab_destination）。
void verify_tab_ends()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    expect(band(run_ex(controller, "tabfirst")) == "a b c d >0" &&
               band(run_ex(controller, "tablast")) == "a b c d >3" &&
               band(run_ex(controller, "tabrewind")) == "a b c d >0",
           ":tabfirst :tablast :tabrewind go to the ends of the band");
    expect(band(run_ex(controller, "bnext")) == "a b c d >1" &&
               band(run_ex(controller, "bprevious")) == "a b c d >0" &&
               band(run_ex(controller, "bNext")) == "a b c d >3" &&
               band(run_ex(controller, "bnext")) == "a b c d >0" &&
               band(run_ex(controller, "blast")) == "a b c d >3" &&
               band(run_ex(controller, "bfirst")) == "a b c d >0" &&
               band(run_ex(controller, "bprevious 2")) == "a b c d >2",
           "the buffer commands walk the band like Vim walks the buffer list");
}

// 状態の 1 か所 with_tab_moved:
// 退避番号はタブと一緒に動き、使った順は順を変えずに位置だけ付け替える。
void verify_tab_moved_state()
{
    using nenenib::application::EditorState;
    EditorState state =
        EditorState::create(nenenib::core::Appearance::dark, nenenib::core::EditMode::ordinary);
    for (std::size_t count = 1; count < 4; ++count)
    {
        state = state.with_new_tab();
    }
    // 使った順: 3（今）→ 1 → 0 → 2。
    state = state.with_switched(2).with_switched(0).with_switched(1).with_switched(3);
    const auto ids = state.autosave_ids();
    const EditorState moved = state.with_tab_moved(0);
    const std::vector<std::size_t> order(moved.recency().order().begin(),
                                         moved.recency().order().end());
    expect(moved.active_tab() == 0 && moved.autosave_ids().size() == 4 &&
               moved.autosave_ids().at(0) == ids.at(3) && moved.autosave_ids().at(1) == ids.at(0) &&
               moved.autosave_ids().at(2) == ids.at(1) && moved.autosave_ids().at(3) == ids.at(2),
           "the autosave ids move with their tabs and keep their numbers");
    expect(order == std::vector<std::size_t>{0, 2, 1, 3},
           "the recency keeps its order and follows the new positions");
    expect(state.with_tab_moved(3).active_tab() == 3 && state.with_tab_moved(9).active_tab() == 3,
           "a move to the same place or outside the band changes nothing");
}

// `:tabmove`（実測の列: d を 0 → 末尾 → - → + → 1 → $）。退避番号と使った順も帯と一緒に動く。
void verify_tab_move()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    expect(band(run_ex(controller, "tabmove 0")) == "d a b c >0" &&
               band(run_ex(controller, "tabmove")) == "a b c d >3" &&
               band(run_ex(controller, "tabmove -")) == "a b d c >2" &&
               band(run_ex(controller, "tabmove +")) == "a b c d >3" &&
               band(run_ex(controller, "tabmove 1")) == "a d b c >1" &&
               band(run_ex(controller, "tabmove $")) == "a b c d >3",
           ":tabmove moves the active tab like the measured Vim sequence");
    const auto refused = run_ex(controller, "tabmove +9");
    expect(band(refused) == "a b c d >3" && notice(refused) == "E475: Invalid argument: +9",
           "a move outside the band stays and shows E475 with the argument");
    expect(notice(run_ex(controller, "tabmove x")) == "E475: Invalid argument: x" &&
               notice(run_ex(controller, "tabmove -0")) == "E475: Invalid argument: -0",
           "an unreadable argument and -0 show E475 like Vim");
    // 使った順: d（今）→ c → b → a。d を先頭へ動かしても、歩きの 1 歩は c。
    applied(controller, SwitchTab{2});
    applied(controller, SwitchTab{3});
    const auto moved = run_ex(controller, "tabmove 0");
    applied(controller, WalkRecentTab{nenenib::core::TabStep::next});
    const auto walked = controller.apply_frame(SettleRecentTab{});
    expect(band(moved) == "d a b c >0" && band(walked) == "d a b c >3",
           "the recency keeps its order across a move and Ctrl+Tab still goes to c");
}

// まだ読んでいないタブの間で動かしても読まず、一覧（session.v2）は帯の順で書く。
void verify_tab_move_unloaded()
{
    Editing editing(
        SessionReading{std::optional<Session>{Session{
            {SessionTab{work_path("a"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 1},
             SessionTab{work_path("b"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 0},
             SessionTab{work_path("c"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 2}},
            1}}},
        hold_four);
    EditorController &controller = editing.controller();
    const auto moved = run_ex(controller, "tabmove 0");
    expect(band(moved) == "b a c >0" && editing.files().reads() == 1,
           "moving between unloaded tabs reads nothing");
    const auto reached = controller.apply_frame(SwitchTab{1});
    expect(reached.document.title.text() == "a.txt" && editing.files().reads() == 2,
           "the unloaded tab left of the moved one is still the same file");
    applied(controller, EndSession{SessionEnd::window_closed});
    const auto &written = editing.session().written();
    expect(written.has_value() && written.value().tabs.size() == 3 &&
               written.value().tabs.at(0).path.file_name() == "b.txt" &&
               written.value().tabs.at(1).path.file_name() == "a.txt" &&
               written.value().tabs.at(2).path.file_name() == "c.txt" &&
               written.value().active == 1,
           "the session list is written in the moved band order");
}

// `:tabonly` は変更の無いタブを閉じ、未保存のタブは残して E37（Vim の文書）。`!` も未保存のタブを
// 閉じず、知らせも出さない（Vim の `!` は hidden にして残す・ADR 0057 の追補 5）。
void verify_tab_only()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, SwitchTab{1});
    applied(controller, InsertText{"x"});
    applied(controller, SwitchTab{2});
    const auto kept = run_ex(controller, "tabonly");
    expect(band(kept) == "● b c >1" &&
               notice(kept) == "E37: No write since last change (add ! to override)",
           ":tabonly keeps the unsaved tab and refuses with E37");
    const auto forced = run_ex(controller, "tabonly!");
    expect(band(forced) == "● b c >1" && notice(forced) == "none" && !forced.closing,
           ":tabonly! keeps the unsaved tab without a message");
    applied(controller, SwitchTab{0});
    applied(controller,
            nenenib::application::SaveDocument{work_path("b"), nenenib::core::TextEncoding::utf8});
    expect(band(run_ex(controller, "tabonly!")) == "b >0",
           ":tabonly! closes the other tabs once they are saved");
    expect(band(run_ex(controller, "tabonly")) == "b >0" && notice(controller.frame()) == "none",
           ":tabonly with one tab does nothing");

    Editing restored(
        SessionReading{std::optional<Session>{Session{
            {SessionTab{work_path("a"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 1},
             SessionTab{work_path("b"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 0},
             SessionTab{work_path("c"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 2}},
            1}}},
        hold_four);
    const auto alone = run_ex(restored.controller(), "tabonly");
    expect(band(alone) == "b >0" && restored.files().reads() == 1,
           ":tabonly closes unloaded tabs without reading them");
}

// 退避の写しのうち path の文書のもの（無ければ値なし）。
[[nodiscard]] std::optional<nenenib::application::AutosaveId> stored_id_of(Editing &editing,
                                                                           std::string_view name)
{
    for (const auto &snapshot : editing.autosave().stored())
    {
        if (snapshot.path.has_value() && snapshot.path.value().file_name() == name)
        {
            return snapshot.id;
        }
    }
    return std::nullopt;
}

[[nodiscard]] bool discarded(Editing &editing, std::optional<nenenib::application::AutosaveId> id)
{
    if (!id.has_value())
    {
        return true;
    }
    for (const auto &gone : editing.autosave().discarded())
    {
        if (gone.value == id.value().value)
        {
            return true;
        }
    }
    return false;
}

// `:tabonly!` は未保存の本文を聞かずに捨てない（M1）。アクティブでない束の未保存は帯に残り、その
// 自動退避も次の合図で消えない。
void verify_tab_only_forced_parked()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, SwitchTab{1});
    applied(controller, InsertText{"x"});
    applied(controller, SwitchTab{3});
    applied(controller, InsertText{"y"});
    applied(controller, nenenib::application::AutosaveTick{});
    const auto b_id = stored_id_of(editing, "b.txt");
    const auto d_id = stored_id_of(editing, "d.txt");
    applied(controller, SwitchTab{2});
    const auto forced = run_ex(controller, "tabonly!");
    applied(controller, nenenib::application::AutosaveTick{});
    expect(b_id.has_value() && d_id.has_value() && band(forced) == "● b c ● d >1" &&
               notice(forced) == "none",
           ":tabonly! keeps every unsaved parked tab");
    expect(!discarded(editing, b_id) && !discarded(editing, d_id),
           "the autosave of the kept unsaved tabs is not discarded");
    expect(vim_body(controller.apply_frame(SwitchTab{0})) == "xb" &&
               vim_body(controller.apply_frame(SwitchTab{2})) == "yd",
           "the kept unsaved tabs still hold their edits");
}

// まだ読んでいないタブは読まずに閉じ、未保存の束は残す。
void verify_tab_only_forced_unloaded()
{
    Editing editing(
        SessionReading{std::optional<Session>{Session{
            {SessionTab{work_path("a"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 1},
             SessionTab{work_path("b"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 0},
             SessionTab{work_path("c"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 2}},
            1}}},
        hold_four);
    EditorController &controller = editing.controller();
    applied(controller, VisibleLines{10});
    applied(controller, InsertText{"x"});
    applied(controller, SwitchTab{2});
    const auto forced = run_ex(controller, "tabonly!");
    expect(band(forced) == "● b c >1" && notice(forced) == "none" && editing.files().reads() == 2,
           ":tabonly! closes the unloaded tab unread and keeps the unsaved one");
    expect(vim_body(controller.apply_frame(SwitchTab{0})) == "xb",
           "the kept unsaved tab still holds its edit");
}

// 自動退避から戻した文書（未保存）も `:tabonly!` で閉じず、退避も消えない。
void verify_tab_only_forced_restored()
{
    Editing editing;
    EditorController &controller = editing.controller();
    applied(controller, VisibleLines{10});
    auto path = work_path("r");
    auto title = nenenib::core::tab_title_for(path, nenenib::core::SaveState::modified,
                                              nenenib::core::DisplayLanguage::japanese);
    editing.autosave().remain(
        nenenib::application::AutosaveRemnant{"2191/0", nenenib::application::AutosaveId{0},
                                              std::move(path), std::move(title),
                                              TextPosition{LineNumber{1}, Column{1}}},
        "restored");
    static_cast<void>(controller.autosave_remnants());
    applied(controller, nenenib::application::RestoreAutosave{});
    const auto r_id = stored_id_of(editing, "r.txt");
    applied(controller, SwitchTab{0});
    const auto forced = run_ex(controller, "tabonly!");
    applied(controller, nenenib::application::AutosaveTick{});
    expect(r_id.has_value() && band(forced) == "無題 ● r >0" && notice(forced) == "none",
           ":tabonly! keeps the tab restored from the autosave");
    expect(!discarded(editing, r_id) &&
               vim_body(controller.apply_frame(SwitchTab{1})) == "restored",
           "the restored tab keeps its body and its autosave");
}

// `:bd!` が捨てるのはアクティブな 1 枚だけ。`:enew!` は何も捨てない（新しいタブ）。
void verify_forced_buffer_scope()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, SwitchTab{1});
    applied(controller, InsertText{"x"});
    applied(controller, SwitchTab{3});
    applied(controller, InsertText{"y"});
    applied(controller, nenenib::application::AutosaveTick{});
    const auto b_id = stored_id_of(editing, "b.txt");
    const auto d_id = stored_id_of(editing, "d.txt");
    const auto dropped = run_ex(controller, "bd!");
    applied(controller, nenenib::application::AutosaveTick{});
    expect(band(dropped) == "a ● b c >2" && discarded(editing, d_id) && !discarded(editing, b_id),
           ":bdelete! drops only the active unsaved document");
    applied(controller, SwitchTab{1});
    const auto fresh = run_ex(controller, "enew!");
    applied(controller, nenenib::application::AutosaveTick{});
    expect(band(fresh) == "a ● b 無題 c >2" && !discarded(editing, b_id),
           ":enew! adds an untitled tab and drops nothing");
}

// `:bdelete` は今のタブを閉じる。未保存なら E89、`!` は捨てる。最後の 1 本は無題に替える。
void verify_buffer_delete()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, SwitchTab{1});
    applied(controller, InsertText{"x"});
    const auto refused = run_ex(controller, "bdelete");
    expect(band(refused) == "a ● b c d >1" &&
               notice(refused) ==
                   "E89: No write since last change for buffer 2 (add ! to override)",
           ":bdelete on an unsaved tab refuses with E89");
    expect(band(run_ex(controller, "bd!")) == "a c d >1", ":bdelete! drops the unsaved tab");
    expect(band(run_ex(controller, "bd")) == "a d >1" && band(run_ex(controller, "bd")) == "a >0",
           ":bdelete closes the active tab and moves to the neighbour");
    const std::size_t writes = editing.history().writes();
    const auto last = run_ex(controller, "bdelete");
    expect(band(last) == "無題 >0" && !last.closing,
           ":bdelete on the last tab leaves one untitled tab and keeps the window");
    const auto &written = editing.history().written();
    expect(editing.history().writes() == writes + 1 && written.has_value() &&
               !written.value().files.empty() &&
               written.value().files.front().file_name() == "a.txt",
           ":bdelete on the last tab remembers the closed file in the history");
}

// `:tabedit {file}` は開く道の 1 本（同じファイルは切り替え・失敗は 1 行の知らせ）。
void verify_tab_edit()
{
    Editing editing;
    hold_four(editing.files());
    EditorController &controller = editing.controller();
    applied(controller, VisibleLines{10});
    applied(controller, InsertText{"x"});
    expect(band(run_ex(controller, "tabedit C:\\work\\a.txt")) == "● 無題 a >1",
           ":tabedit opens the file in a new tab right of the active one");
    expect(band(run_ex(controller, "tabe")) == "● 無題 a 無題 >2" &&
               band(run_ex(controller, "enew")) == "● 無題 a 無題 無題 >3",
           ":tabedit without a name and :enew add an untitled tab");
    expect(band(run_ex(controller, "tabnew C:\\work\\a.txt")) == "● 無題 a 無題 無題 >1",
           ":tabnew of an open file switches to its tab");
    const auto missing = run_ex(controller, "tabedit C:\\work\\missing.txt");
    expect(band(missing) == "● 無題 a 無題 無題 >1" && notice(missing) != "none" &&
               !missing.document.last_failure.has_value(),
           "a missing file in a missing folder adds no tab and shows one line");
    editing.files().hold_folder("C:\\work");
    const auto named = run_ex(controller, "tabedit C:\\work\\missing.txt");
    expect(band(named) == "● 無題 a missing 無題 無題 >2" &&
               notice(named) == "\"missing.txt\" [New]" && !named.document.last_failure.has_value(),
           "a missing name in an existing folder opens an empty document of that name");
}

// ------------------------------------------------------------------ Ctrl-^ と g<Tab>

constexpr std::string_view control_caret = "\x1e";

void open_three_vim(Editing &editing)
{
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, CloseTab{3});
    applied(controller, SelectEditMode{nenenib::core::EditMode::vim});
    // 使った順: a（今）→ c → b。
    for (const std::size_t tab : {1U, 2U, 0U})
    {
        applied(controller, SwitchTab{tab});
    }
}

[[nodiscard]] std::size_t active_after(EditorController &controller, std::string_view keys)
{
    vim_normal(controller, keys);
    return controller.frame().active_tab;
}

// 回数の無い `Ctrl-^` と `g<Tab>` は最近使った順の 1 つ前（Ctrl+Tab を 1 回押して離した行き先）。
// `{N}Ctrl-^` は帯の N 番目、`g<Tab>` は回数を読まない（実測 `2g<Tab>`）。
void verify_alternate_tab_keys()
{
    Editing editing;
    open_three_vim(editing);
    EditorController &controller = editing.controller();
    expect(active_after(controller, control_caret) == 2 &&
               active_after(controller, control_caret) == 0,
           "Ctrl-^ goes to the tab used before and back");
    expect(active_after(controller, "g<Tab>") == 2 && active_after(controller, "g<Tab>") == 0 &&
               active_after(controller, "2g<Tab>") == 2,
           "g<Tab> goes to the tab used before and ignores a count");
    expect(active_after(controller, "2" + std::string(control_caret)) == 1 &&
               active_after(controller, "3" + std::string(control_caret)) == 2,
           "a count before Ctrl-^ names the tab in the band");
    const auto outside = active_after(controller, "9" + std::string(control_caret) + "x");
    expect(outside == 2 && vim_body(controller.frame()) == "c",
           "a count outside the band fails and drops the keys after it");
    const auto cancelled = active_after(controller, "d" + std::string(control_caret) + "x");
    expect(cancelled == 2 && vim_body(controller.frame()) == "c" &&
               !controller.vim_state().pending.has_value(),
           "an operator before Ctrl-^ is cancelled and the keys after it are dropped");
    vim_replay(controller, "v");
    vim_normal(controller, control_caret);
    expect(controller.frame().active_tab == 2 &&
               controller.vim_state().mode == nenenib::core::VimMode::visual,
           "Ctrl-^ in VISUAL fails and keeps VISUAL");
    vim_replay(controller, "<Esc>");
    expect(active_after(controller, "vg<Tab>") == 1 &&
               controller.vim_state().mode == nenenib::core::VimMode::normal,
           "g<Tab> in VISUAL switches and ends VISUAL like gt");

    Editing single;
    applied(single.controller(), SelectEditMode{nenenib::core::EditMode::vim});
    applied(single.controller(), InsertText{"a"});
    vim_normal(single.controller(), std::string(control_caret) + "x");
    expect(single.controller().frame().active_tab == 0 &&
               vim_body(single.controller().frame()) == "a",
           "Ctrl-^ with one tab fails and drops the keys after it");
}

// まだ読んでいないタブへの `Ctrl-^` は reach_tab を通って読む。
void verify_alternate_tab_unloaded()
{
    Editing editing(
        SessionReading{std::optional<Session>{Session{
            {SessionTab{work_path("a"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 1},
             SessionTab{work_path("b"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 0},
             SessionTab{work_path("c"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 2}},
            1}}},
        hold_four);
    EditorController &controller = editing.controller();
    applied(controller, SelectEditMode{nenenib::core::EditMode::vim});
    vim_normal(controller, control_caret);
    const auto frame = controller.frame();
    expect(frame.active_tab == 0 && frame.document.title.text() == "a.txt" &&
               editing.files().reads() == 2,
           "Ctrl-^ towards an unloaded tab reads it through reach_tab");
}

// ------------------------------------------------------------------ 枠（段 2）

[[nodiscard]] std::optional<nenenib::core::ExWindowCommand> window_of(std::string_view text)
{
    const auto result = nenenib::core::evaluate_ex(text, nenenib::core::default_editor_settings(),
                                                   nenenib::core::Appearance::dark);
    return result.has_value() ? result.value().window : std::nullopt;
}

[[nodiscard]] std::string window_file_of(std::string_view text)
{
    const auto result = nenenib::core::evaluate_ex(text, nenenib::core::default_editor_settings(),
                                                   nenenib::core::Appearance::dark);
    if (!result.has_value())
    {
        return "none";
    }
    return result.value()
        .window_path.transform([](const FilePath &path) { return std::string(path.text()); })
        .value_or("none");
}

// 名前（Vim 9.1 の最短の形）と引数。`:vs` は `:v`（:vglobal）に、`:sp` は `:s` に取られない。
void verify_split_names()
{
    using nenenib::core::ExWindowCommand;
    expect(window_of("sp") == ExWindowCommand::split_horizontal &&
               window_of("split") == ExWindowCommand::split_horizontal &&
               window_of("vs") == ExWindowCommand::split_vertical &&
               window_of("vsplit") == ExWindowCommand::split_vertical &&
               window_of("new") == ExWindowCommand::new_horizontal &&
               window_of("vne") == ExWindowCommand::new_vertical &&
               window_of("vnew") == ExWindowCommand::new_vertical &&
               window_of("clo") == ExWindowCommand::close &&
               window_of("close!") == ExWindowCommand::close &&
               window_of("on") == ExWindowCommand::only,
           "the split names read from their shortest Vim form");
    expect(window_file_of("sp C:\\work\\a.txt") == "C:\\work\\a.txt" &&
               window_file_of("vne C:\\work\\b.txt") == "C:\\work\\b.txt" &&
               window_file_of("vs") == "none",
           ":split and :vnew take one file name");
    expect(failure_of("sp!") == ExFailure::unsupported_argument &&
               failure_of("clo x") == ExFailure::unsupported_argument &&
               failure_of("2sp") == ExFailure::unsupported_argument &&
               failure_of("sp %") == ExFailure::unsupported_argument &&
               failure_of("ne") == ExFailure::unknown_command,
           "the forms Nib does not take yet are refused");
}

[[nodiscard]] std::string other_title(const EditorFrame &frame)
{
    const auto *const pane =
        frame.other.has_value() ? std::get_if<nenenib::application::PaneFrame>(&frame.other.value())
                                : nullptr;
    return pane == nullptr ? std::string("none") : std::string(pane->document.title.text());
}

// `:sp` `:vs` `:new` `:vne` `:clo`。2 枠のときの分ける命令は知らせだけで、開かない。
void verify_split_commands()
{
    using nenenib::core::SplitLayout;
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    const auto split = run_ex(controller, "sp");
    expect(split.layout == SplitLayout::horizontal && other_title(split) == "d.txt" &&
               band(split) == "a b c d >3",
           ":split shows the same document in two panes");
    const auto refused = run_ex(controller, "vs C:\\work\\a.txt");
    expect(refused.layout == SplitLayout::horizontal && band(refused) == "a b c d >3" &&
               notice(refused) != "none",
           "a second split is refused with a notice and opens nothing");
    const auto closed = run_ex(controller, "close");
    expect(closed.layout == SplitLayout::none && band(closed) == "a b c d >3",
           ":close closes the operated pane");
    const auto asked = run_ex(controller, "clo");
    expect(asked.layout == SplitLayout::none &&
               asked.close_request == std::optional<std::size_t>{3},
           ":close with one pane asks to close the tab");
    const auto opened = run_ex(controller, "vs C:\\work\\b.txt");
    expect(opened.layout == SplitLayout::vertical && opened.document.title.text() == "b.txt" &&
               other_title(opened) == "d.txt" && band(opened) == "a b c d >1",
           ":vsplit {file} opens the file in the operated pane");
    applied(controller, nenenib::application::ClosePane{});
    const auto fresh = run_ex(controller, "new");
    expect(fresh.layout == SplitLayout::horizontal && band(fresh) == "a b 無題 c d >2" &&
               other_title(fresh) == "b.txt",
           ":new splits and shows a new untitled tab");
    applied(controller, nenenib::application::ClosePane{});
    const auto vertical = run_ex(controller, "vnew C:\\work\\c.txt");
    expect(vertical.layout == SplitLayout::vertical && vertical.document.title.text() == "c.txt" &&
               other_title(vertical) == "無題",
           ":vnew {file} opens the file like :vsplit {file}");
}

constexpr std::string_view last_window_notice = "E444: Cannot close last window";

// 1 枠の `:close`（D199・ADR 0148 の追補・#2535）。タブが 2 つ以上なら `:tabclose` と同じ頼みを
// 1 意図だけ立て（未保存も断らず、窓の「保存しますか」へ）、最後のタブなら E444 で断る。
void verify_close_one_pane()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, SwitchTab{1});
    for (const std::string_view command : {"tabclose", "close", "close!", "clo"})
    {
        const auto asked = run_ex(controller, std::string(command));
        expect(asked.close_request == std::optional<std::size_t>{1} && !asked.closing &&
                   band(asked) == "a b c d >1" && notice(asked) == "none",
               ":close with one pane asks for the same tab as :tabclose");
    }
    expect(!controller.apply_frame(VisibleLines{10}).close_request.has_value(),
           "the request of :close lasts one intent");
    applied(controller, InsertText{"z"});
    const auto unsaved = run_ex(controller, "close");
    expect(unsaved.close_request == std::optional<std::size_t>{1} && notice(unsaved) == "none" &&
               unsaved.document.save_state == nenenib::core::SaveState::modified,
           ":close on an unsaved tab leaves the question to the window like :tabclose");
    // 再生の中では頼みだけを残し、後ろの x は閉じる前の文書に効かせない（#1569 と同じ限界）。
    applied(controller, SelectEditMode{nenenib::core::EditMode::vim});
    const std::string before = vim_body(controller.frame());
    vim_normal(controller, ":close<CR>x");
    expect(vim_body(controller.frame()) == before && controller.frame().tabs.size() == 4,
           "the keys after a replayed :close do not touch the tab to close");
}

void verify_close_last_window()
{
    Editing editing;
    EditorController &controller = editing.controller();
    applied(controller, VisibleLines{10});
    applied(controller, InsertText{"z"});
    for (const std::string_view command : {"close", "close!"})
    {
        const std::size_t rung = editing.bell().rings();
        const auto refused = run_ex(controller, std::string(command));
        expect(notice(refused) == last_window_notice && editing.bell().rings() == rung + 1 &&
                   !refused.close_request.has_value() && !refused.closing &&
                   refused.tabs.size() == 1 && vim_body(refused) == "z",
               ":close on the last window of the last tab shows E444, rings and closes nothing");
    }
    for (const std::string_view command : {"resize 10", "resize", "vertical resize 10"})
    {
        const std::size_t rung = editing.bell().rings();
        const auto resized = run_ex(controller, std::string(command));
        expect(notice(resized) == "none" && editing.bell().rings() == rung &&
                   resized.layout == nenenib::core::SplitLayout::none,
               ":resize with one pane stays silent like Vim");
    }
}

// `Ctrl-w c` は `:close` と同じ 1 本（#2535）。`Ctrl-w q` は 1 枠では今までどおり何もしない。
void verify_window_close_key()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, SelectEditMode{nenenib::core::EditMode::vim});
    applied(controller, SwitchTab{1});
    vim_normal(controller, "<C-w>q");
    expect(!controller.frame().close_request.has_value() && controller.frame().tabs.size() == 4 &&
               notice(controller.frame()) == "none",
           "Ctrl-w q with one pane still does nothing");
    vim_normal(controller, "<C-w>s");
    vim_normal(controller, "<C-w>c");
    expect(controller.frame().layout == nenenib::core::SplitLayout::none &&
               !controller.frame().close_request.has_value() &&
               band(controller.frame()) == "a b c d >1",
           "Ctrl-w c with two panes closes the operated pane and no tab");
    applied(controller, nenenib::application::VimKeyPress{nenenib::core::VimSpecialKey::control_w});
    const auto asked = controller.apply_frame(
        nenenib::application::VimKeyPress{nenenib::core::VimCharacter{U'c'}});
    expect(asked.close_request == std::optional<std::size_t>{1} && notice(asked) == "none" &&
               band(asked) == "a b c d >1",
           "Ctrl-w c with one pane asks to close the tab like :close");
    // 再生の中では `:close` と同じく頼みだけを残し、後ろの x は流さない。
    const std::string before = vim_body(controller.frame());
    vim_normal(controller, "<C-w>cx");
    expect(vim_body(controller.frame()) == before,
           "the keys after a replayed Ctrl-w c do not touch the tab to close");
}

void verify_window_close_key_last()
{
    using nenenib::core::VimMode;
    Editing editing;
    open_vim_document(editing, "abc\ndef");
    EditorController &controller = editing.controller();
    const std::size_t rung = editing.bell().rings();
    vim_normal(controller, "jvl<C-w>c");
    const auto refused = controller.frame();
    expect(notice(refused) == last_window_notice && editing.bell().rings() == rung + 1 &&
               !refused.close_request.has_value() && !refused.closing && refused.tabs.size() == 1,
           "Ctrl-w c on the last window of the last tab shows E444 and closes nothing");
    expect(refused.vim_mode == VimMode::normal && caret_at(refused, 2, 2),
           "and leaves VISUAL like Vim");
}

// `Ctrl-w n` は `:new`、`Ctrl-w x` は中身を入れ替えて側を保つ。Ctrl 付きの別名も同じ行。
void verify_split_keys()
{
    using nenenib::core::PaneSide;
    using nenenib::core::SplitLayout;
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, SelectEditMode{nenenib::core::EditMode::vim});
    vim_normal(controller, "<C-w>n");
    const auto fresh = controller.frame();
    expect(fresh.layout == SplitLayout::horizontal && band(fresh) == "a b c d 無題 >4" &&
               other_title(fresh) == "d.txt" && fresh.active_side == PaneSide::first,
           "Ctrl-w n splits and shows a new untitled tab");
    vim_normal(controller, "<C-w>x");
    const auto exchanged = controller.frame();
    expect(exchanged.document.title.text() == "d.txt" && other_title(exchanged) == "無題" &&
               exchanged.active_side == PaneSide::first && exchanged.active_tab == 3,
           "Ctrl-w x exchanges the panes and keeps the operated side");
    vim_normal(controller, "<C-w><C-x>");
    expect(controller.frame().document.title.text() == "無題" &&
               controller.frame().active_side == PaneSide::first,
           "Ctrl-w Ctrl-x is the same row as Ctrl-w x");
    vim_normal(controller, "<C-w><C-o>");
    expect(controller.frame().layout == SplitLayout::none, "Ctrl-w Ctrl-o is the same row as o");
    vim_normal(controller, "<C-w>x");
    expect(controller.frame().layout == SplitLayout::none &&
               controller.frame().document.title.text() == "無題",
           "Ctrl-w x with one pane does nothing");
}

// `Ctrl-w x` の後の編集は操作中の枠の文書にだけ当たる（レビュー m2）。
void verify_exchange_then_edit()
{
    using nenenib::core::SaveState;
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, SelectEditMode{nenenib::core::EditMode::vim});
    vim_normal(controller, "<C-w>n");
    vim_normal(controller, "<C-w>x");
    vim_replay(controller, "iz<Esc>");
    const auto edited = controller.frame();
    const auto *const other =
        edited.other.has_value()
            ? std::get_if<nenenib::application::PaneFrame>(&edited.other.value())
            : nullptr;
    expect(edited.document.title.text() == "● d.txt" && vim_body(edited) == "zd" &&
               other != nullptr && other->document.title.text() == "無題" &&
               other->document.save_state == SaveState::saved &&
               band(edited) == "a b c ● d 無題 >3",
           "an edit after Ctrl-w x changes only the document of the operated pane");
}

// 横のプレビューと並ぶ間（ADR 0155 の決定 4）: `Ctrl-w x` は何もせず、`:vsplit {file}`
// はプレビューを 本文の枠に替えてから開く。
void verify_split_over_preview()
{
    const auto previewed = [](Editing &editing)
    {
        hold_four(editing.files());
        editing.files().hold_at("C:\\work\\note.md", Bytes{std::string("# a\n")});
        applied(editing.controller(), VisibleLines{10});
        applied(editing.controller(), OpenDocument{FilePath::parse("C:\\work\\note.md").value()});
        applied(editing.controller(), nenenib::application::TogglePreview{});
    };
    Editing exchanged;
    previewed(exchanged);
    applied(exchanged.controller(), SelectEditMode{nenenib::core::EditMode::vim});
    vim_normal(exchanged.controller(), "<C-w>x");
    const auto kept = exchanged.controller().frame();
    expect(kept.document.title.text() == "note.md" && kept.other.has_value() &&
               std::holds_alternative<nenenib::application::PreviewFrame>(kept.other.value()),
           "Ctrl-w x beside the preview does nothing");
    Editing split;
    previewed(split);
    split.files().hold_folder("C:\\work");
    const auto opened = run_ex(split.controller(), "vs C:\\work\\a.txt");
    expect(opened.layout == nenenib::core::SplitLayout::vertical &&
               opened.document.title.text() == "a.txt" && other_title(opened) == "note.md",
           ":vsplit {file} over the preview puts a text pane there and opens the file");
}

// 2 枠で `:tabmove` しても、もう 1 つの枠は同じ文書のまま（レビュー m2）。
void verify_tab_move_split()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    const auto opened = run_ex(controller, "vs C:\\work\\b.txt");
    const auto moved = run_ex(controller, "tabmove 0");
    expect(band(opened) == "a b c d >1" && band(moved) == "b a c d >0" &&
               moved.document.title.text() == "b.txt" && other_title(moved) == "d.txt",
           ":tabmove with two panes keeps the other pane on the same document");
    const auto switched = controller.apply_frame(nenenib::application::SwitchPane{});
    expect(switched.document.title.text() == "d.txt" && switched.active_tab == 3 &&
               other_title(switched) == "b.txt",
           "switching panes after :tabmove reaches the moved positions");
}

// 起動の復元を裏で読んでいる間、仮の無題で `:tabmove` しても、揃った後の使った順は前回の一覧の
// 順位のまま（レビュー n3）。帯・知らせ・読みの頼みの順（Ctrl+Tab の 1 歩の行き先を含む）を
// 「動かさなかった起動」と比べる。
[[nodiscard]] std::string restoring_walk(const std::string &command)
{
    Editing editing(
        SessionReading{std::optional<Session>{Session{
            {SessionTab{work_path("a"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 1},
             SessionTab{work_path("b"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 0},
             SessionTab{work_path("c"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 2}},
            1}}},
        {},
        [](ScriptedFiles &files, ScriptedDocumentReads &reads)
        {
            hold_four(files);
            reads.defer_above(0);
        });
    EditorController &controller = editing.controller();
    applied(controller, VisibleLines{10});
    const auto waiting = command.empty() ? controller.frame() : run_ex(controller, command);
    editing.reads().finish(editing.reads().requests().back().ticket);
    const auto reached = controller.apply_frame(nenenib::application::WorkCompleted{});
    applied(controller, WalkRecentTab{nenenib::core::TabStep::next});
    const auto walked = controller.apply_frame(SettleRecentTab{});
    std::string text =
        band(waiting) + "|" + band(reached) + "|" + band(walked) + "|" + notice(walked) + "|";
    for (const auto &request : editing.reads().requests())
    {
        text += std::string(request.path.file_name()) + ",";
    }
    return text;
}

void verify_tab_move_while_restoring()
{
    const std::string plain = restoring_walk("");
    const std::string moved = restoring_walk("tabmove $");
    expect(plain == "無題 a b c >0|a b c >1|a b c >1|読み込み中: a.txt|b.txt,a.txt,c.txt,",
           "the restore walks from b to a, the tab used before it in the last session");
    expect(moved == "a b c 無題 >3|a b c >1|a b c >1|読み込み中: a.txt|b.txt,a.txt,c.txt,",
           "a :tabmove of the placeholder while restoring keeps the ranks of the last session");
}

// core の tab_command を直に読む（evaluate_ex は先に空白を畳むので、Tab
// と後ろの空白はここで縛る）。
[[nodiscard]] std::optional<nenenib::core::ExTabRequest> direct_tab_of(std::string_view text)
{
    const auto result = nenenib::core::tab_command(text);
    if (!result.has_value() || !result.value().has_value())
    {
        return std::nullopt;
    }
    return result.value().value().tab;
}

// 引数の前後の空白と Tab は捨て、名前の後ろの Tab も区切り。範囲は `:tablast` が E481 で断り、
// バッファの命令は Vim が受ける形なので、まだ持たない形として断る（Vim 9.1 の `:2bfirst` で実測）。
void verify_tab_blank_forms()
{
    expect(direct_tab_of("bN\t2").value_or(blank_request).number == std::optional<std::size_t>{2} &&
               direct_tab_of("bN 2 ").value_or(blank_request).number ==
                   std::optional<std::size_t>{2} &&
               direct_tab_of("bN 2\t").value_or(blank_request).number ==
                   std::optional<std::size_t>{2},
           "blanks and tabs around the count are dropped");
    const auto edited = direct_tab_of("tabedit\tC:\\work\\a.txt");
    expect(edited.has_value() && edited.value().path.has_value() &&
               edited.value().path.value().text() == "C:\\work\\a.txt",
           "a tab after :tabedit separates the file name");
    expect(failure_of("2tablast") == ExFailure::no_range_allowed &&
               failure_of("2bfirst") == ExFailure::unsupported_argument &&
               failure_of("2blast") == ExFailure::unsupported_argument &&
               failure_of("2bnext") == ExFailure::unsupported_argument,
           ":tablast refuses a range and the buffer commands with a range are not supported yet");
}

// `:tabedit` の名前が解けなくても、打った名前のまま開く道へ渡す。無題の最後の 1 本の `:bdelete` は
// 履歴に何も書かない。
void verify_tab_edit_unresolved()
{
    Editing editing;
    hold_four(editing.files());
    EditorController &controller = editing.controller();
    applied(controller, VisibleLines{10});
    editing.files().resolve_to(std::unexpected(nenenib::application::FileFailure::not_found));
    const auto opened = run_ex(controller, "tabedit C:\\work\\b.txt");
    expect(band(opened) == "b >0" && editing.files().resolve_input() == "C:\\work\\b.txt",
           "an unresolved name is opened as typed");
    Editing untitled;
    const auto last = run_ex(untitled.controller(), "bdelete");
    expect(band(last) == "無題 >0" && !last.closing && untitled.history().writes() == 0,
           ":bdelete of the last untitled tab remembers nothing");
    const auto resized = run_ex(untitled.controller(), "resize +2");
    expect(resized.layout == nenenib::core::SplitLayout::none && notice(resized) == "none",
           ":resize with one pane does nothing");
}
} // namespace

void verify_tab_ex_contracts()
{
    verify_tab_names();
    verify_tab_arguments();
    verify_tab_move_arguments();
    verify_tab_moved_to();
    verify_tab_moved_state();
    verify_tab_ends();
    verify_tab_move();
    verify_tab_move_unloaded();
    verify_tab_only();
    verify_tab_only_forced_parked();
    verify_tab_only_forced_unloaded();
    verify_tab_only_forced_restored();
    verify_forced_buffer_scope();
    verify_buffer_delete();
    verify_tab_edit();
    verify_alternate_tab_keys();
    verify_alternate_tab_unloaded();
    verify_split_names();
    verify_split_commands();
    verify_close_one_pane();
    verify_close_last_window();
    verify_window_close_key();
    verify_window_close_key_last();
    verify_split_keys();
    verify_exchange_then_edit();
    verify_tab_move_split();
    verify_split_over_preview();
    verify_tab_move_while_restoring();
    verify_tab_blank_forms();
    verify_tab_edit_unresolved();
}
} // namespace nenenib::tests
