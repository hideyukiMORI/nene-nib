// すべてのタブを書く（#2202・ADR 0056 の 2026-12-08 の追補・施主決定 D160）。Ex の `:wa` `:wqa`
// `:xa` と F1 の操作「すべて保存」が通る 1 本。見ているタブは今の保存の道（guarded_save →
// save_document）、脇のタブは切り替えずに同じ確かめと同じ書き方（write_text）で書いて
// with_parked_saved で保存済みに置き直す。
#include "EditorController.hpp"

#include "DiskState.hpp"
#include "Document.hpp"
#include "DocumentState.hpp"
#include "EditHistory.hpp"
#include "EditorControllerDetail.hpp"
#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "OutsideQuestion.hpp"
#include "SaveDocument.hpp"
#include "SaveEveryTab.hpp"
#include "TabMissReason.hpp"
#include "TextBuffer.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "UnsavedTab.hpp"
#include "WindowQuit.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace nenenib::application
{
using detail::ex_write_failure;
using detail::matches_saved;
using detail::named_line;

namespace
{
// 名前の無いタブ（番号は帯の位置の 1 始まり・`:b {N}` と同じ数え方）。
[[nodiscard]] std::pair<TabMissReason, std::string> untitled_miss(std::size_t position)
{
    return {TabMissReason::untitled, std::to_string(position + 1)};
}

// 書けなかったタブ（文字コードで書けない字は別の理由）。
[[nodiscard]] std::pair<TabMissReason, std::string> write_miss(const core::FilePath &path,
                                                               FileFailure failure)
{
    return {failure == FileFailure::unencodable ? TabMissReason::unencodable
                                                : TabMissReason::unwritten,
            std::string(path.file_name())};
}

// まだ 1 度も書いていない文書の名前のファイルが、外で先に出来ていたか。
[[nodiscard]] std::optional<TabMissReason> created_outside(bool exists) noexcept
{
    return exists ? std::optional{TabMissReason::outside_changed} : std::nullopt;
}

// 理由 → ui_text の文（F1 とタブのメニュー・外の変更と読み直しの理由は `:wa` でも同じ文）。
[[nodiscard]] core::UiMessage miss_message(TabMissReason reason) noexcept
{
    switch (reason)
    {
    case TabMissReason::untitled:
        return core::UiMessage::notice_tab_untitled_kept;
    case TabMissReason::unwritten:
        return core::UiMessage::notice_tab_unwritten;
    case TabMissReason::unencodable:
        return core::UiMessage::notice_tab_unencodable;
    case TabMissReason::outside_changed:
        return core::UiMessage::notice_tab_outside_kept;
    case TabMissReason::outside_missing:
        return core::UiMessage::notice_outside_missing;
    case TabMissReason::reload_too_large:
        return core::UiMessage::notice_reload_too_large;
    case TabMissReason::reload_unread:
        return core::UiMessage::dialog_file_unreadable;
    case TabMissReason::nibrc_errors:
        return core::UiMessage::notice_tab_nibrc_errors;
    }
    std::unreachable();
}

// `:wa` の Vim の報せの形（訳さない）。値なしは Vim に形の無い理由で、ui_text の文を使う。
[[nodiscard]] std::optional<std::pair<std::string, std::string>>
vim_miss_parts(TabMissReason reason)
{
    switch (reason)
    {
    case TabMissReason::untitled:
        return std::pair<std::string, std::string>{"E141: No file name for buffer ", ""};
    case TabMissReason::unwritten:
        return std::pair<std::string, std::string>{
            "\"", "\" " + std::string(ex_write_failure(FileFailure::unwritable))};
    case TabMissReason::unencodable:
        return std::pair<std::string, std::string>{
            "\"", "\" " + std::string(ex_write_failure(FileFailure::unencodable))};
    case TabMissReason::outside_changed:
    case TabMissReason::outside_missing:
    case TabMissReason::reload_too_large:
    case TabMissReason::reload_unread:
    case TabMissReason::nibrc_errors:
        return std::nullopt;
    }
    std::unreachable();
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

// 見ているタブを最初に片付ける（外の変更の問いは今の `:w` と同じ・D160 の 2）。誤りのある `.nibrc`
// は書けないので外の変更を聞かず、自分の番で残りに数える（#2472）。問いを立てたら
// 何も書かない。取消なら残りも書かず、ほかの答えの後に ui が続き（rest）を送る。
bool EditorController::asked_about_active(const SaveEveryTab &intent)
{
    const std::optional<core::FilePath> active = state_.document().path;
    if (intent.active_answered || !active.has_value() ||
        active_document_view().save_state != core::SaveState::modified ||
        nibrc_refusal(state_.text(), state_.document(),
                      SaveDocument{active.value(), state_.document().encoding})
            .has_value() ||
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
        if (outcome)
        {
            written += outcome.value() ? 1U : 0U;
            continue;
        }
        ++left;
        if (!first_miss.has_value())
        {
            first_miss = std::move(outcome).error();
        }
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
    return write_active_tab(position, answered);
}

std::expected<bool, EditorController::TabMiss>
EditorController::write_active_tab(std::size_t position, bool answered)
{
    if (active_document_view().save_state != core::SaveState::modified)
    {
        return false;
    }
    const std::optional<core::FilePath> path = state_.document().path;
    if (!path.has_value())
    {
        return std::unexpected(untitled_miss(position));
    }
    // 問いの答えの後も未保存のまま（上書きに失敗した・読み直しが済んでいない）なら、書き直さず、
    // 答えの道が残した理由で残りに数える（理由が無ければ外で変わったまま）。
    if (answered)
    {
        const TabMissReason reason =
            std::exchange(answer_miss_, std::nullopt).value_or(TabMissReason::outside_changed);
        return std::unexpected(TabMiss{reason, std::string(path.value().file_name())});
    }
    const SaveDocument intent{path.value(), state_.document().encoding};
    if (refused_nibrc_save(intent))
    {
        return std::unexpected(
            TabMiss{TabMissReason::nibrc_errors, std::string(path.value().file_name())});
    }
    // 頭の確かめの後に、帯の前のタブが同じファイルを別の綴りで書いたかもしれない。自分の番で
    // もう一度確かめ、違えば書かずに残す（2 度目の問いは出さない・#2202 のレビュー 1）。
    const auto changed =
        outside_change_now(state_.document(), state_.text(), state_.history(), path.value());
    if (changed.has_value())
    {
        return std::unexpected(TabMiss{changed.value(), std::string(path.value().file_name())});
    }
    // 保存の後始末（プレビューの固定・didSave・保存時点）は今の保存の 1 本のまま。
    const auto saved = save_document(intent);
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
    const SaveDocument intent{path, bundle->document.encoding};
    if (nibrc_refusal(bundle->text, bundle->document, intent).has_value())
    {
        return std::unexpected(TabMiss{TabMissReason::nibrc_errors, std::string(path.file_name())});
    }
    // 外で変わった・消えたファイルは書かずに残す（D160 の 2・黙って上書きも作り直しもしない）。
    const auto changed = outside_change_now(bundle->document, bundle->text, bundle->history, path);
    if (changed.has_value())
    {
        return std::unexpected(TabMiss{changed.value(), std::string(path.file_name())});
    }
    // 名前だけの文書（#2251）は脇のタブでもここで初めてファイルが出来るので、木を読み直す（D137）。
    const auto refreshed = explorer_folder_saved_into(bundle->document, intent);
    const bool stale_on_show = explorer_stale_on_show(bundle->document, intent);
    const auto written = write_text(bundle->text, bundle->document, intent);
    if (!written)
    {
        return std::unexpected(write_miss(path, written.error()));
    }
    follow_new_file(refreshed, stale_on_show);
    // 履歴は置くときに封じてあるので、保存時点は束の履歴の今の位置（決定 6）。
    state_ = state_.with_parked_saved(
        position, stamped_as(saved_document(bundle->document, path, intent.encoding,
                                            bundle->history.content_position()),
                             written.value()));
    language_server_saved(state_.autosave_ids().at(position), bundle->text, path);
    adopt_saved_nibrc(path);
    return true;
}

std::optional<TabMissReason> EditorController::outside_change_now(const Document &document,
                                                                  const core::TextBuffer &text,
                                                                  const core::EditHistory &history,
                                                                  const core::FilePath &path)
{
    const bool unwritten = document.disk == DiskState::unwritten;
    if (!document.stamp.has_value() && !unwritten)
    {
        return std::nullopt;
    }
    const auto stamp = ports_.files.stamp(path);
    if (unwritten)
    {
        // 外で先に出来ていたら、中身を比べずに残す（#2251）。
        return created_outside(stamp.has_value());
    }
    if (!stamp)
    {
        // 読めない（拒否など）は書きに進み、書けなければ書けなかった理由を知らせる。
        return stamp.error() == FileFailure::not_found
                   ? std::optional{TabMissReason::outside_missing}
                   : std::nullopt;
    }
    if (stamp.value() == document.stamp.value() && document.disk != DiskState::diverged)
    {
        return std::nullopt;
    }
    const auto disk = compared_disk(path, stamp.value());
    if (disk.has_value() && matches_saved(disk.value(), text, history, document))
    {
        return std::nullopt;
    }
    return TabMissReason::outside_changed;
}

EditorController::TabMissLine EditorController::tab_miss_line(const TabMiss &miss,
                                                              bool vim_messages) const
{
    const auto &[reason, name] = miss;
    if (vim_messages)
    {
        const auto vim = vim_miss_parts(reason);
        if (vim.has_value())
        {
            return {vim.value().first, name, vim.value().second};
        }
    }
    const std::string_view text = core::ui_text(miss_message(reason), state_.display_language());
    const auto [before, after] = core::first_slot_split(text);
    // 名前を差し込む欄の無い文（読み直しの理由）は名前を添えない。
    const bool slotted = before.size() != text.size();
    return {std::string(before), slotted ? name : std::string{}, std::string(after)};
}

// 書けなかったタブがあれば、帯の左から最初の 1 つと残りの数を 1 行で（鳴る・再生を打ち切る）。
// 無ければ Ex は `:w` と同じ Written（書く物が無ければ何も出さない・Vim と同じ）、操作は数を出す。
void EditorController::tell_tabs_written(const SaveEveryTab &intent, std::size_t written,
                                         std::size_t left, const std::optional<TabMiss> &first_miss)
{
    if (first_miss.has_value())
    {
        const auto [before, name, after] = tab_miss_line(first_miss.value(), intent.vim_messages);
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
