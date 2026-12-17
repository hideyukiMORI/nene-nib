// すべてのタブを書く（#2202・ADR 0056 の 2026-12-08 の追補・施主決定 D160）。脇の束を保存済みに
// 置き直す口（with_parked_saved）・`:wa` `:wqa` `:xa` と操作「すべて保存」の 1 本（write_tabs）。
// 使う人のファイルを書く道なので、性質の試験が「書けた物だけ保存済み・残りは未保存のまま・本文は
// 1 バイトも変わらない・見ているタブと帯の並びが動かない・まだ読んでいないタブを読まない」を、
// 書ける・無題・書けない・外で変わったタブの並びを入れ替えて縛る。
#include "Scopes.hpp"

#include "AutosaveId.hpp"
#include "AutosaveTick.hpp"
#include "ChooseContextMenu.hpp"
#include "CodePageFailure.hpp"
#include "ContextMenu.hpp"
#include "ContextMenuItem.hpp"
#include "DiskState.hpp"
#include "Document.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorState.hpp"
#include "EndSession.hpp"
#include "FileFailure.hpp"
#include "FileStamp.hpp"
#include "FirstFramePresented.hpp"
#include "NewTab.hpp"
#include "OpenDocument.hpp"
#include "OpenTabMenu.hpp"
#include "OutsideChange.hpp"
#include "SaveDocument.hpp"
#include "SaveEveryTab.hpp"
#include "SaveGuard.hpp"
#include "SelectEditMode.hpp"
#include "Session.hpp"
#include "SessionEnd.hpp"
#include "SessionTab.hpp"
#include "SwitchTab.hpp"
#include "TabMenuSituation.hpp"
#include "TestSupport.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WindowActivated.hpp"
#include "WindowQuit.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using app::AutosaveId;
using app::FileStamp;

constexpr FileStamp opened_stamp{6, 100};
constexpr FileStamp outside_stamp{9, 200};
constexpr FileStamp saved_stamp{7, 300};

[[nodiscard]] std::string work(std::string_view name)
{
    return "C:\\work\\" + std::string(name) + ".txt";
}

[[nodiscard]] core::FilePath work_path(std::string_view name)
{
    return core::FilePath::parse(work(name)).value();
}

[[nodiscard]] std::string message(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : "";
}

[[nodiscard]] app::SessionTab session_tab(std::string_view name, std::size_t rank)
{
    return app::SessionTab{work_path(name),
                           core::TextPosition{core::LineNumber{1}, core::Column{1}},
                           core::LineNumber{1}, rank};
}

// 前回の一覧 [r0, a, r1] から起こす（a だけ読み、r0 と r1 はまだ読んでいないタブ）。
[[nodiscard]] SessionReading restored_session()
{
    return SessionReading{std::optional<app::Session>{
        app::Session{{session_tab("r0", 1), session_tab("a", 0), session_tab("r1", 2)}, 1}}};
}

void hold_restored(ScriptedFiles &files)
{
    for (const std::string_view name : {"r0", "a", "r1"})
    {
        files.hold_at(work(name), Bytes{std::string(name) + "-orig"});
    }
}

// 1 字の種類のタブをアクティブの右に足す: w は書ける・f は書けない・o は外で変わった（どれも名前
// があり、開いたときの印つき）・u は無題。どれも未保存にする（名前のあるタブは "x-orig!"）。
void add_tab(Editing &editing, char kind)
{
    auto &controller = editing.controller();
    if (kind == 'u')
    {
        applied(controller, app::NewTab{});
        vim_replay(controller, "ibody<Esc>");
        return;
    }
    const std::string name(1, kind);
    editing.files().hold_at(work(name), Bytes{name + "-orig"});
    editing.files().hold_stamp(work(name), opened_stamp);
    editing.reads().stamp_at(work(name), opened_stamp);
    applied(controller, app::OpenDocument{work_path(name)});
    vim_replay(controller, "A!<Esc>");
    if (kind == 'f')
    {
        editing.files().refuse_writes_at(work(name), app::FileFailure::unwritable);
    }
    if (kind == 'o')
    {
        editing.files().hold_at(work(name), Bytes{name + "-outside"});
        editing.files().hold_stamp(work(name), outside_stamp);
    }
}

