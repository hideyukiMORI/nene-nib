// 自動退避の計画と controller の結線（ADR 0137 の決定 2〜5・8）。
#include "Appearance.hpp"
#include "AutosaveFailure.hpp"
#include "AutosaveForm.hpp"
#include "AutosaveId.hpp"
#include "AutosaveLedger.hpp"
#include "AutosaveMark.hpp"
#include "AutosavePlan.hpp"
#include "AutosaveRemnant.hpp"
#include "AutosaveSnapshot.hpp"
#include "AutosaveStep.hpp"
#include "AutosaveTick.hpp"
#include "CaretMotion.hpp"
#include "CloseTab.hpp"
#include "CodePageFailure.hpp"
#include "Column.hpp"
#include "DiscardAutosave.hpp"
#include "DisplayText.hpp"
#include "Document.hpp"
#include "DocumentByteLimit.hpp"
#include "DocumentView.hpp"
#include "Edit.hpp"
#include "EditBoundary.hpp"
#include "EditHistory.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorState.hpp"
#include "EndSession.hpp"
#include "FilePath.hpp"
#include "InsertText.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "MoveCaret.hpp"
#include "NewTab.hpp"
#include "Offset.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "RestoreAutosave.hpp"
#include "SaveDocument.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "ScriptedAutosave.hpp"
#include "SelectDocumentFormat.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "SessionEnd.hpp"
#include "SwitchTab.hpp"
#include "TabTitle.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "TextViewGeometry.hpp"
#include "UnloadedDocument.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;
using app::AutosaveId;
using app::AutosaveLedger;
using app::AutosaveStep;
using app::EditorState;

using Plan = std::vector<std::pair<AutosaveId, AutosaveStep>>;

[[nodiscard]] char step_letter(AutosaveStep step)
{
    switch (step)
    {
    case AutosaveStep::store:
        return 's';
    case AutosaveStep::discard:
        return 'd';
    case AutosaveStep::keep:
        return 'k';
    case AutosaveStep::oversized:
        return 'o';
    }
    std::unreachable();
}

// 計画を「番号と仕事の頭文字」の列で読む（例: "0s 1k 7d"）。
[[nodiscard]] std::string printed(const Plan &plan)
{
    std::string text;
    for (const auto &[id, step] : plan)
    {
        if (!text.empty())
        {
            text += ' ';
        }
        text += std::to_string(id.value);
        text += step_letter(step);
    }
    return text;
}

[[nodiscard]] std::string planned(const EditorState &state, const AutosaveLedger &ledger)
{
    return printed(app::autosave_plan(state, ledger));
}

[[nodiscard]] EditorState fresh()
{
    return EditorState::create(core::Appearance::dark, core::EditMode::ordinary);
}

// アクティブな文書に 1 打鍵ぶんの編集を積む（本文は計画に関わらないので触らない）。
[[nodiscard]] EditorState typed(const EditorState &state, core::EditBoundary boundary)
{
    const std::size_t at = state.history().position();
    return state.with_history(
        state.history().pushed(core::Edit{core::Offset{at}, "", "x", core::Offset{at}}, boundary));
}

[[nodiscard]] EditorState saved(const EditorState &state)
{
    return state.with_document(
        app::Document{sample_path(), core::TextEncoding::utf8, state.history().position()});
}

[[nodiscard]] app::UnloadedDocument unloaded()
{
    const core::FilePath path = sample_path();
    return app::UnloadedDocument{
        path, core::TextPosition{core::LineNumber{1}, core::Column{1}}, core::LineNumber{1},
        app::DocumentView{core::tab_title_for(path, core::SaveState::saved,
                                              nenenib::core::DisplayLanguage::japanese),
                          path, core::TextEncoding::utf8, core::SaveState::saved, std::nullopt}};
}

// アクティブな文書を今の形で退避したときの印。
[[nodiscard]] app::AutosaveMark mark_of(const EditorState &state)
{
    return app::autosave_mark_of(state.document(), state.line_ending(), state.history().revision());
}

// 決定 2 の表（読み込み済みのアクティブ）。
void verify_plan_active()
{
    const EditorState clean = fresh();
    expect(planned(clean, {}) == "0k", "an untouched tab without a remnant is kept");
    const EditorState once = typed(clean, core::EditBoundary::coalesce);
    expect(planned(once, {}) == "0s", "an unsaved tab never stored is stored");
    const AutosaveLedger stored{{AutosaveId{0}, mark_of(once)}};
    expect(planned(once, stored) == "0k", "an unsaved tab unchanged since its store is kept");
    const EditorState folded = typed(once, core::EditBoundary::coalesce);
    expect(folded.history().position() == once.history().position() &&
               planned(folded, stored) == "0s",
           "a keystroke folded into the same undo unit is stored again");
    const EditorState undone = once.with_history(once.history().undone());
    const EditorState branched = typed(undone, core::EditBoundary::separate);
    expect(branched.history().position() == once.history().position() &&
               planned(branched, stored) == "0s",
           "another edit after undo at the same place is stored again");
    const EditorState kept = saved(folded);
    expect(planned(kept, stored) == "0d", "a saved tab with a remnant is discarded");
    expect(planned(kept, {}) == "0k", "a saved tab without a remnant is kept");
}

