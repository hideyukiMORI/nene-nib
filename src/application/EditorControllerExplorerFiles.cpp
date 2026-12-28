// エクスプローラーのファイル操作（#1014・ADR 0204）。新しいファイル・新しいフォルダ・名前の変更・
// ごみ箱へ。入口は面の鍵（ExplorerKey の a A r F2 d Delete と Enter）・F1 の一覧と木のメニューの
// RunExplorerAction で、どれも begin_explorer_action の 1 本へ来る。名前は今の入力行（SearchLine
// の 3 値）、ごみ箱へ送る前の確かめは y / n の問い（TrashQuestion）。OS に触れるのは FileEntryPort
// だけで、作る・名前の変更は同期、ごみ箱は裏で走り WorkCompleted の後に collect_trashes が引く。
#include "EditorController.hpp"

#include "AutosaveId.hpp"
#include "ContextMenu.hpp"
#include "ContextMenuKind.hpp"
#include "ContextMenuMode.hpp"
#include "ContextMenuOpen.hpp"
#include "Document.hpp"
#include "DocumentView.hpp"
#include "EditorControllerDetail.hpp"
#include "EditorOperation.hpp"
#include "EntryName.hpp"
#include "EntryNameProblem.hpp"
#include "ExplorerAction.hpp"
#include "ExplorerKeyKind.hpp"
#include "ExplorerState.hpp"
#include "FileEntryFailure.hpp"
#include "FileFolder.hpp"
#include "FilePath.hpp"
#include "InputLinePrompt.hpp"
#include "OpenExplorerMenu.hpp"
#include "OpenedAs.hpp"
#include "SearchLine.hpp"
#include "TrashOutcome.hpp"
#include "TrashQuestion.hpp"
#include "TrashRequest.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "UnsavedTab.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
namespace
{
// 失敗の理由 → 1 行の文（{0} は名前・差し込むかは下の entry_failure_named）。cancelled は
// 知らせない（値なし）。
[[nodiscard]] std::optional<core::UiMessage>
entry_failure_message(FileEntryFailure failure) noexcept
{
    switch (failure)
    {
    case FileEntryFailure::already_exists:
        return core::UiMessage::entry_already_exists;
    case FileEntryFailure::access_denied:
        return core::UiMessage::entry_access_denied;
    case FileEntryFailure::not_found:
        return core::UiMessage::entry_not_found;
    case FileEntryFailure::invalid_name:
        return core::UiMessage::entry_invalid_name;
    case FileEntryFailure::in_use:
        return core::UiMessage::entry_in_use;
    case FileEntryFailure::not_recyclable:
        return core::UiMessage::entry_not_recyclable;
    case FileEntryFailure::recycled_permanently:
        return core::UiMessage::entry_recycled_permanently;
    case FileEntryFailure::failed:
        return core::UiMessage::entry_failed;
    case FileEntryFailure::cancelled:
        return std::nullopt;
    }
    std::unreachable();
}

// 失敗の理由 → 上の文に名前を差し込むか（文に {0} が在るか・#2281）。invalid_name の文は名前を
// 持たない（3 言語とも）。文字列を実行時に探さず、ここの 1 か所で決める。
[[nodiscard]] bool entry_failure_named(FileEntryFailure failure) noexcept
{
    switch (failure)
    {
    case FileEntryFailure::already_exists:
    case FileEntryFailure::access_denied:
    case FileEntryFailure::not_found:
    case FileEntryFailure::in_use:
    case FileEntryFailure::not_recyclable:
    case FileEntryFailure::recycled_permanently:
    case FileEntryFailure::failed:
        return true;
    case FileEntryFailure::invalid_name:
    case FileEntryFailure::cancelled:
        return false;
    }
    std::unreachable();
}

// 名前の検査の理由 → 1 行の文（reserved だけ {0} に名前）。
[[nodiscard]] core::UiMessage name_problem_message(core::EntryNameProblem problem) noexcept
{
    switch (problem)
    {
    case core::EntryNameProblem::empty:
    case core::EntryNameProblem::invalid_text:
    case core::EntryNameProblem::dot_name:
        return core::UiMessage::entry_invalid_name;
    case core::EntryNameProblem::forbidden_character:
        return core::UiMessage::entry_name_forbidden;
    case core::EntryNameProblem::trailing_dot_or_space:
        return core::UiMessage::entry_name_trailing;
    case core::EntryNameProblem::reserved:
        return core::UiMessage::entry_name_reserved;
    case core::EntryNameProblem::too_long:
        return core::UiMessage::entry_name_too_long;
    }
    std::unreachable();
}

// 経路の最後の名前（根なら経路の全体）。
[[nodiscard]] std::string entry_name_of(const core::FilePath &path)
{
    const std::string_view name = path.file_name();
    return std::string(name.empty() ? path.text() : name);
}

// 名前の変更の失敗の文が言う名前（#2260）。在るのは打った名前の方で、ほかの失敗（権限・見つから
// ない・使用中）は変える前の項目のこと。
[[nodiscard]] std::string rename_failure_subject(FileEntryFailure failure,
                                                 const core::FilePath &path,
                                                 const std::string &typed)
{
    return failure == FileEntryFailure::already_exists ? typed : entry_name_of(path);
}

// ごみ箱へ送った後の 1 行の文（閉じた数・残した数で 4 つ）。
[[nodiscard]] core::UiMessage trashed_message(std::size_t closed, std::size_t kept) noexcept
{
    if (closed > 0 && kept > 0)
    {
        return core::UiMessage::explorer_trashed_closed_kept;
    }
    if (closed > 0)
    {
        return core::UiMessage::explorer_trashed_closed;
    }
    return kept > 0 ? core::UiMessage::explorer_trashed_kept : core::UiMessage::explorer_trashed;
}
} // namespace