// 性質の試験の外の種類: m は外で消された・e は今の文字コード（cp932）で書けない字がある・d は
// 保存の形（改行）だけを変えた（本文は "d-orig\n" のまま）。
void add_other_tab(Editing &editing, char kind)
{
    auto &controller = editing.controller();
    const std::string name(1, kind);
    editing.files().hold_at(work(name), Bytes{name + (kind == 'd' ? "-orig\n" : "-orig")});
    editing.files().hold_stamp(work(name), opened_stamp);
    editing.reads().stamp_at(work(name), opened_stamp);
    applied(controller, app::OpenDocument{work_path(name)});
    if (kind == 'd')
    {
        static_cast<void>(run_ex(controller, "set ff=dos"));
        return;
    }
    vim_replay(controller, "A!<Esc>");
    if (kind == 'm')
    {
        editing.files().hold_stamp(work(name), std::unexpected(app::FileFailure::not_found));
    }
    if (kind == 'e')
    {
        static_cast<void>(run_ex(controller, "set fenc=cp932"));
        editing.code_pages().encode_to(std::unexpected(app::CodePageFailure::unencodable));
    }
}

void prepare(Editing &editing, std::string_view kinds)
{
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    for (const char kind : kinds)
    {
        add_tab(editing, kind);
    }
}

// 帯の位置の種類（0 は r0・1 は a・その右に kinds・最後は r1）。
[[nodiscard]] char kind_at(std::string_view kinds, std::size_t position)
{
    if (position == 0 || position == kinds.size() + 2)
    {
        return 'r';
    }
    return position == 1 ? 'a' : kinds.at(position - 2);
}

[[nodiscard]] std::string expected_body(char kind)
{
    switch (kind)
    {
    case 'u':
        return "body";
    case 'a':
        return "a-orig";
    default:
        return std::string(1, kind) + "-orig!";
    }
}

// 書けなかったタブの 1 行の頭（帯の左から最初の 1 つ）。
[[nodiscard]] std::string miss_text(char kind, std::size_t position, core::DisplayLanguage language)
{
    switch (kind)
    {
    case 'u':
        return "E141: No file name for buffer " + std::to_string(position + 1);
    case 'f':
        return "\"f.txt\" Could not write file";
    default:
        return core::ui_text_filled(core::UiMessage::notice_tab_outside_kept, language, {"o.txt"});
    }
}

[[nodiscard]] std::string expected_miss(std::string_view kinds, std::size_t left,
                                        core::DisplayLanguage language)
{
    for (std::size_t position = 0; position < kinds.size() + 3; ++position)
    {
        const char kind = kind_at(kinds, position);
        if (kind == 'u' || kind == 'f' || kind == 'o')
        {
            const std::string others =
                left > 1 ? core::ui_text_filled(core::UiMessage::notice_others, language,
                                                {std::to_string(left - 1)})
                         : std::string{};
            return miss_text(kind, position, language) + others;
        }
    }
    return "";
}

// 読みの頼みに、まだ読んでいないタブの経路が無い。
[[nodiscard]] bool unloaded_untouched(Editing &editing)
{
    return std::ranges::none_of(editing.reads().requests(),
                                [](const app::DocumentReadRequest &request)
                                {
                                    return request.path.text() == work("r0") ||
                                           request.path.text() == work("r1");
                                }) &&
           !editing.files().written_at(work("r0")).has_value() &&
           !editing.files().written_at(work("r1")).has_value();
}

// 読み込み済みのタブを順に映して本文を確かめる（確かめの最後に切り替える）。
[[nodiscard]] bool bodies_kept(Editing &editing, std::string_view kinds)
{
    for (std::size_t position = 1; position < kinds.size() + 2; ++position)
    {
        applied(editing.controller(), app::SwitchTab{position});
        if (vim_body(editing.controller().frame()) != expected_body(kind_at(kinds, position)))
        {
            return false;
        }
    }
    return true;
}