// 脇の束・閉じたタブ・まだ読んでいない文書。
void verify_plan_tabs()
{
    const EditorState two = typed(fresh(), core::EditBoundary::coalesce).with_new_tab();
    expect(two.autosave_ids().size() == 2 && two.autosave_ids().at(1) == AutosaveId{1},
           "a new tab takes the next number");
    expect(planned(two, {}) == "0s 1k", "an unsaved parked tab is stored like the active one");
    const AutosaveLedger closed{{AutosaveId{7}, mark_of(two)}};
    expect(planned(two, closed) == "0s 1k 7d", "a remnant of a closed tab is discarded");
    const EditorState restored = fresh().with_restored({unloaded()});
    expect(planned(restored, {}) == "0k 1k", "a tab not read yet is kept");
    expect(planned(restored, AutosaveLedger{{AutosaveId{1}, mark_of(restored)}}) == "0k 1d",
           "a tab not read yet with a remnant is discarded");
    const EditorState reopened = two.with_closed(1).with_new_tab();
    expect(reopened.autosave_ids().size() == 2 && reopened.autosave_ids().at(1) == AutosaveId{2},
           "the number of a closed tab is never reused");
    const EditorState switched = two.with_switched(0);
    expect(switched.autosave_ids() == two.autosave_ids(), "switching keeps the numbers in place");
}

// 退避を消してよい終わり方は、読み込み済みのタブに未保存が 1 つも無いか、使う人が「いいえ」と
// 答えて捨てたとき（決定 5）。
void verify_clears_autosave()
{
    const app::EndSession forced{app::SessionEnd::window_closed};
    const app::EndSession discarded{.reason = app::SessionEnd::window_closed,
                                    .unsaved_discarded = true};
    expect(app::clears_autosave(fresh(), forced), "an untouched window may clear the autosave");
    const EditorState once = typed(fresh(), core::EditBoundary::coalesce);
    expect(!app::clears_autosave(once, forced), "an unsaved active tab keeps the autosave");
    expect(app::clears_autosave(saved(once), forced), "a saved tab may clear the autosave");
    expect(!app::clears_autosave(once.with_new_tab(), forced),
           "an unsaved parked tab keeps the autosave");
    expect(app::clears_autosave(fresh().with_restored({unloaded()}), forced),
           "a tab not read yet has nothing unsaved");
    expect(app::clears_autosave(once, discarded),
           "an unsaved tab the user chose not to save may clear the autosave");
    expect(app::clears_autosave(once.with_new_tab(), discarded),
           "unsaved parked tabs the user chose not to save may clear the autosave");
}

[[nodiscard]] std::string bytes_of(const app::AutosaveSnapshot &snapshot)
{
    std::string text;
    for (const std::byte byte : snapshot.bytes)
    {
        text += static_cast<char>(byte);
    }
    return text;
}

// 合図で頼み、変わっていなければ頼まない（決定 2・7）。頼まなかった合図は描き直さない（#813）。
void verify_tick_stores_changes()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    expect(!controller.apply(app::AutosaveTick{}).repaint && editing.autosave().touches() == 0,
           "a tick over an untouched tab asks nothing and asks for no repaint");
    applied(controller, app::InsertText{"ab"});
    expect(controller.apply(app::AutosaveTick{}).repaint, "a tick that stores asks for a repaint");
    const auto &stored = editing.autosave().stored();
    expect(stored.size() == 1 && bytes_of(stored.back()) == "ab" &&
               !stored.back().path.has_value() && stored.back().id == AutosaveId{0},
           "a tick stores the unsaved body of the untitled tab");
    expect(stored.back().caret == core::TextPosition{core::LineNumber{1}, core::Column{3}},
           "the stored caret is the line and the 1-based column");
    expect(stored.back().title.text() ==
               core::tab_title_for(std::nullopt, core::SaveState::modified,
                                   nenenib::core::DisplayLanguage::japanese)
                   .text(),
           "the stored title carries the unsaved mark");
    expect(!controller.apply(app::AutosaveTick{}).repaint &&
               editing.autosave().stored().size() == 1,
           "a tick without a change stores nothing and asks for no repaint");
    applied(controller, app::InsertText{"c"});
    applied(controller, app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 2 &&
               bytes_of(editing.autosave().stored().back()) == "abc",
           "a keystroke in the same undo unit is stored on the next tick");
}

// 本文は文字コードによらず UTF-8（BOM なし）で、文字コードは形に記録する（追補 #1688 の決定
// 1・2）・ 保存したら消す・閉じたら消す（決定 2）・閉じる窓で片付ける（決定 5）。
void verify_tick_encodes_and_discards()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    applied(controller, app::InsertText{"ab"});
    applied(controller, app::SaveDocument{sample_path(), core::TextEncoding::utf8_bom});
    applied(controller, app::InsertText{"c"});
    applied(controller, app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 1 &&
               bytes_of(editing.autosave().stored().back()) == "abc" &&
               editing.autosave().stored().back().form.encoding == core::TextEncoding::utf8_bom &&
               editing.autosave().stored().back().path.has_value(),
           "the stored body is the UTF-8 text without the BOM and the form keeps UTF-8 BOM");
    applied(controller, app::SaveDocument{sample_path(), core::TextEncoding::utf8_bom});
    applied(controller, app::AutosaveTick{});
    expect(editing.autosave().discarded() == std::vector<AutosaveId>{AutosaveId{0}},
           "a tab saved after its store is discarded");
    applied(controller, app::NewTab{});
    applied(controller, app::InsertText{"z"});
    applied(controller, app::AutosaveTick{});
    applied(controller, app::CloseTab{1});
    applied(controller, app::AutosaveTick{});
    expect(editing.autosave().discarded().size() == 2 &&
               editing.autosave().discarded().back() == AutosaveId{1},
           "the remnant of a closed tab is discarded on the next tick");
    applied(controller, app::EndSession{app::SessionEnd::window_closed});
    expect(editing.autosave().clears() == 1, "ending the session clears the autosave once");
}

[[nodiscard]] std::string notice(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string("none");
}