void EditorController::accept(const RunExplorerAction &intent)
{
    begin_explorer_action(intent.action);
}

// 入口の 1 本（決定 4）。開く・名前の変更・ごみ箱へは選んだ行が要る（面が出ていて、ファイルか
// フォルダの行）。新しいファイル・フォルダは作る場所を explorer_new_place が決める。
void EditorController::begin_explorer_action(ExplorerAction action)
{
    switch (action)
    {
    case ExplorerAction::open:
        if (!explorer_entry_path().has_value())
        {
            state_ = state_.with_command_message(ui_notice(core::UiMessage::explorer_choose_row));
            return;
        }
        enter_explorer_row(state_.explorer().selected);
        return;
    case ExplorerAction::new_file:
    case ExplorerAction::new_folder:
        open_explorer_naming(action);
        return;
    case ExplorerAction::rename:
    case ExplorerAction::trash:
        open_explorer_entry_line(action);
        return;
    }
}

// 選んだ行の経路（面が出ていて、「…」でない行を選んでいるとき）。
std::optional<core::FilePath> EditorController::explorer_entry_path() const
{
    if (!state_.settings().explorer)
    {
        return std::nullopt;
    }
    const auto &tree = state_.explorer().tree;
    return detail::explorer_path_at(tree, tree.visible_rows(), state_.explorer().selected);
}

// 作る場所（設計席の決め 2026-12-08）: 選んだ行（フォルダならその中・ファイルならその親）→ 設定の
// ルート → 今の文書のフォルダの順で最初に在る所。どれも無ければ値なし。
std::optional<core::FilePath> EditorController::explorer_new_place() const
{
    const auto selected = explorer_entry_path();
    if (selected.has_value())
    {
        const auto &tree = state_.explorer().tree;
        const auto node = tree.node_of(selected.value());
        if (node.has_value() && tree.nodes()[node.value()].folder)
        {
            return selected;
        }
        const auto parent = core::folder_of(selected.value());
        if (parent.has_value())
        {
            return parent;
        }
    }
    if (state_.settings().root.has_value())
    {
        return state_.settings().root;
    }
    const auto &path = state_.document().path;
    return path.has_value() ? core::folder_of(path.value()) : std::nullopt;
}