// 印を確かめる回数: 名前のある未保存のタブ（f o w）に 1 回ずつ、見ているタブが名前のある未保存なら
// 頭と自分の番の 2 回（#2202 のレビュー 1）。
[[nodiscard]] std::size_t stamp_checks_wanted(std::string_view kinds, std::size_t active)
{
    const char kind = kind_at(kinds, active);
    return kind == 'w' || kind == 'f' ? 4U : 3U;
}

// 見ているタブが外で変わっていないときの 1 つの並び。
void verify_one_order(std::string_view kinds, std::size_t active, std::string_view command)
{
    Editing editing(restored_session(), hold_restored);
    prepare(editing, kinds);
    auto &controller = editing.controller();
    applied(controller, app::SwitchTab{active});
    const auto before = controller.frame();
    const std::size_t reads = editing.reads().requests().size();
    const auto after = run_ex(controller, std::string(command));
    // 書けたのは w だけで、書いた中身は本文そのもの。
    expect(editing.files().written_at(work("w")) == std::optional<std::string>{"w-orig!"} &&
               !editing.files().written_at(work("f")).has_value() &&
               !editing.files().written_at(work("o")).has_value(),
           "only the writable tab reaches the disk, with its body as it is");
    bool states = after.tabs.size() == before.tabs.size();
    for (std::size_t position = 0; states && position < after.tabs.size(); ++position)
    {
        const char kind = kind_at(kinds, position);
        const auto wanted = kind == 'u' || kind == 'f' || kind == 'o' ? core::SaveState::modified
                                                                      : core::SaveState::saved;
        states = after.tabs.at(position).save_state == wanted &&
                 after.tabs.at(position).path == before.tabs.at(position).path;
    }
    expect(states, "written tabs are saved, the others stay unsaved and the band keeps its order");
    expect(after.active_tab == before.active_tab && !after.closing &&
               !controller.delivery().window_quit.has_value(),
           "the active tab stays and the window stays open while tabs are left");
    expect(message(after) == expected_miss(kinds, 3, controller.display_language()),
           "one line names the first tab left from the left and counts the others");
    expect(editing.reads().requests().size() == reads + 1 && unloaded_untouched(editing),
           "only the tab changed outside is read to compare and unloaded tabs are never read");
    expect(editing.files().stamp_checks() == stamp_checks_wanted(kinds, active) &&
               !controller.delivery().outside_question.has_value(),
           "each named unsaved tab is checked just before its write and no question is asked for "
           "a parked tab");
    expect(bodies_kept(editing, kinds), "no tab body changes by a single byte");
}

// 見ているタブが外で変わっていた: 今の `:w` と同じ問いを先に立て、何も書かない。上書きの答えの後の
// 続き（rest）が残りを書く。
void verify_active_outside_order(std::string_view kinds, std::size_t active)
{
    Editing editing(restored_session(), hold_restored);
    prepare(editing, kinds);
    auto &controller = editing.controller();
    applied(controller, app::SwitchTab{active});
    const auto asked = run_ex(controller, "wa");
    const auto question = controller.delivery().outside_question;
    expect(editing.files().writes() == 0 && editing.files().stamp_checks() == 1 &&
               question.has_value() && question.value().change == app::OutsideChange::changed &&
               question.value().rest.has_value() && question.value().rest.value().active_answered &&
               asked.active_tab == active,
           "the active tab changed outside asks first and nothing is written yet");
    if (!question.has_value() || !question.value().rest.has_value())
    {
        return;
    }
    editing.files().stamp_writes(saved_stamp);
    auto overwrite = question.value().save;
    overwrite.guard = app::SaveGuard::overwrite;
    overwrite.answering = question.value().document;
    applied(controller, overwrite);
    const auto rest = controller.apply_frame(question.value().rest.value());
    expect(editing.files().written_at(work("o")) == std::optional<std::string>{"o-orig!"} &&
               editing.files().written_at(work("w")) == std::optional<std::string>{"w-orig!"} &&
               !editing.files().written_at(work("f")).has_value(),
           "after the overwrite answer the rest is written like :wa");
    expect(rest.active_tab == active &&
               message(rest) == expected_miss(std::string(kinds).replace(kinds.find('o'), 1, "w"),
                                              2, controller.display_language()) &&
               unloaded_untouched(editing),
           "the rest leaves the untitled and the unwritable tab and names the first of them");
    expect(bodies_kept(editing, kinds), "no tab body changes by a single byte");
}