// 失敗は成功するまで 1 回だけ知らせる（決定 4）。知らせを下ろすのは退避の成功の結果だけで、
// 結果の無い合図（フォルダの WorkCompleted）では下ろさない。失敗と成功が同じ collect に来たら
// 失敗が勝つ（独立レビュー F3）。
void verify_failure_notified_once()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    applied(controller, app::InsertText{"a"});
    applied(controller, app::AutosaveTick{});
    editing.autosave().fail(AutosaveId{0}, app::AutosaveFailure::unwritable);
    expect(notice(controller.apply_frame(app::WorkCompleted{})) == "自動退避できませんでした",
           "a failed store leaves one notice line");
    applied(controller, app::InsertText{"b"});
    applied(controller, app::AutosaveTick{});
    editing.autosave().fail(AutosaveId{0}, app::AutosaveFailure::unwritable);
    expect(notice(controller.apply_frame(app::WorkCompleted{})) == "none",
           "a second failure before any success is not told again");
    applied(controller, app::InsertText{"c"});
    applied(controller, app::AutosaveTick{});
    expect(notice(controller.apply_frame(app::WorkCompleted{})) == "none",
           "a signal without an autosave outcome tells nothing");
    editing.autosave().fail(AutosaveId{0}, app::AutosaveFailure::unwritable);
    expect(notice(controller.apply_frame(app::WorkCompleted{})) == "none",
           "a signal without an autosave outcome does not lower the notice");
    applied(controller, app::InsertText{"d"});
    applied(controller, app::AutosaveTick{});
    editing.autosave().succeed(AutosaveId{0});
    expect(notice(controller.apply_frame(app::WorkCompleted{})) == "none",
           "a store that succeeded tells nothing");
    applied(controller, app::InsertText{"e"});
    applied(controller, app::AutosaveTick{});
    editing.autosave().fail(AutosaveId{0}, app::AutosaveFailure::location_unavailable);
    expect(notice(controller.apply_frame(app::WorkCompleted{})) == "自動退避できませんでした",
           "a failure after a success is told once again");
    applied(controller, app::InsertText{"f"});
    applied(controller, app::AutosaveTick{});
    editing.autosave().succeed(AutosaveId{0});
    applied(controller, app::WorkCompleted{});
    applied(controller, app::NewTab{});
    applied(controller, app::InsertText{"g"});
    applied(controller, app::AutosaveTick{});
    editing.autosave().fail(AutosaveId{1}, app::AutosaveFailure::unwritable);
    editing.autosave().succeed(AutosaveId{0});
    expect(notice(controller.apply_frame(app::WorkCompleted{})) == "自動退避できませんでした",
           "a failure and a success in one collect still tell the failure");
    applied(controller, app::InsertText{"h"});
    applied(controller, app::AutosaveTick{});
    editing.autosave().fail(AutosaveId{1}, app::AutosaveFailure::unwritable);
    expect(notice(controller.apply_frame(app::WorkCompleted{})) == "none",
           "the success of another tab beside the failure does not lower the notice");
}

// 本文が core::maximum_decoded_document_bytes を超えたら書かず、文書ごとに 1 回だけ知らせる（ADR
// 0159 の決定 7・L-4）。ちょうどは書く。前の退避は消さない。
void verify_tick_skips_oversized()
{
    constexpr std::size_t limit = core::maximum_decoded_document_bytes;
    std::string body;
    body.reserve(limit);
    while (body.size() + 8U <= limit)
    {
        body.append("aaaaaaa\n");
    }
    body.resize(limit - 1U, 'a');
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    editing.files().hold(std::move(body));
    applied(controller, app::OpenDocument{sample_path()});
    applied(controller, app::InsertText{"x"});
    applied(controller, app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 1 &&
               editing.autosave().stored().back().bytes.size() == limit,
           "a body of exactly 64 MiB is stored");
    applied(controller, app::InsertText{"y"});
    const auto told = controller.apply_frame(app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 1 && editing.autosave().discarded().empty() &&
               notice(told) == "64 MiB を超える文書は自動退避しません",
           "a body past 64 MiB is not stored, the earlier store is kept, and it is told");
    applied(controller, app::InsertText{"z"});
    const auto again = controller.apply_frame(app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 1 && notice(again) == "none",
           "the same document is told only once");
    applied(controller, app::NewTab{});
    applied(controller, app::InsertText{"small"});
    applied(controller, app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 2 &&
               bytes_of(editing.autosave().stored().back()) == "small",
           "another document below the limit is still stored");
}

// 失敗した id は帳面から外れ、本文が変わらなくても次の合図で書き直す（決定 4）。成功の後の合図は
// 変わらなければ書かない。
void verify_failed_store_retried()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    applied(controller, app::InsertText{"a"});
    applied(controller, app::AutosaveTick{});
    editing.autosave().fail(AutosaveId{0}, app::AutosaveFailure::unwritable);
    applied(controller, app::WorkCompleted{});
    applied(controller, app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 2 &&
               editing.autosave().stored().back().id == AutosaveId{0} &&
               bytes_of(editing.autosave().stored().back()) == "a",
           "a failed store is stored again on the next tick without a change");
    editing.autosave().succeed(AutosaveId{0});
    applied(controller, app::WorkCompleted{});
    applied(controller, app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 2,
           "after the store succeeded a tick without a change stores nothing");
}
// 合図は使う人の操作ではないので、上下に動くときに狙う横位置を捨てない（決定 1）。30 秒ごとに
// 必ず来るので、短い行をまたいでいる最中に届いても長い行で元の位置へ戻る。Vim の欲しい列も同じ。
void verify_tick_keeps_wanted_column()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::InsertText{"abcdef\nx\nabcdef"});
    applied(controller, app::VisibleLines{10, core::TextViewGeometry{400, 20, 96}});
    applied(controller, app::PlaceCaret{core::TextPosition{core::LineNumber{1}, core::Column{5}},
                                        core::SelectionAnchoring::collapse});
    const auto down =
        app::MoveCaret{core::CaretMotion::next_line, core::SelectionAnchoring::collapse};
    applied(controller, down);
    applied(controller, app::AutosaveTick{});
    expect(controller.apply_frame(down).caret.position ==
               core::TextPosition{core::LineNumber{3}, core::Column{5}},
           "a tick between two downward moves keeps the wanted x");
    Editing vim;
    open_vim_document(vim, "abcdef\nx\nabcdef");
    vim_replay(vim.controller(), "4lj");
    applied(vim.controller(), app::AutosaveTick{});
    vim_replay(vim.controller(), "j");
    expect(caret_at(vim.controller().frame(), 3, 5),
           "a tick between two j keeps the Vim wanted column");
}
// 前回のプロセスが残した退避の 1 本。location は替え玉が本文を引く鍵。
[[nodiscard]] app::AutosaveRemnant remnant(std::string location, std::optional<core::FilePath> path)
{
    auto title = core::tab_title_for(path, core::SaveState::modified,
                                     nenenib::core::DisplayLanguage::japanese);
    return app::AutosaveRemnant{std::move(location), AutosaveId{0}, std::move(path),
                                std::move(title),
                                core::TextPosition{core::LineNumber{1}, core::Column{1}}};
}