// 「新しいファイル: 」「新しいフォルダ: 」を開く（決定 3）。作る場所は開いたときに覚える。
void EditorController::open_explorer_naming(ExplorerAction action)
{
    const auto place = explorer_new_place();
    if (!place.has_value())
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::explorer_no_place));
        return;
    }
    ExplorerState explorer = state_.explorer();
    explorer.naming_path = place;
    state_ = state_.with_explorer(std::move(explorer));
    state_ = state_.with_command_input(action == ExplorerAction::new_file
                                           ? core::SearchLine::opened_new_file()
                                           : core::SearchLine::opened_new_folder());
}

// 名前の変更とごみ箱へ（決定 3・9）。選んだ行が要り、読みかけのタブがその下にあれば断る。
void EditorController::open_explorer_entry_line(ExplorerAction action)
{
    const auto path = explorer_entry_path();
    if (!path.has_value())
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::explorer_choose_row));
        return;
    }
    if (explorer_entry_reading(path.value()))
    {
        state_ = state_.with_command_message(
            detail::named_line(core::UiMessage::explorer_entry_reading, state_.display_language(),
                               entry_name_of(path.value()), {}));
        return;
    }
    if (action == ExplorerAction::trash)
    {
        ask_explorer_trash(path.value());
        return;
    }
    ExplorerState explorer = state_.explorer();
    explorer.naming_path = path;
    state_ = state_.with_explorer(std::move(explorer));
    state_ = state_.with_command_input(
        core::SearchLine::opened_entry_rename(entry_name_of(path.value())));
}

// 読みかけのタブ（readings）が path そのものかその下にあるか（決定 6）。
bool EditorController::explorer_entry_reading(const core::FilePath &path) const
{
    return std::ranges::any_of(state_.readings(), [&](const DocumentReading &reading)
                               { return core::folder_contains(path, reading.path); });
}

// y / n の問いを開く（決定 9）。文は画面の言語で今組む（フォルダは中身ごとの文）。
void EditorController::ask_explorer_trash(const core::FilePath &path)
{
    const auto &tree = state_.explorer().tree;
    const auto node = tree.node_of(path);
    const bool folder = node.has_value() && tree.nodes()[node.value()].folder;
    const auto line = detail::named_line(folder ? core::UiMessage::explorer_trash_folder_question
                                                : core::UiMessage::explorer_trash_file_question,
                                         state_.display_language(), entry_name_of(path), {});
    state_ = state_.with_command_input(TrashQuestion{std::string(line.text()), path});
}

const TrashQuestion *EditorController::trash_question() const noexcept
{
    const auto &input = state_.command_input();
    return input.has_value() ? std::get_if<TrashQuestion>(&input.value()) : nullptr;
}

// 問いが開いていれば文字を答えとして読み、真を返す（入力行へは差し込まない）。y で送り、n で
// やめる（1 行も出さない）。ほかの文字は declined_trash が問いを取り消す。
bool EditorController::answered_trash(std::string_view utf8)
{
    const TrashQuestion *question = trash_question();
    if (question == nullptr)
    {
        return false;
    }
    if (utf8 == "y" || utf8 == "Y")
    {
        const core::FilePath path = question->path;
        close_command_input();
        ports_.file_entries.trash(TrashRequest{path, ++trash_tickets_});
        ++trashes_pending_;
        return true;
    }
    if (utf8 == "n" || utf8 == "N")
    {
        close_command_input();
        return true;
    }
    return declined_trash();
}

// 問いの間に答えでないキー（y / n のほかの文字・Enter・行の編集・貼り付け・Vim の鍵）が来たら、
// 問いを取り消して送らない。真なら呼び出し元はそのキーを捨てる（決定 9・レビュー n-1 の設計席の
// 決め 2026-12-09）。「ほかのキーは捨てて待つ」へ戻すなら、ここで閉じずに真を返す 1 か所。
bool EditorController::declined_trash()
{
    if (trash_question() == nullptr)
    {
        return false;
    }
    close_command_input();
    return true;
}

// 問いは答えでない使う人の操作の前に、何もせずに閉じる（`:s///c` の問いと同じ入口・送らない）。
void EditorController::end_trash_question_before(bool keeps)
{
    if (trash_question() != nullptr && !keeps)
    {
        close_command_input();
    }
}