// 書ける・無題・書けない・外で変わったタブの 24 の並び × 見ているタブ 5 か所。`:wa` と `:wqa` と
// `:xa` を順に回す。
// 1 つの並びを見ているタブの 5 か所で回す（命令は wa → wqa → xa の順に巡る）。
void verify_order_everywhere(const std::string &kinds, std::size_t &round)
{
    for (std::size_t active = 1; active < kinds.size() + 2; ++active)
    {
        if (kind_at(kinds, active) == 'o')
        {
            verify_active_outside_order(kinds, active);
            continue;
        }
        constexpr std::array<std::string_view, 3> commands{"wa", "wqa", "xa"};
        verify_one_order(kinds, active, commands.at(round++ % commands.size()));
    }
}

void verify_write_tabs_property()
{
    std::string kinds = "fouw";
    std::size_t round = 0;
    do
    {
        verify_order_everywhere(kinds, round);
    } while (std::ranges::next_permutation(kinds).found);
}

// 口の不変条件: アクティブ・範囲の外・まだ読んでいない文書では同じ状態。脇の束は文書と表示値
// だけが替わり、本文・履歴・使った順・退避番号・切り替えの回数は同じ。
void verify_parked_saved()
{
    using app::EditorState;
    auto state =
        EditorState::create(core::Appearance::dark, core::EditMode::ordinary).with_new_tab();
    state = state.with_switched(0);
    const auto *bundle = state.parked_bundle_at(1);
    expect(bundle != nullptr, "the second tab is parked");
    const auto saved_document =
        app::saved_document(bundle->document, work_path("w"), core::TextEncoding::utf8,
                            bundle->history.content_position());
    expect(state.with_parked_saved(state.active_tab(), saved_document).parked().at(0) ==
                   state.parked().at(0) &&
               state.with_parked_saved(9, saved_document).parked().at(0) == state.parked().at(0),
           "the active tab and a position past the band change nothing");
    const auto saved = state.with_parked_saved(1, saved_document);
    const auto *after = saved.parked_bundle_at(1);
    expect(after != nullptr && after->document.path == std::optional{work_path("w")} &&
               after->view.save_state == core::SaveState::saved &&
               after->view.path == std::optional{work_path("w")} &&
               after->text.text() == bundle->text.text() &&
               after->history.size() == bundle->history.size() &&
               saved.active_tab() == state.active_tab() &&
               saved.autosave_ids() == state.autosave_ids() &&
               saved.tab_switches() == state.tab_switches() &&
               std::ranges::equal(saved.recency().order(), state.recency().order()),
           "a parked bundle becomes saved without touching its body, the band or the order");
}

// 書く物が無い `:wa` は何も出さない（Vim と同じ）。全部書けた `:wa` は Written、`:wqa` は閉じる。
// 操作の道は数を出す。
void verify_clean_runs()
{
    Editing clean(restored_session(), hold_restored);
    prepare(clean, "");
    const auto nothing = run_ex(clean.controller(), "wa");
    expect(message(nothing).empty() && clean.files().writes() == 0 && !nothing.closing &&
               clean.bell().rings() == 0,
           "a write of every tab with nothing to write says nothing");
    Editing all(restored_session(), hold_restored);
    prepare(all, "w");
    applied(all.controller(), app::SwitchTab{1});
    const auto written = run_ex(all.controller(), "wa");
    expect(message(written) == "Written" && written.tabs.at(2).save_state == core::SaveState::saved,
           "a full write of every tab says Written like :w");
    Editing quit(restored_session(), hold_restored);
    prepare(quit, "w");
    const auto closed = run_ex(quit.controller(), "xa");
    expect(quit.controller().delivery().window_quit == std::optional{app::WindowQuit::checked} &&
               closed.tabs.size() == 4 && !closed.closing,
           ":xa asks to close the window like the close button once every tab is written");
    Editing operation(restored_session(), hold_restored);
    prepare(operation, "w");
    const auto counted = operation.controller().apply_frame(app::SaveEveryTab{});
    expect(message(counted) == core::ui_text_filled(core::UiMessage::notice_tabs_written,
                                                    operation.controller().display_language(),
                                                    {"1"}),
           "the save-all operation counts the tabs it wrote");
    expect(message(operation.controller().apply_frame(app::SaveEveryTab{})) ==
               core::ui_text(core::UiMessage::notice_tabs_none_unsaved,
                             operation.controller().display_language()),
           "the save-all operation says so when nothing is left to write");
}