// 起動の問いに「はい」: 残骸を開くのと同じ復号で読み、帯の末尾に未保存のタブとして足し、最初に
// 戻したタブをアクティブにする。残骸は 1 回だけ聞き、戻したら全部 forget する（決定 6）。
void verify_restore_remnants()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    editing.autosave().remain(remnant("1f/0", sample_path()), "alpha\nbeta");
    editing.autosave().remain(remnant("1f/1", std::nullopt),
                              std::string(core::byte_order_mark()) + "gamma");
    expect(controller.autosave_remnants().size() == 2 && editing.autosave().remnant_reads() == 1,
           "the start asks the remnants once and keeps the two");
    const auto restored = controller.apply_frame(app::RestoreAutosave{});
    expect(restored.tabs.size() == 3 && restored.active_tab == 1,
           "two remnants become two tabs at the end and the first of them is active");
    expect(restored.document.path == std::optional{sample_path()} &&
               restored.document.save_state == core::SaveState::modified &&
               vim_body(restored) == "alpha\nbeta",
           "the first restored tab has its path, its body and the unsaved mark");
    expect(restored.tabs.size() == 3 &&
               restored.tabs.at(2).save_state == core::SaveState::modified &&
               !restored.tabs.at(2).path.has_value() &&
               restored.tabs.at(2).encoding == core::TextEncoding::utf8_bom,
           "the untitled remnant is decoded the way opening decodes and stays unsaved");
    expect(editing.autosave().remnant_reads() == 1 && editing.autosave().body_reads() == 2 &&
               editing.autosave().forgotten() == std::vector<std::string>{"1f/0", "1f/1"},
           "restoring reads each body once, forgets every remnant and never asks the list again");
}

// 戻したタブは本文だけを持つ未保存のタブで、次の合図がこのプロセスの退避として書く（決定 2・6）。
void verify_restored_tabs_autosave()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    editing.autosave().remain(remnant("1f/0", sample_path()), "alpha");
    editing.autosave().remain(remnant("1f/1", std::nullopt),
                              std::string(core::byte_order_mark()) + "gamma");
    static_cast<void>(controller.autosave_remnants());
    applied(controller, app::RestoreAutosave{});
    const auto third = controller.apply_frame(app::SwitchTab{2});
    expect(vim_body(third) == "gamma", "the untitled remnant keeps its body without the mark");
    expect(editing.autosave().stored().size() == 2,
           "restoring stores the two restored tabs under this process at once");
    applied(controller, app::AutosaveTick{});
    expect(editing.autosave().stored().size() == 2,
           "the next tick has nothing new to store for the restored tabs");
}

// 戻したタブのキャレットは一覧に書いた行と桁（決定 6）。本文の範囲の外の行はセッションの復元と
// 同じく最後の行へ寄せる（改行で終わる本文では最後の行の 1 桁が本文の末尾）。
[[nodiscard]] core::TextPosition restored_caret(core::TextPosition caret, std::string body)
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    auto placed = remnant("4c/0", sample_path());
    placed.caret = caret;
    editing.autosave().remain(std::move(placed), std::move(body));
    static_cast<void>(controller.autosave_remnants());
    return controller.apply_frame(app::RestoreAutosave{}).caret.position;
}

void verify_restore_caret()
{
    expect(restored_caret(core::TextPosition{core::LineNumber{3}, core::Column{5}},
                          "one\ntwo\nthree four\n") ==
               core::TextPosition{core::LineNumber{3}, core::Column{5}},
           "the restored tab puts the caret where the list wrote it");
    expect(restored_caret(core::TextPosition{core::LineNumber{99}, core::Column{1}},
                          "alpha\nbeta\n") ==
               core::TextPosition{core::LineNumber{3}, core::Column{1}},
           "a caret past the body is brought to the end of the body");
}

// 自動退避から戻した文書のジャンプの列は戻したキャレットの 1 項で始まり、`G<C-o>` はそこへ戻り、
// 次の `<C-o>` は動かない（ADR 0152 の追補 #1124）。
void verify_restore_opened_jump()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    auto placed = remnant("4d/0", sample_path());
    placed.caret = core::TextPosition{core::LineNumber{3}, core::Column{2}};
    editing.autosave().remain(std::move(placed), "l1\nl2\nl3 x\nl4\nl5");
    static_cast<void>(controller.autosave_remnants());
    applied(controller, app::RestoreAutosave{});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    // 列は戻したキャレットの 1 項だけ（viminfo の `'"` で戻した Vim 9.1 の実測・#1124）。
    const core::TextPosition restored{core::LineNumber{3}, core::Column{2}};
    vim_normal(controller, "G<C-o>");
    expect(controller.frame().caret.position == restored,
           "<C-o> goes back to the restored caret of the restored tab");
    vim_normal(controller, "<C-o>");
    expect(controller.frame().caret.position == restored,
           "the restored caret is the first jump entry");
}