// 面の入力行の Enter（submit の 1 つの case から来る）。`/` `?` は面の検索（#2119）へ渡す。名前の
// 行（決定 3）は、空の名前はやめるのと同じで、名前を検査してから port を呼ぶ。
void EditorController::submit_explorer_name(const core::SearchLine &line)
{
    if (core::explorer_search_prompt(line.prompt()))
    {
        submit_explorer_search(line);
        return;
    }
    const std::string name(line.text());
    const auto prompt = line.prompt();
    close_command_input();
    ExplorerState explorer = state_.explorer();
    const auto target = std::exchange(explorer.naming_path, std::nullopt);
    state_ = state_.with_explorer(std::move(explorer));
    if (!target.has_value() || name.empty())
    {
        return;
    }
    const auto problem = core::entry_name_problem(name);
    if (problem.has_value())
    {
        const auto message = name_problem_message(problem.value());
        state_ = state_.with_command_message(
            message == core::UiMessage::entry_name_reserved
                ? detail::named_line(message, state_.display_language(), name, {})
                : ui_notice(message));
        return;
    }
    switch (prompt)
    {
    case core::InputLinePrompt::explorer_new_file:
        create_explorer_file(target.value(), name);
        return;
    case core::InputLinePrompt::explorer_new_folder:
        create_explorer_folder(target.value(), name);
        return;
    case core::InputLinePrompt::explorer_rename:
        rename_explorer_entry(target.value(), name);
        return;
    case core::InputLinePrompt::ex:
    case core::InputLinePrompt::palette:
    case core::InputLinePrompt::search_forward:
    case core::InputLinePrompt::search_backward:
    case core::InputLinePrompt::find:
    case core::InputLinePrompt::go_to_line:
    case core::InputLinePrompt::replace_with:
    case core::InputLinePrompt::substitute_confirm:
    case core::InputLinePrompt::jump_character:
    case core::InputLinePrompt::rename:
    case core::InputLinePrompt::wrap_abbreviation:
    case core::InputLinePrompt::explorer_forward:
    case core::InputLinePrompt::explorer_backward:
    case core::InputLinePrompt::explorer_trash_confirm:
        return;
    }
}

// 作ったファイルは開いて本文へ焦点を移す（hide の決め 2026-12-08）。親を読み直して新しい行を選ぶ。
void EditorController::create_explorer_file(const core::FilePath &folder, const std::string &name)
{
    const auto made = ports_.file_entries.create_file(folder, name);
    if (!made.has_value())
    {
        notify_entry_failure(made.error(), name);
        return;
    }
    agree_created_file(made.value());
    follow_explorer_change(folder, made.value());
    focus_explorer(false);
    open_listed(made.value(), std::nullopt, OpenedAs::pinned);
}

void EditorController::create_explorer_folder(const core::FilePath &folder, const std::string &name)
{
    const auto made = ports_.file_entries.create_folder(folder, name);
    if (!made.has_value())
    {
        notify_entry_failure(made.error(), name);
        return;
    }
    follow_explorer_change(folder, made.value());
    state_ = state_.with_command_message(detail::named_line(
        core::UiMessage::explorer_folder_created, state_.display_language(), name, {}));
}

// 名前の変更（決定 6）。同じ名前なら何もしない。開いているタブのパスは付いて行く（本文・undo・
// 未保存の印は残る）。
void EditorController::rename_explorer_entry(const core::FilePath &path, const std::string &name)
{
    if (name == path.file_name())
    {
        return;
    }
    const auto renamed = ports_.file_entries.rename(path, name);
    if (!renamed.has_value())
    {
        notify_entry_failure(renamed.error(), rename_failure_subject(renamed.error(), path, name));
        return;
    }
    // 動くタブの帳面の値は、どの改訂番号とも食い違う値に置く（復元は写しのパスでタブを作る・
    // レビュー m-4）。次の合図は未保存なら新しいパスで書き、保存済み・閉じたなら古い写しを捨てる
    // （消すと捨てる道を失う・2 回目のレビュー m-B）。AutosavePort
    // は呼ばない（書くのは合図の道だけ）。言語サーバーへ開いた文書は古い URI で閉じる（#2230）。
    std::vector<AutosaveId> moved;
    for (std::size_t position = 0; position < state_.tab_count(); ++position)
    {
        const auto tab = detail::tab_path_at(state_, position);
        if (tab.has_value() && core::folder_contains(path, tab.value()))
        {
            moved.push_back(state_.autosave_ids().at(position));
            outdate_autosave(moved.back());
        }
    }
    close_moved_language_documents(moved);
    state_ = state_.with_paths_moved(path, renamed.value());
    const auto parent = core::folder_of(path);
    if (parent.has_value())
    {
        follow_explorer_change(parent.value(), renamed.value());
    }
    state_ = state_.with_command_message(
        detail::named_line(core::UiMessage::explorer_renamed, state_.display_language(), name, {}));
}