// 保存した脇のタブへ切り替えて `u` で戻すと未保存に戻る（保存時点は束の履歴の位置）。自動退避は
// 次の合図で消える。
void verify_saved_parked_tab_afterwards()
{
    Editing editing(restored_session(), hold_restored);
    prepare(editing, "w");
    auto &controller = editing.controller();
    applied(controller, app::SwitchTab{1});
    applied(controller, app::AutosaveTick{});
    const auto stored = editing.autosave().stored().size();
    static_cast<void>(run_ex(controller, "wa"));
    applied(controller, app::AutosaveTick{});
    const AutosaveId written = editing.autosave().stored().front().id;
    expect(stored == 1 && std::ranges::find(editing.autosave().discarded(), written) !=
                              editing.autosave().discarded().end(),
           "the autosave of a parked tab written by :wa is discarded on the next tick");
    applied(controller, app::SwitchTab{2});
    expect(controller.frame().document.save_state == core::SaveState::saved,
           "the written tab is still saved when it comes to the front");
    vim_replay(controller, "u");
    expect(controller.frame().document.save_state == core::SaveState::modified,
           "undo after the save brings the unsaved mark back");
}

// 取消の答え（何も送らない）なら残りも書かない。
void verify_active_question_cancelled()
{
    Editing editing(restored_session(), hold_restored);
    prepare(editing, "wo");
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "wqa"));
    expect(controller.delivery().outside_question.has_value() && editing.files().writes() == 0,
           "the question comes first");
    applied(controller, app::SwitchTab{1});
    expect(editing.files().writes() == 0 && !controller.frame().closing,
           "a cancelled question leaves every tab unwritten and the window open");
}

// `:wqa` で閉じた後も × と同じく一覧が書かれ、次の起動で全部のタブが戻る（施主決定 D160 の 1）。
// ui は頼みを受けて × と同じ end_window → leave(window_closed) を通し、EndSession を送る。
void verify_quit_keeps_session()
{
    Editing editing(restored_session(), hold_restored);
    prepare(editing, "w");
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "wqa"));
    expect(controller.delivery().window_quit == std::optional{app::WindowQuit::checked},
           "wqall asks to close the window once every tab is written");
    applied(controller, app::EndSession{app::SessionEnd::window_closed});
    const auto &written = editing.session().written();
    expect(written.has_value() && written.value().tabs.size() == 4 && written.value().active == 2,
           "the closed window lists every tab to restore, unloaded tabs included");
}

// タブのメニューの「すべて保存」は、まだ読んでいないタブで開いても読まずに全部のタブに効き、
// 切り替えない（`:wa` と同じ 1 本・D160 の 4）。
void verify_tab_menu_save_all()
{
    Editing editing(restored_session(), hold_restored);
    prepare(editing, "w");
    auto &controller = editing.controller();
    const auto items = core::tab_menu_items(core::TabMenuSituation{true, false, true, true});
    const auto row = std::ranges::find(items, core::EditorOperation::save_all,
                                       &core::ContextMenuItem::operation);
    expect(row != items.end() && row->enabled, "the tab menu lists save all, enabled everywhere");
    applied(controller, app::OpenTabMenu{50, 40, 0});
    const auto chosen = controller.apply_frame(
        app::ChooseContextMenu{static_cast<std::size_t>(std::distance(items.begin(), row))});
    expect(editing.files().written_at(work("w")) == std::optional<std::string>{"w-orig!"} &&
               chosen.active_tab == 2 && unloaded_untouched(editing),
           "save all from the menu of an unloaded tab writes the others without switching");
}