// 読めない残骸は 1 行の知らせで飛ばし、forget する（決定 6）。
void verify_restore_unreadable()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    editing.autosave().remain(remnant("2a/0", sample_path()), std::nullopt);
    static_cast<void>(controller.autosave_remnants());
    const auto restored = controller.apply_frame(app::RestoreAutosave{});
    expect(restored.tabs.size() == 1 && notice(restored) == "戻せませんでした: note.txt",
           "an unreadable remnant adds no tab and leaves one notice line");
    expect(editing.autosave().forgotten() == std::vector<std::string>{"2a/0"},
           "the unreadable remnant is forgotten too");
}

// 起動の問いに「いいえ」: 残骸を読まずに全部 forget し、タブは増えない（決定 6）。
void verify_discard_remnants()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    editing.autosave().remain(remnant("3b/0", sample_path()), "alpha");
    editing.autosave().remain(remnant("3b/1", std::nullopt), "beta");
    static_cast<void>(controller.autosave_remnants());
    const auto discarded = controller.apply_frame(app::DiscardAutosave{});
    expect(discarded.tabs.size() == 1 && editing.autosave().body_reads() == 0 &&
               editing.autosave().forgotten() == std::vector<std::string>{"3b/0", "3b/1"},
           "discarding forgets every remnant without reading and adds no tab");
    applied(controller, app::RestoreAutosave{});
    expect(editing.autosave().forgotten().size() == 2 && editing.autosave().remnant_reads() == 1,
           "an answer after the first one has nothing left to forget");
}
// 確かめずに未保存のタブが残る終わり方（OS の終了の強行など）では退避を消さず、残骸として次の
// 起動で問う。未保存が残らないか、使う人が「いいえ」と答えて捨てたなら 1 回消す（決定 5）。
void verify_end_session_keeps_unsaved()
{
    Editing forced;
    applied(forced.controller(), app::VisibleLines{10});
    applied(forced.controller(), app::InsertText{"ab"});
    applied(forced.controller(), app::AutosaveTick{});
    applied(forced.controller(), app::EndSession{app::SessionEnd::window_closed});
    expect(forced.autosave().clears() == 0,
           "an ending that leaves an unsaved tab (the OS session end) keeps the autosave");
    Editing last;
    applied(last.controller(), app::VisibleLines{10});
    applied(last.controller(), app::InsertText{"ab"});
    applied(last.controller(), app::EndSession{app::SessionEnd::last_tab_closed});
    expect(last.autosave().clears() == 0,
           "closing the last tab while it is unsaved keeps the autosave");
    Editing parked;
    applied(parked.controller(), app::VisibleLines{10});
    applied(parked.controller(), app::InsertText{"ab"});
    applied(parked.controller(), app::NewTab{});
    applied(parked.controller(), app::EndSession{app::SessionEnd::window_closed});
    expect(parked.autosave().clears() == 0, "an unsaved parked tab keeps the autosave too");
    Editing clean;
    applied(clean.controller(), app::VisibleLines{10});
    applied(clean.controller(), app::EndSession{app::SessionEnd::window_closed});
    expect(clean.autosave().clears() == 1,
           "an ending without any unsaved tab clears the autosave once");
    Editing declined;
    applied(declined.controller(), app::VisibleLines{10});
    applied(declined.controller(), app::InsertText{"ab"});
    applied(declined.controller(), app::AutosaveTick{});
    applied(declined.controller(),
            app::EndSession{.reason = app::SessionEnd::window_closed, .unsaved_discarded = true});
    expect(declined.autosave().clears() == 1,
           "closing the window after answering no clears the autosave once");
    Editing declined_last;
    applied(declined_last.controller(), app::VisibleLines{10});
    applied(declined_last.controller(), app::InsertText{"ab"});
    applied(declined_last.controller(),
            app::EndSession{.reason = app::SessionEnd::last_tab_closed, .unsaved_discarded = true});
    expect(declined_last.autosave().clears() == 1,
           "closing the last tab after answering no clears the autosave once");
}

// 強行の終わり（ADR 0137 の決定 9）を 1 つ走らせ、flush の瞬間の一覧の書きの回数を返す
// （flush が無ければ書きの後の回数のまま）。
[[nodiscard]] std::size_t session_writes_at_flush(Editing &editing, const app::EndSession &intent)
{
    std::size_t at_flush = 0;
    editing.autosave().when_flushed([&] { at_flush = editing.session().writes(); });
    applied(editing.controller(), intent);
    return at_flush;
}