// 帳面に在るタブ id の値を、どの改訂番号とも食い違う値にする（無ければ何もしない・まだ写しが
// 無いタブは次の合図の今の道のまま）。autosave_plan の step_of が store / discard を選ぶ。
void EditorController::outdate_autosave(AutosaveId id)
{
    const auto found = autosave_ledger_.find(id);
    if (found != autosave_ledger_.end())
    {
        found->second.revision = std::numeric_limits<std::size_t>::max();
    }
}

void EditorController::notify_entry_failure(FileEntryFailure failure, const std::string &name)
{
    const auto message = entry_failure_message(failure);
    if (!message.has_value())
    {
        return;
    }
    state_ = state_.with_command_message(
        entry_failure_named(failure)
            ? detail::named_line(message.value(), state_.display_language(), name, {})
            : ui_notice(message.value()));
}

// 操作の後（決定 7）: 親フォルダ 1 つを読み直し、届いたら wanted の行を選ぶ。親が見えていない・
// 読み込み済みでないときは読まない（選ぶ行も覚えない）。使う人の操作の結果なので手で頼んだ読み直し
// （by_hand・失敗したら 1 行知らせる・#2226 の裁定 m1）で、今読んでいるフォルダでも控える（操作の
// 前に走った読みには変わった後の中身が無い）。
void EditorController::follow_explorer_change(const core::FilePath &folder,
                                              std::optional<core::FilePath> wanted)
{
    const auto shown = refreshable_explorer_folder(folder);
    if (!shown.has_value())
    {
        return;
    }
    ExplorerState explorer = state_.explorer();
    explorer.wanted_path = std::move(wanted);
    state_ = state_.with_explorer(std::move(explorer));
    if (mark_explorer_stale(shown.value(), true, true))
    {
        request_explorer_folder();
    }
}

// 届いたフォルダ folder の中に覚えた行があれば選ぶ。そのフォルダが届いたら印は消す（place_explorer_
// entries の終わりから）。
void EditorController::select_wanted_explorer_row(const core::FilePath &folder)
{
    const auto &wanted = state_.explorer().wanted_path;
    const auto parent = wanted.has_value() ? core::folder_of(wanted.value()) : std::nullopt;
    if (!parent.has_value() || !core::same_folder(parent.value(), folder))
    {
        return;
    }
    const auto &tree = state_.explorer().tree;
    const auto row = detail::explorer_row_of(tree, tree.visible_rows(), wanted.value());
    ExplorerState explorer = state_.explorer();
    explorer.wanted_path.reset();
    state_ = state_.with_explorer(std::move(explorer));
    if (row.has_value())
    {
        select_explorer_row(row.value());
    }
}

// WorkCompleted の中の、OS のシェルへ渡した頼みの結果（場所を開く・ごみ箱へ）。
void EditorController::collect_shell_requests()
{
    collect_reveals();
    collect_trashes();
}

// ごみ箱の結果（WorkCompleted の中・頼んでいなければ呼ばない）。引いた結果は棚に置き、片付けは
// 意図の出口の settle_trashes が行う（静かなときは同じ合図の出口）。
void EditorController::collect_trashes()
{
    if (trashes_pending_ == 0)
    {
        return;
    }
    auto outcomes = ports_.file_entries.collect();
    trashes_pending_ -= std::min(trashes_pending_, outcomes.size());
    trash_shelf_.insert(trash_shelf_.end(), std::make_move_iterator(outcomes.begin()),
                        std::make_move_iterator(outcomes.end()));
}