// 同じファイルを別の綴りで開いた count 個のタブ（帯の順・本文は "s-orig" に番号）を、見ている
// タブ active で `:wa`。保存済みと見せたタブの本文は必ずディスクの中身と同じ（#2202 のレビュー 1:
// 脇を書いた後に見ているタブが黙って上書きしない）。書けるのは帯の左の 1 つだけ。
void verify_alias_order(std::size_t count, std::size_t active)
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{vim_visible_lines});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    const std::string disk = "C:\\disk\\s.txt";
    std::vector<std::string> spellings;
    for (std::size_t index = 0; index < count; ++index)
    {
        spellings.push_back("C:\\alias" + std::to_string(index) + "\\s.txt");
        editing.files().alias(spellings.back(), disk);
    }
    editing.files().hold_at(disk, Bytes{"s-orig"});
    editing.files().hold_stamp(disk, opened_stamp);
    std::vector<std::size_t> positions;
    for (std::size_t index = 0; index < count; ++index)
    {
        editing.reads().stamp_at(spellings.at(index), opened_stamp);
        applied(controller, app::OpenDocument{core::FilePath::parse(spellings.at(index)).value()});
        vim_replay(controller, "A" + std::to_string(index) + "<Esc>");
        positions.push_back(controller.active_tab());
    }
    applied(controller, app::SwitchTab{positions.at(active)});
    const auto after = run_ex(controller, "wa");
    const std::optional<std::string> on_disk = editing.files().written_at(disk);
    std::size_t saved = 0;
    bool agreed = true;
    for (std::size_t index = 0; index < count; ++index)
    {
        if (after.tabs.at(positions.at(index)).save_state != core::SaveState::saved)
        {
            continue;
        }
        ++saved;
        applied(controller, app::SwitchTab{positions.at(index)});
        agreed = agreed && on_disk == std::optional{vim_body(controller.frame())};
    }
    expect(saved == 1 && agreed && on_disk == std::optional<std::string>{"s-orig0"},
           "with one file under several spellings only the leftmost tab is saved and every tab "
           "shown saved matches the disk");
}

void verify_alias_orders()
{
    verify_alias_order(2, 0);
    verify_alias_order(2, 1);
    for (std::size_t active = 0; active < 3; ++active)
    {
        verify_alias_order(3, active);
    }
}

// 消された・文字コードで書けない・保存の形だけを変えた脇のタブ。消えたファイルは作り直さず、
// 書けない字は書かず、形だけの変更は CRLF に写して書く。`:wa` は左から最初の 1 つの文。
void verify_other_parked_tabs()
{
    Editing editing(restored_session(), hold_restored);
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    for (const char kind : std::string_view{"med"})
    {
        add_other_tab(editing, kind);
    }
    auto &controller = editing.controller();
    applied(controller, app::SwitchTab{1});
    const auto after = run_ex(controller, "wa");
    const std::string others =
        core::ui_text_filled(core::UiMessage::notice_others, controller.display_language(), {"1"});
    expect(!editing.files().written_at(work("m")).has_value() &&
               !editing.files().written_at(work("e")).has_value() &&
               editing.files().written_at(work("d")) == std::optional<std::string>{"d-orig\r\n"},
           "a deleted file is not recreated, an unencodable tab is not written and a line ending "
           "change is written");
    expect(after.tabs.at(2).save_state == core::SaveState::modified &&
               after.tabs.at(3).save_state == core::SaveState::modified &&
               after.tabs.at(4).save_state == core::SaveState::saved &&
               message(after) == core::ui_text_filled(core::UiMessage::notice_outside_missing,
                                                      controller.display_language(), {"m.txt"}) +
                                     others,
           "the deleted tab is named first and the others are counted");
}