// 確かめずに未保存が残る終わり方は、一覧より先に変わったタブだけを頼み、flush で待ってから一覧を
// 書く。消さない。未保存が残らないか「いいえ」で捨てた終わり方は clear だけで flush しない（決定
// 9・5）。
void verify_end_session_flushes_unsaved()
{
    Editing forced;
    applied(forced.controller(), app::VisibleLines{10});
    applied(forced.controller(), app::InsertText{"ab"});
    applied(forced.controller(), app::AutosaveTick{});
    applied(forced.controller(), app::InsertText{"c"});
    const std::size_t before = forced.session().writes();
    const std::size_t at_flush =
        session_writes_at_flush(forced, app::EndSession{app::SessionEnd::window_closed});
    expect(forced.autosave().calls() == std::vector<std::string>{"store 0", "store 0", "flush"} &&
               bytes_of(forced.autosave().stored().back()) == "abc",
           "a forced ending stores the changed tab once more and then flushes");
    expect(at_flush == before && forced.session().writes() == before + 1,
           "the forced ending flushes before it writes the session list");
    expect(forced.autosave().clears() == 0, "the forced ending keeps the autosave");

    Editing unchanged;
    applied(unchanged.controller(), app::VisibleLines{10});
    applied(unchanged.controller(), app::InsertText{"ab"});
    applied(unchanged.controller(), app::AutosaveTick{});
    static_cast<void>(
        session_writes_at_flush(unchanged, app::EndSession{app::SessionEnd::window_closed}));
    expect(unchanged.autosave().calls() == std::vector<std::string>{"store 0", "flush"},
           "a tab unchanged since its store is not stored again before the flush");

    Editing lost;
    applied(lost.controller(), app::VisibleLines{10});
    applied(lost.controller(), app::InsertText{"ab"});
    const std::size_t lost_before = lost.session().writes();
    const std::size_t lost_at_flush =
        session_writes_at_flush(lost, app::EndSession{app::SessionEnd::rendering_lost});
    expect(lost.autosave().calls() == std::vector<std::string>{"store 0", "flush"} &&
               lost_at_flush == lost_before && lost.autosave().clears() == 0,
           "losing the rendering with an unsaved tab stores, flushes and then writes the list");

    Editing clean;
    applied(clean.controller(), app::VisibleLines{10});
    applied(clean.controller(), app::EndSession{app::SessionEnd::window_closed});
    expect(clean.autosave().flushes() == 0 && clean.autosave().stored().empty() &&
               clean.autosave().clears() == 1,
           "an ending without any unsaved tab only clears");

    Editing declined;
    applied(declined.controller(), app::VisibleLines{10});
    applied(declined.controller(), app::InsertText{"ab"});
    applied(declined.controller(),
            app::EndSession{.reason = app::SessionEnd::rendering_lost, .unsaved_discarded = true});
    expect(declined.autosave().flushes() == 0 && declined.autosave().stored().empty() &&
               declined.autosave().clears() == 1,
           "an ending after answering no only clears without storing or flushing");
}

// 戻したタブは次の合図を待たずにこのプロセスの退避として頼み、その後に残骸を forget する
// （決定 6・F2）。
void verify_restore_stores_before_forget()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    editing.autosave().remain(remnant("5e/0", sample_path()), "alpha");
    editing.autosave().remain(remnant("5e/1", std::nullopt), "beta");
    editing.autosave().remain(remnant("5e/2", std::nullopt), std::nullopt);
    static_cast<void>(controller.autosave_remnants());
    applied(controller, app::RestoreAutosave{});
    expect(editing.autosave().calls() == std::vector<std::string>{"store 1", "store 2",
                                                                  "forget 5e/0", "forget 5e/1",
                                                                  "forget 5e/2"},
           "restoring stores the restored tabs before it forgets any remnant");
}

// V-1692 の M1: 同じフォルダの版 1 の残骸 2 本（形なし）。
// 「はい」は判別で戻し、戻したタブを形つきでこのプロセスに退避し直してから 2 本とも forget する
// （自分の一覧に形なしの行は混ざらない）。「いいえ」は読まずに 2 本とも forget する。
// forget の後に版 1 の一覧が縮むことは adapters の (k)。
void verify_version_1_remnants_answered()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    editing.autosave().remain(remnant("7a/0", sample_path()), "alpha\r\nbeta\r\n");
    editing.autosave().remain(remnant("7a/1", std::nullopt),
                              std::string(core::byte_order_mark()) + "gamma");
    static_cast<void>(controller.autosave_remnants());
    applied(controller, app::RestoreAutosave{});
    const auto &stored = editing.autosave().stored();
    expect(stored.size() == 2 && stored.at(0).form.encoding == core::TextEncoding::utf8 &&
               stored.at(0).form.body == core::LineEnding::crlf &&
               stored.at(1).form.encoding == core::TextEncoding::utf8_bom,
           "restored version 1 remnants are stored again with the detected form");
    expect(editing.autosave().forgotten() == std::vector<std::string>{"7a/0", "7a/1"},
           "yes forgets both version 1 remnants of the folder");
    Editing declined;
    applied(declined.controller(), app::VisibleLines{10});
    declined.autosave().remain(remnant("7b/0", sample_path()), "alpha");
    declined.autosave().remain(remnant("7b/1", std::nullopt), "beta");
    static_cast<void>(declined.controller().autosave_remnants());
    applied(declined.controller(), app::DiscardAutosave{});
    expect(declined.autosave().body_reads() == 0 && declined.autosave().stored().empty() &&
               declined.autosave().forgotten() == std::vector<std::string>{"7b/0", "7b/1"},
           "no forgets both version 1 remnants of the folder without reading them");
}

// --- #1688: 退避の本文は UTF-8、文書の形は一覧に記録し、復元は検出しない（ADR 0137 の追補）。 ---

// 退避の写しを、次の起動の残骸として戻す。一覧は形をそのまま運ぶ（adapters の codec の試験 (k)）。
[[nodiscard]] app::EditorFrame restored_from(Editing &restore,
                                             const app::AutosaveSnapshot &snapshot)
{
    applied(restore.controller(), app::VisibleLines{10});
    restore.autosave().remain(app::AutosaveRemnant{"6f/0", snapshot.id, snapshot.path,
                                                   snapshot.title, snapshot.caret, snapshot.form},
                              bytes_of(snapshot));
    static_cast<void>(restore.controller().autosave_remnants());
    return restore.controller().apply_frame(app::RestoreAutosave{});
}