// 棚のごみ箱の結果を片付ける（意図の出口の 1 か所・settle_transient から）。揃った読みを留める間
// （reads_held: Ctrl+Tab の歩き・本文の変換・Vim の待ち（map・印・`Ctrl-o`
// を含む）・入力行）は棚に残し、それらが 終わった後の最初の意図の出口で片付ける（レビュー m-3・2
// 回目のレビュー m-A）。送れたらタブを 片付けて親を読み直し、失敗は 1 行。
void EditorController::settle_trashes()
{
    if (trash_shelf_.empty() || reads_held())
    {
        return;
    }
    for (const TrashOutcome &outcome : std::exchange(trash_shelf_, {}))
    {
        settle_trash_outcome(outcome);
    }
}

// ごみ箱の結果 1 つ。完全に消えた（決定 5 の (ii)・レビュー m-2）はタブを閉じずに missing
// にし、親を読み直す（本文は残り、次の保存は ADR 0202 の道）。
void EditorController::settle_trash_outcome(const TrashOutcome &outcome)
{
    if (outcome.result.has_value())
    {
        settle_trashed(outcome.path);
        return;
    }
    if (outcome.result.error() == FileEntryFailure::recycled_permanently)
    {
        follow_gone_entry(outcome.path);
    }
    notify_entry_failure(outcome.result.error(), entry_name_of(outcome.path));
}

// 送った項目の下のタブ（hide の決め 2026-12-08）: 未保存でないタブは閉じ、未保存のタブは聞かずに
// 残して missing にする。閉じるタブが帯の全部なら、窓は閉じずに無題を 1 つ置く。
void EditorController::settle_trashed(const core::FilePath &gone)
{
    const auto [closed, kept] = close_trashed_tabs(gone);
    follow_gone_entry(gone);
    // {1} は最初の数（閉じた数・閉じていなければ残した数）、{2} は両方あるときの残した数。
    const std::string first_count = std::to_string(closed > 0 ? closed : kept);
    const std::string kept_count = std::to_string(kept);
    const std::string text = core::placeholders_filled(
        core::ui_text(trashed_message(closed, kept), state_.display_language()),
        {"{0}", first_count, kept_count});
    const auto [before, after] = core::first_slot_split(text);
    state_ = state_.with_command_message(detail::named_line(before, entry_name_of(gone), after));
}

// 無くなった項目 gone の下に残るタブを missing にし（保存のときに聞く）、親を 1 つ読み直す。
void EditorController::follow_gone_entry(const core::FilePath &gone)
{
    state_ = state_.with_paths_missing(gone);
    const auto parent = core::folder_of(gone);
    if (parent.has_value())
    {
        follow_explorer_change(parent.value(), std::nullopt);
    }
}

// gone の下のタブを片付け、閉じた数と残した数を返す。脇のタブを後ろから閉じる（位置がずれない）。
// アクティブは最後に finish_trashed_close が閉じる。
std::pair<std::size_t, std::size_t> EditorController::close_trashed_tabs(const core::FilePath &gone)
{
    std::size_t closed = 0;
    std::size_t kept = 0;
    bool close_active = false;
    // 未保存の判定は帯の表示値の 1 本（tab_unsaved・レビュー m-6）。後ろから閉じるので、まだ見て
    // いない位置の表示値はずれない。
    const auto tabs = documents();
    for (std::size_t position = state_.tab_count(); position-- > 0;)
    {
        const auto path = detail::tab_path_at(state_, position);
        if (!path.has_value() || !core::folder_contains(gone, path.value()))
        {
            continue;
        }
        if (tab_unsaved(tabs, position))
        {
            ++kept;
            continue;
        }
        ++closed;
        if (position == state_.active_tab())
        {
            close_active = true;
            continue;
        }
        state_ = state_.with_closed(position);
    }
    finish_trashed_close(closed > 0, close_active);
    return {closed, kept};
}

// 閉じたタブに載せていたマウスはタブと一緒に消える（CloseTab と同じ・ADR 0056 の決定 2）。帯の
// 最後の 1 枚なら close_active_tab が無題を置く（窓は閉じない・hide の決め 2026-12-08）。
void EditorController::finish_trashed_close(bool any_closed, bool close_active)
{
    if (!any_closed)
    {
        return;
    }
    state_ = state_.with_hovered(std::nullopt);
    if (close_active)
    {
        close_active_tab();
        return;
    }
    reveal_active_tab();
}