// 種類を足して見ているタブ a から「すべて保存」を送り、出た 1 行を返す（other は add_other_tab の
// 種類）。
[[nodiscard]] std::string operation_miss_line(std::string_view kinds, bool other)
{
    Editing editing(restored_session(), hold_restored);
    prepare(editing, other ? "" : kinds);
    for (const char kind : other ? kinds : std::string_view{})
    {
        add_other_tab(editing, kind);
    }
    applied(editing.controller(), app::SwitchTab{1});
    return message(editing.controller().apply_frame(app::SaveEveryTab{}));
}

// F1 とタブのメニューの「すべて保存」は、書かなかった理由を ui_text の文で言う（`:wa` の Vim の
// 報せの形にしない・CNF-016・D82）。
void verify_operation_miss_texts()
{
    const auto first_line = operation_miss_line;
    const auto language = core::DisplayLanguage::japanese;
    const std::string one = core::ui_text_filled(core::UiMessage::notice_others, language, {"1"});
    expect(first_line("u", false) ==
               core::ui_text_filled(core::UiMessage::notice_tab_untitled_kept, language, {"3"}),
           "save all names an untitled tab by its place in the band");
    expect(first_line("fu", false) ==
               core::ui_text_filled(core::UiMessage::notice_tab_unwritten, language, {"f.txt"}) +
                   one,
           "save all says a tab could not be saved");
    expect(first_line("e", true) ==
               core::ui_text_filled(core::UiMessage::notice_tab_unencodable, language, {"e.txt"}),
           "save all says the encoding cannot hold the text");
}

// 書き手が開いたまま（ADR 0202 の追補 4）で diverged の印の脇のタブは、印が開いたときと同じでも
// 書かない（中身を比べて外で変わったとして残す）。
void verify_parked_diverged()
{
    Editing editing;
    auto &controller = editing.controller();
    const std::string note = work("n");
    applied(controller, app::FirstFramePresented{});
    applied(controller, app::VisibleLines{vim_visible_lines});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    editing.files().hold_at(note, Bytes{"alpha\n"});
    editing.files().hold_stamp(note, opened_stamp);
    editing.reads().stamp_at(note, opened_stamp);
    editing.stamps().hold(note, opened_stamp);
    applied(controller, app::OpenDocument{work_path("n")});
    vim_replay(controller, "Ax<Esc>");
    editing.files().hold_at(note, Bytes{"alpha\nhalf"});
    editing.reads().stamp_at(note, outside_stamp);
    editing.stamps().hold(note, outside_stamp);
    editing.files().hold_stamp(note, outside_stamp);
    editing.reads().writer_at(note, true);
    applied(controller, app::WindowActivated{});
    editing.stamps().finish();
    applied(controller, app::WorkCompleted{});
    editing.reads().finish_all();
    applied(controller, app::WorkCompleted{});
    expect(controller.frame().tabs.at(controller.active_tab()).disk == app::DiskState::diverged,
           "a file held open by a writer marks the unsaved tab diverged");
    // メモリーマップの書き手は印を動かさない。
    editing.files().hold_stamp(note, opened_stamp);
    applied(controller, app::NewTab{});
    const auto after = run_ex(controller, "wa");
    expect(!editing.files().written_at(note).has_value() &&
               message(after) == core::ui_text_filled(core::UiMessage::notice_tab_outside_kept,
                                                      controller.display_language(), {"n.txt"}),
           "a parked diverged tab is left unwritten even when its stamp did not move");
}
} // namespace

void verify_write_tabs_scope()
{
    verify_alias_orders();
    verify_other_parked_tabs();
    verify_operation_miss_texts();
    verify_parked_diverged();
    verify_tab_menu_save_all();
    verify_quit_keeps_session();
    verify_parked_saved();
    verify_clean_runs();
    verify_saved_parked_tab_afterwards();
    verify_active_question_cancelled();
    verify_write_tabs_property();
}
} // namespace nenenib::tests