// 戻したタブが、退避した時点の本文・文字コード・保存の改行の形（ステータスバーの欄）・本文の改行の
// 形と同じで、未保存か。
[[nodiscard]] bool restored_same(Editing &before, Editing &after, const app::EditorFrame &restored)
{
    const app::EditorFrame was = before.controller().frame();
    return after.controller().text().text() == before.controller().text().text() &&
           restored.document.encoding == was.document.encoding &&
           after.controller().text().line_ending() == before.controller().text().line_ending() &&
           restored.status_items.at(2).text() == was.status_items.at(2).text() &&
           restored.document.save_state == core::SaveState::modified;
}

// 合図で退避した最後の写し（無ければ値なし）。
[[nodiscard]] std::optional<app::AutosaveSnapshot> ticked(Editing &editing)
{
    applied(editing.controller(), app::AutosaveTick{});
    const auto &stored = editing.autosave().stored();
    if (stored.empty())
    {
        return std::nullopt;
    }
    return stored.back();
}

// F2: Shift_JIS の「日本ﾃｽ」（93 FA 96 7B C3 BD）から「日本」を消すと、CP932 の本文 C3 BD は正しい
// UTF-8（ý）でもある。退避は本文の UTF-8 と Shift_JIS の形を書き、復元は検出せずに戻す。
void verify_sjis_restored_without_detection()
{
    Editing editing;
    editing.code_pages().decode_to(std::string("日本ﾃｽ"));
    open_vim_document(editing, "\x93\xFA\x96\x7B\xC3\xBD");
    vim_normal(editing.controller(), "2x");
    editing.code_pages().encode_to(std::string("\xC3\xBD"));
    const auto stored = ticked(editing);
    expect(stored.has_value() && bytes_of(stored.value()) == "ﾃｽ" &&
               stored.value().form.encoding == core::TextEncoding::shift_jis,
           "a Shift_JIS document is stored as its UTF-8 text with its encoding (F2)");
    if (!stored.has_value())
    {
        return;
    }
    Editing restore;
    const auto restored = restored_from(restore, stored.value());
    expect(restored_same(editing, restore, restored) &&
               restore.controller().text().text() == "ﾃｽ" &&
               restored.document.encoding == core::TextEncoding::shift_jis,
           "the restored Shift_JIS tab keeps its text and its encoding without detection (F2)");
}

// F3: ASCII だけになった Shift_JIS の文書も Shift_JIS のまま戻る（後で打った日本語を UTF-8 で
// 保存しない）。
void verify_sjis_ascii_keeps_encoding()
{
    Editing editing;
    editing.code_pages().decode_to(std::string("日本ab"));
    open_vim_document(editing, "\x93\xFA\x96\x7B"
                               "ab");
    vim_normal(editing.controller(), "2x");
    const auto stored = ticked(editing);
    if (!stored.has_value())
    {
        expect(false, "the ASCII-only Shift_JIS document is stored (F3)");
        return;
    }
    Editing restore;
    const auto restored = restored_from(restore, stored.value());
    expect(restored_same(editing, restore, restored) &&
               restored.document.encoding == core::TextEncoding::shift_jis,
           "an ASCII-only Shift_JIS document comes back as Shift_JIS (F3)");
}

// F4: CP932 で表せない字のある Shift_JIS
// の文書も退避され、字も文字コードも戻る。最後の砦（#1625）も 同じ 1 本を通るので書ける。
void verify_sjis_unencodable_stored()
{
    const auto opened = [](Editing &editing)
    {
        editing.code_pages().decode_to(std::string("日本"));
        editing.files().hold(std::string("\x93\xFA\x96\x7B"));
        applied(editing.controller(), app::VisibleLines{10});
        applied(editing.controller(), app::OpenDocument{sample_path()});
        applied(editing.controller(), app::InsertText{"\xF0\x9F\x98\x80"});
        editing.code_pages().encode_to(std::unexpected(app::CodePageFailure::unencodable));
    };
    Editing editing;
    opened(editing);
    const auto stored = ticked(editing);
    expect(stored.has_value() && bytes_of(stored.value()) == "\xF0\x9F\x98\x80日本",
           "a Shift_JIS document with a character CP932 cannot hold is stored (F4)");
    if (stored.has_value())
    {
        Editing restore;
        const auto restored = restored_from(restore, stored.value());
        expect(restored_same(editing, restore, restored) &&
                   restored.document.encoding == core::TextEncoding::shift_jis,
               "the restored tab keeps the character and Shift_JIS (F4)");
    }
    Editing defect;
    opened(defect);
    expect(defect.controller().back_up_before_defect() && defect.autosave().stored().size() == 1 &&
               defect.autosave().stored().back().form.encoding == core::TextEncoding::shift_jis,
           "the last resort stores the same document through the same path (F4・#1625)");
}

// F8: LF の文書を改行なしまで削っても LF のまま戻る（改行の無い本文の判別は CRLF）。
void verify_lf_without_newline_keeps_lf()
{
    Editing editing;
    open_vim_document(editing, "ab\ncd");
    vim_normal(editing.controller(), "dd");
    const auto stored = ticked(editing);
    if (!stored.has_value())
    {
        expect(false, "the emptied LF document is stored (F8)");
        return;
    }
    Editing restore;
    const auto restored = restored_from(restore, stored.value());
    expect(restored_same(editing, restore, restored) &&
               restore.controller().text().line_ending() == core::LineEnding::lf,
           "an LF document edited down to no newline comes back as LF (F8)");
}

