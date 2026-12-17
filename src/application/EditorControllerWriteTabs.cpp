// すべてのタブを書く（#2202・ADR 0056 の 2026-12-08 の追補・施主決定 D160）。Ex の `:wa` `:wqa`
// `:xa` と F1 の操作「すべて保存」が通る 1 本。見ているタブは今の保存の道（guarded_save →
// save_document）、脇のタブは切り替えずに同じ確かめと同じ書き方（write_text）で書いて
// with_parked_saved で保存済みに置き直す。
#include "EditorController.hpp"

#include "DiskState.hpp"
#include "Document.hpp"
#include "DocumentState.hpp"
#include "EditorControllerDetail.hpp"
#include "FileFailure.hpp"
#include "OutsideChange.hpp"
#include "OutsideQuestion.hpp"
#include "SaveDocument.hpp"
#include "SaveEveryTab.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "UnsavedTab.hpp"
#include "WindowQuit.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <tuple>
#include <utility>

namespace nenenib::application
{
using detail::ex_write_failure;
using detail::matches_saved;
using detail::named_line;

namespace
{
// EditorController::TabMiss と同じ形（名前の前・名前・名前の後ろ）。
using Miss = std::tuple<std::string, std::string, std::string>;

// 名前の無いタブ（Vim の E141・番号は帯の位置の 1 始まり・`:b {N}` と同じ数え方）。
[[nodiscard]] Miss untitled_miss(std::size_t position)
{
    return {"E141: No file name for buffer ", std::to_string(position + 1), ""};
}

// 書けなかったタブ（`:w` の失敗と同じ文の前にファイル名・Vim の `"a.txt" E212: …` の形）。
[[nodiscard]] Miss write_miss(const core::FilePath &path, FileFailure failure)
{
    return {"\"", std::string(path.file_name()), "\" " + std::string(ex_write_failure(failure))};
}
} // namespace

void EditorController::accept(const SaveEveryTab &intent)
{
    static_cast<void>(write_tabs(intent));
}

bool EditorController::write_tabs(const SaveEveryTab &intent)
{
    if (asked_about_active(intent))
    {
        return false;
    }
    write_every_tab(intent);
    const bool clean = !next_unsaved_tab(documents(), 0).has_value();
    // `:wqa` `:xa` は残りが 1 つでもあれば閉じない（書けた物は書いたまま・Vim と同じ）。
    if (intent.quit && clean)
    {
        quit_window(WindowQuit::checked);
    }
    return clean;
}

// 見ているタブを最初に片付ける（外の変更の問いは今の `:w` と同じ・D160 の 2）。問いを立てたら
// 何も書かない。取消なら残りも書かず、ほかの答えの後に ui が続き（rest）を送る。
bool EditorController::asked_about_active(const SaveEveryTab &intent)
{
    const std::optional<core::FilePath> active = state_.document().path;
    if (intent.active_answered || !active.has_value() ||
        active_document_view().save_state != core::SaveState::modified ||
        guarded_save(SaveDocument{active.value(), state_.document().encoding}))
    {
        return false;
    }
    std::optional<OutsideQuestion> question = state_.outside_question();
    if (!question.has_value())
    {
        return false;
    }
    question.value().rest = SaveEveryTab{intent.quit, intent.vim_messages, true};
    state_ = state_.with_outside_question(std::move(question).value());
    return true;
}

// 帯の順に書く。タブは増えも減りもしないので位置はずれない。書けないタブの後も残りを書く
// （Vim と同じ）。
void EditorController::write_every_tab(const SaveEveryTab &intent)
{
    std::size_t written = 0;
    std::size_t left = 0;
    std::optional<TabMiss> first_miss;
    for (std::size_t position = 0; position < state_.tab_count(); ++position)
    {
        auto outcome = write_tab_at(position, intent.active_answered);
        if (!outcome)
        {
            ++left;
            if (!first_miss.has_value())
            {
                first_miss = std::move(outcome).error();
            }
            continue;
        }
        written += outcome.value() ? 1U : 0U;
    }
    tell_tabs_written(intent, written, left, first_miss);
}

std::expected<bool, EditorController::TabMiss> EditorController::write_tab_at(std::size_t position,
                                                                              bool answered)
{
    if (position != state_.active_tab())
    {
        return write_parked_tab(position);
    }
    if (active_document_view().save_state != core::SaveState::modified)
    {
        return false;
    }
    const std::optional<core::FilePath> path = state_.document().path;
    if (!path.has_value())
    {
        return std::unexpected(untitled_miss(position));
    }
    // 問いの答えの後も未保存のまま（上書きに失敗した）なら、書き直さずに残りに数える。
    if (answered)
    {
        return std::unexpected(outside_miss(path.value()));
    }
    // 確かめは write_tabs の頭で済んでいる。保存の後始末（プレビューの固定・didSave・保存時点）は
    // 今の保存の 1 本のまま。
    const auto saved = save_document(SaveDocument{path.value(), state_.document().encoding});
    if (!saved)
    {
        return std::unexpected(write_miss(path.value(), saved.error()));
    }
    return true;
}

// まだ読んでいないタブは未保存になり得ないので、読まない・書かない（ADR 0059）。
std::expected<bool, EditorController::TabMiss>
EditorController::write_parked_tab(std::size_t position)
{
    // 書いた後に state_ を置き換えても束が生きているように、今の状態を持っておく。
    const EditorState holding = state_;
    const DocumentState *const bundle = holding.parked_bundle_at(position);
    if (bundle == nullptr || save_state_of(bundle->document, bundle->history.content_position()) !=
                                 core::SaveState::modified)
    {
        return false;
    }
    if (!bundle->document.path.has_value())
    {
        return std::unexpected(untitled_miss(position));
    }
    const core::FilePath &path = bundle->document.path.value();
    // 外で変わった・消えたファイルは書かずに残す（D160 の 2・黙って上書きも作り直しもしない）。
    if (parked_outside_change(*bundle, path).has_value())
    {
        return std::unexpected(outside_miss(path));
    }
    const SaveDocument intent{path, bundle->document.encoding};
    const auto written = write_text(bundle->text, bundle->document, intent);
    if (!written)
    {
        return std::unexpected(write_miss(path, written.error()));
    }
    // 履歴は置くときに封じてあるので、保存時点は束の履歴の今の位置（決定 6）。
    state_ = state_.with_parked_saved(
        position, stamped_as(saved_document(bundle->document, path, intent.encoding,
                                            bundle->history.content_position()),
                             written.value()));
    language_server_saved(state_.autosave_ids().at(position), bundle->text, path);
    return true;
}

std::optional<OutsideChange> EditorController::parked_outside_change(const DocumentState &bundle,
                                                                     const core::FilePath &path)
{
    const Document &document = bundle.document;
    if (!document.stamp.has_value())
    {
        return std::nullopt;
    }
    const auto stamp = ports_.files.stamp(path);
    if (!stamp)
    {
        // 読めない（拒否など）は書きに進み、書けなければ書けなかった理由を知らせる。
        return stamp.error() == FileFailure::not_found ? std::optional{OutsideChange::missing}
                                                       : std::nullopt;
    }
    if (stamp.value() == document.stamp.value() && document.disk != DiskState::diverged)
    {
        return std::nullopt;
    }
    const auto disk = compared_disk(path, stamp.value());
    if (disk.has_value() && matches_saved(disk.value(), bundle.text, bundle.history, document))
    {
        return std::nullopt;
    }
    return OutsideChange::changed;
}

EditorController::TabMiss EditorController::outside_miss(const core::FilePath &path) const
{
    const auto [before, after] = core::first_slot_split(
        core::ui_text(core::UiMessage::notice_tab_outside_kept, state_.display_language()));
    return {std::string(before), std::string(path.file_name()), std::string(after)};
}

// 書けなかったタブがあれば、帯の左から最初の 1 つと残りの数を 1 行で（鳴る・再生を打ち切る）。
// 無ければ Ex は `:w` と同じ Written（書く物が無ければ何も出さない・Vim と同じ）、操作は数を出す。
void EditorController::tell_tabs_written(const SaveEveryTab &intent, std::size_t written,
                                         std::size_t left, const std::optional<TabMiss> &first_miss)
{
    if (first_miss.has_value())
    {
        const auto &[before, name, after] = first_miss.value();
        const std::string others =
            left > 1 ? core::ui_text_filled(core::UiMessage::notice_others,
                                            state_.display_language(), {std::to_string(left - 1)})
                     : std::string{};
        reject(named_line(before, name, after + others));
        return;
    }
    if (intent.vim_messages)
    {
        if (written > 0)
        {
            state_ = state_.with_command_message(core::DisplayText::parse("Written").value());
        }
        return;
    }
    state_ = state_.with_command_message(
        written > 0 ? ui_notice(core::UiMessage::notice_tabs_written, {std::to_string(written)})
                    : ui_notice(core::UiMessage::notice_tabs_none_unsaved));
}
} // namespace nenenib::application