// 面の R（#2226）とファイル操作の鍵（#1014）。ファイル操作は F1 の一覧と同じ入口へ。ほかの鍵は
// accept(ExplorerKey) が受け持ち、ここへは来ない（値が増えたら落ちる・CPP-002・レビュー n-5）。
void EditorController::run_explorer_command_key(ExplorerKeyKind key)
{
    switch (key)
    {
    case ExplorerKeyKind::capital_r:
        refresh_explorer(true);
        return;
    case ExplorerKeyKind::a:
        begin_explorer_action(ExplorerAction::new_file);
        return;
    case ExplorerKeyKind::capital_a:
        begin_explorer_action(ExplorerAction::new_folder);
        return;
    case ExplorerKeyKind::r:
    case ExplorerKeyKind::f2:
        begin_explorer_action(ExplorerAction::rename);
        return;
    case ExplorerKeyKind::d:
    case ExplorerKeyKind::delete_key:
        begin_explorer_action(ExplorerAction::trash);
        return;
    case ExplorerKeyKind::j:
    case ExplorerKeyKind::k:
    case ExplorerKeyKind::h:
    case ExplorerKeyKind::l:
    case ExplorerKeyKind::enter:
    case ExplorerKeyKind::esc:
    case ExplorerKeyKind::down:
    case ExplorerKeyKind::up:
    case ExplorerKeyKind::left:
    case ExplorerKeyKind::right:
    case ExplorerKeyKind::g:
    case ExplorerKeyKind::capital_g:
    case ExplorerKeyKind::home:
    case ExplorerKeyKind::end:
    case ExplorerKeyKind::page_up:
    case ExplorerKeyKind::page_down:
    case ExplorerKeyKind::slash:
    case ExplorerKeyKind::question:
    case ExplorerKeyKind::n:
    case ExplorerKeyKind::capital_n:
        return;
    }
}

// 木の右クリックのメニューを開く（#1014・ADR 0204 の決定 4）。入力行・変換の間と面が出ていない
// ときは開かない。右クリックした行を選び（行の外なら選びを外す）、面に焦点を置いてから開く。
void EditorController::accept(const OpenExplorerMenu &intent)
{
    if (state_.command_input().has_value() || state_.composition().has_value() ||
        !state_.settings().explorer)
    {
        return;
    }
    if (intent.row.has_value())
    {
        const std::size_t rows = state_.explorer().tree.visible_rows().size();
        if (intent.row.value() < rows)
        {
            select_explorer_row(intent.row.value());
        }
        else
        {
            ExplorerState explorer = state_.explorer();
            explorer.selected.reset();
            state_ = state_.with_explorer(std::move(explorer));
        }
    }
    focus_explorer(true);
    const auto items = core::explorer_menu_items(explorer_entry_path().has_value());
    context_menu_ = ContextMenuOpen{intent.x,
                                    intent.y,
                                    core::ContextMenuKind::explorer,
                                    core::ContextMenuMode::ordinary,
                                    {items.begin(), items.end()},
                                    std::nullopt,
                                    std::nullopt,
                                    {}};
}

// 木のメニューの行 → 操作の入口（F1 の一覧と同じ begin_explorer_action）。
void EditorController::run_explorer_menu_row(core::EditorOperation operation)
{
    using MenuAction = std::pair<core::EditorOperation, ExplorerAction>;
    static constexpr std::array<MenuAction, core::explorer_menu_size> actions{{
        {core::EditorOperation::explorer_open, ExplorerAction::open},
        {core::EditorOperation::explorer_new_file, ExplorerAction::new_file},
        {core::EditorOperation::explorer_new_folder, ExplorerAction::new_folder},
        {core::EditorOperation::explorer_rename, ExplorerAction::rename},
        {core::EditorOperation::explorer_trash, ExplorerAction::trash},
    }};
    const auto found = std::ranges::find(actions, operation, &MenuAction::first);
    if (found != actions.end())
    {
        begin_explorer_action(found->second);
    }
}
} // namespace nenenib::application