// 選んだ保存の形（文字コードと改行の形）は本文の改行の形と別に戻る。UTF-8 BOM・UTF-16
// の文書も本文は UTF-8 で書く。
void verify_chosen_form_restored()
{
    Editing editing;
    open_vim_document(editing, "a\nb\n");
    vim_normal(editing.controller(), "x");
    applied(editing.controller(), app::SelectDocumentFormat{core::LineEnding::crlf});
    applied(editing.controller(), app::SelectDocumentFormat{core::TextEncoding::utf16_be});
    const auto stored = ticked(editing);
    expect(
        stored.has_value() && bytes_of(stored.value()) == "\nb\n" &&
            stored.value().form.save == std::optional{core::LineEnding::crlf} &&
            stored.value().form.body == core::LineEnding::lf,
        "the chosen save form is recorded beside the body line ending, the body is not converted");
    if (!stored.has_value())
    {
        return;
    }
    Editing restore;
    const auto restored = restored_from(restore, stored.value());
    expect(restored_same(editing, restore, restored) &&
               restored.document.encoding == core::TextEncoding::utf16_be,
           "the chosen encoding and save line ending come back with the LF body");
    Editing bom;
    open_vim_document(bom, std::string(core::byte_order_mark()) + "a\r\nb");
    vim_normal(bom.controller(), "x");
    const auto marked = ticked(bom);
    if (!marked.has_value())
    {
        expect(false, "the UTF-8 BOM document is stored");
        return;
    }
    Editing back;
    const auto restored_bom = restored_from(back, marked.value());
    expect(bytes_of(marked.value()) == "\r\nb" && restored_same(bom, back, restored_bom) &&
               restored_bom.document.encoding == core::TextEncoding::utf8_bom,
           "a UTF-8 BOM CRLF document is stored without the BOM and comes back with both");
}

// 頼んだ退避の数を、合図の後に数える。
[[nodiscard]] std::size_t stores_after_tick(Editing &editing)
{
    applied(editing.controller(), app::AutosaveTick{});
    return editing.autosave().stored().size();
}

// 形だけを選び直した文書は次の合図で 1 回だけ書き直す（追補 #1704）。本文に触れない移動と、合図の
// 間に元の形へ戻した選び直しでは書き直さない。脇のタブも同じ印で比べる。
void verify_chosen_form_stored_again()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    applied(controller, app::InsertText{"ab"});
    expect(stores_after_tick(editing) == 1, "the unsaved body is stored once");
    const core::LineEnding body = controller.text().line_ending();
    const core::LineEnding other =
        body == core::LineEnding::lf ? core::LineEnding::crlf : core::LineEnding::lf;
    applied(controller, app::SelectDocumentFormat{core::TextEncoding::shift_jis});
    expect(stores_after_tick(editing) == 2 &&
               editing.autosave().stored().back().form.encoding == core::TextEncoding::shift_jis &&
               bytes_of(editing.autosave().stored().back()) == "ab",
           "a chosen encoding alone is stored again with the new form");
    applied(controller, app::SelectDocumentFormat{other});
    expect(stores_after_tick(editing) == 3 &&
               editing.autosave().stored().back().form.save == std::optional{other},
           "a chosen line ending alone is stored again with the new form");
    applied(controller, app::MoveCaret{core::CaretMotion::previous_character,
                                       core::SelectionAnchoring::collapse});
    expect(stores_after_tick(editing) == 3, "a tick with the same form stores nothing");
    applied(controller, app::SelectDocumentFormat{body});
    applied(controller, app::SelectDocumentFormat{other});
    expect(stores_after_tick(editing) == 3, "a form chosen back before the tick stores nothing");
    applied(controller, app::SelectDocumentFormat{core::TextEncoding::utf8});
    applied(controller, app::NewTab{});
    expect(stores_after_tick(editing) == 4 &&
               editing.autosave().stored().back().id == AutosaveId{0},
           "a parked tab whose form changed is stored again");
    expect(stores_after_tick(editing) == 4, "a parked tab with the same form stores nothing");
}

// 形のある退避の本文が UTF-8 として読めなければ、壊れた退避として知らせて飛ばす（決定 2）。
void verify_formed_remnant_not_utf8()
{
    Editing editing;
    applied(editing.controller(), app::VisibleLines{10});
    auto broken = remnant("7a/0", sample_path());
    broken.form =
        app::AutosaveForm{core::TextEncoding::shift_jis, std::nullopt, core::LineEnding::crlf};
    editing.autosave().remain(std::move(broken), std::string("\x93\xFA"));
    static_cast<void>(editing.controller().autosave_remnants());
    const auto restored = editing.controller().apply_frame(app::RestoreAutosave{});
    expect(restored.tabs.size() == 1 && notice(restored) == "戻せませんでした: note.txt" &&
               editing.autosave().forgotten() == std::vector<std::string>{"7a/0"},
           "a formed remnant whose body is not UTF-8 is told as unrestored and forgotten");
}
} // namespace

void verify_autosave_contracts()
{
    verify_plan_active();
    verify_plan_tabs();
    verify_clears_autosave();
    verify_tick_stores_changes();
    verify_tick_encodes_and_discards();
    verify_failure_notified_once();
    verify_failed_store_retried();
    verify_tick_skips_oversized();
    verify_tick_keeps_wanted_column();
    verify_restore_remnants();
    verify_restored_tabs_autosave();
    verify_restore_caret();
    verify_restore_opened_jump();
    verify_restore_unreadable();
    verify_discard_remnants();
    verify_end_session_keeps_unsaved();
    verify_end_session_flushes_unsaved();
    verify_restore_stores_before_forget();
    verify_version_1_remnants_answered();
    verify_sjis_restored_without_detection();
    verify_sjis_ascii_keeps_encoding();
    verify_sjis_unencodable_stored();
    verify_lf_without_newline_keeps_lf();
    verify_chosen_form_restored();
    verify_chosen_form_stored_again();
    verify_formed_remnant_not_utf8();
}

void verify_autosave_scope()
{
    verify_autosave_contracts();
}
} // namespace nenenib::tests
