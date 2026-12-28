// 外で書き換わったファイルに気付く（ADR 0202・段 2）。窓が前面に戻った合図と `:checktime` が開いて
// いるタブの印を裏で読ませ（決定 2・3）、答えを disk_verdict の 1 本で裁く（決定 4）。印が違った
// アクティブなタブは中身を裏で読んで保存時点の本文と比べ、同じなら黙って印を新しくし、違えば未保存の
// 変更が無く autoread がオンのときだけ聞かずに読み直す（決定 5 の reload_from の 1
// 本）。ほかは本文に 触れず diverged の印と 1
// 行だけ（保存の時に聞く）。疑わしいときは読み直さない側へ倒す。
#include "EditorController.hpp"

#include "AutosaveId.hpp"
#include "DiskState.hpp"
#include "DiskVerdict.hpp"
#include "DiskVerdictRule.hpp"
#include "Document.hpp"
#include "DocumentByteLimit.hpp"
#include "DocumentReadFinished.hpp"
#include "DocumentReadProgress.hpp"
#include "DocumentReadRequest.hpp"
#include "DocumentReadThread.hpp"
#include "DocumentState.hpp"
#include "EditorFeature.hpp"
#include "FeatureCosts.hpp"
#include "FileFailure.hpp"
#include "FileStamp.hpp"
#include "FileStampRequest.hpp"
#include "FileStampTarget.hpp"
#include "SaveState.hpp"
#include "UiMessage.hpp"
#include "WindowActivated.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
void EditorController::accept(const CheckOutsideChanges &)
{
    repaint_ = false;
    request_outside_check();
}

void EditorController::request_outside_check()
{
    std::vector<FileStampTarget> targets;
    std::vector<std::pair<AutosaveId, FileStamp>> asked;
    const auto &ids = state_.autosave_ids();
    for (std::size_t position = 0; position < ids.size(); ++position)
    {
        const Document *const document = outside_document(ids.at(position));
        if (document == nullptr || !document->path.has_value() || !document->stamp.has_value())
        {
            continue;
        }
        targets.emplace_back(ids.at(position), document->path.value());
        asked.emplace_back(ids.at(position), document->stamp.value());
    }
    outside_check_.reset();
    outside_rest_.reset();
    if (targets.empty())
    {
        return;
    }
    const std::uint64_t ticket = ++outside_tickets_;
    outside_check_ = OutsideCheck{ticket, std::move(asked)};
    ports_.stamps.check(FileStampRequest{ticket, std::move(targets)});
}

// 頼んだ確かめが無くても棚はいつも空にする。棚は空から 1 つ以上になったときだけ合図を出すので、
// 古い券（答えの前に対象のタブを閉じた・確かめ直した）を残すと次の確かめの合図が出ない。
void EditorController::collect_outside_checks()
{
    for (const FileStampBatch &batch : ports_.stamps.collect())
    {
        const std::optional<OutsideCheck> check = std::exchange(outside_check_, std::nullopt);
        if (!check.has_value())
        {
            continue;
        }
        if (batch.ticket != check.value().ticket)
        {
            outside_check_ = check;
            continue;
        }
        judge_outside_batch(check.value(), batch);
    }
}

void EditorController::judge_outside_batch(const OutsideCheck &check, const FileStampBatch &batch)
{
    for (const FileStampAnswer &answer : batch.stamps)
    {
        const auto found =
            std::ranges::find(check.asked, answer.first, &std::pair<AutosaveId, FileStamp>::first);
        if (found != check.asked.end())
        {
            judge_outside(answer, found->second);
        }
    }
}

// 手順は決定 4 の 1〜3。印の比べと大きさの上限は disk_verdict が決め、ここは値に従う。
void EditorController::judge_outside(const FileStampAnswer &answer, FileStamp asked)
{
    const AutosaveId tab = answer.first;
    const Document *const document = outside_document(tab);
    if (document == nullptr || document->stamp != std::optional{asked})
    {
        return;
    }
    const DiskState before = document->disk;
    switch (disk_verdict(answer.second, asked, before))
    {
    case DiskVerdict::unchanged:
        return;
    case DiskVerdict::missing:
        mark_disk(tab, asked, DiskState::missing);
        if (before != DiskState::missing)
        {
            tell_outside(tab, core::UiMessage::notice_outside_missing);
        }
        return;
    case DiskVerdict::returned:
        // 戻ったファイルは中身を比べ直す（アクティブは request_outside_read が読む）。
        mark_disk(tab, asked, DiskState::unverified);
        tell_outside(tab, core::UiMessage::notice_outside_returned);
        return;
    case DiskVerdict::compare:
        mark_disk(tab, asked, DiskState::unverified);
        return;
    case DiskVerdict::diverged:
        // 比べられない大きさは読まずに違うと見る（段 3 まで読み直さない）。印は新しくして、同じ外の
        // 変更で何度も知らせない。保存の確かめは diverged を見て中身を比べずに聞く。
        mark_disk(tab, answer.second.value(), DiskState::diverged);
        if (before != DiskState::diverged)
        {
            tell_outside(tab, core::UiMessage::notice_outside_diverged);
        }
        return;
    }
}

void EditorController::request_outside_read()
{
    const Document &document = state_.document();
    if (document.disk != DiskState::unverified || state_.tab_walking() ||
        !document.path.has_value() || !document.stamp.has_value())
    {
        return;
    }
    const AutosaveId tab = state_.autosave_ids().at(state_.active_tab());
    // 読んでいる間に変わったタブはその場で読み直さず、次の確かめを待つ。
    if (outside_rest_.has_value() && outside_rest_.value() == tab)
    {
        return;
    }
    outside_rest_.reset();
    if (std::ranges::any_of(outside_reads_,
                            [tab](const OutsideRead &read) { return read.tab == tab; }))
    {
        return;
    }
    const std::uint64_t ticket = ++read_tickets_;
    outside_reads_.push_back(OutsideRead{tab, ticket, document.stamp.value()});
    // 上限は比べる大きさ（64 MiB）。超えて伸びたファイルは揃えずに too_large で返り、違うと見る。
    auto outcome = ports_.reads.request(DocumentReadRequest{
        document.path.value(), ticket, core::outside_compare_bytes, DocumentReadThread::worker});
    if (outcome.has_value())
    {
        static_cast<void>(took_outside_outcome(outcome.value()));
    }
}

bool EditorController::took_outside_outcome(DocumentReadOutcome &outcome)
{
    const std::uint64_t ticket = std::visit([](const auto &part) { return part.ticket; }, outcome);
    if (std::ranges::none_of(outside_reads_,
                             [ticket](const OutsideRead &read) { return read.ticket == ticket; }))
    {
        return false;
    }
    auto *const finished = std::get_if<DocumentReadFinished>(&outcome);
    if (finished != nullptr)
    {
        outside_arrived_.push_back(std::move(*finished));
    }
    return true;
}

// 揃った比べの読みは、使う人の操作の途中（歩き・入力行・変換・Vim の待ち）では採らず、それが
// 終わった意図の出口で採る（開く道の読みと同じ留め方・ADR 0159 の追補 2）。
void EditorController::settle_outside_reads()
{
    cancel_outside_reads(false);
    if (outside_arrived_.empty() || reads_held())
    {
        return;
    }
    auto arrived = std::exchange(outside_arrived_, {});
    for (DocumentReadFinished &finished : arrived)
    {
        const auto found = std::ranges::find(outside_reads_, finished.ticket, &OutsideRead::ticket);
        if (found == outside_reads_.end())
        {
            continue;
        }
        const OutsideRead read = *found;
        outside_reads_.erase(found);
        settle_outside_read(read, std::move(finished.document));
    }
}

// 答えを使うのは、頼んだタブが今もアクティブで、文書の印が頼んだ時点のまま（間に自分の保存が
// 通っていない）ときだけ。脇へ移ったタブは unverified のまま残り、切り替えて戻ったときに読み直す。
void EditorController::settle_outside_read(const OutsideRead &read,
                                           std::expected<OpenedDocument, FileFailure> document)
{
    const auto position = tab_position_of(read.tab);
    if (!position.has_value() || position.value() != state_.active_tab() ||
        state_.document().stamp != std::optional{read.asked})
    {
        return;
    }
    if (!document)
    {
        settle_outside_failure(read.tab, document.error());
        return;
    }
    OpenedDocument opened = std::move(document).value();
    // 書き手が開いたままの間に読んだ印は採らない。メモリーマップの書き手は時刻も大きさも動かさない
    // ので、採ると後の保存の確かめが素通りする（追補 4）。
    const std::optional<FileStamp> seen =
        opened.stamp.has_value() && !opened.writer_open ? opened.stamp : read.asked;
    if (same_as_saved(opened))
    {
        // 時刻だけの変化（git checkout・touch・同期）は何も言わない（採用案 3.2）。
        mark_disk(read.tab, seen, DiskState::agreed);
        return;
    }
    const bool unsaved = save_state_of(state_.document(), state_.history().content_position()) !=
                         core::SaveState::saved;
    // 書いている途中のファイルに差し替えない: 外が 0 バイトで本文が空でない（追補 4）・書き手が
    // 書き込みで開いたまま（追補 4）のどちらも、未保存の変更が無くても聞かずには読み直さない。
    const bool emptied = opened.text.size_bytes() == 0 && state_.text().size_bytes() != 0;
    if (!unsaved && !emptied && !opened.writer_open &&
        core::feature_enabled(state_.settings(), core::EditorFeature::autoread))
    {
        reload_from(std::move(opened));
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_outside_reloaded));
        return;
    }
    const bool told = state_.document().disk == DiskState::diverged;
    mark_disk(read.tab, seen, DiskState::diverged);
    if (!told)
    {
        tell_outside(read.tab, core::UiMessage::notice_outside_diverged);
    }
}

void EditorController::settle_outside_failure(AutosaveId tab, FileFailure failure)
{
    const Document &document = state_.document();
    switch (failure)
    {
    case FileFailure::not_found:
        if (document.disk != DiskState::missing)
        {
            tell_outside(tab, core::UiMessage::notice_outside_missing);
        }
        mark_disk(tab, document.stamp, DiskState::missing);
        return;
    case FileFailure::too_large:
        if (document.disk != DiskState::diverged)
        {
            tell_outside(tab, core::UiMessage::notice_outside_diverged);
        }
        mark_disk(tab, document.stamp, DiskState::diverged);
        return;
    case FileFailure::changed_while_reading:
        // 読んでいる間に変わった。答えは捨てて unverified のまま、その場では読み直さない。
        outside_rest_ = tab;
        return;
    case FileFailure::access_denied:
    case FileFailure::unreadable:
    case FileFailure::unwritable:
    case FileFailure::too_large_to_decode:
    case FileFailure::undecodable:
    case FileFailure::unsupported_utf32:
    case FileFailure::unencodable:
    case FileFailure::already_exists:
    case FileFailure::insufficient_memory:
        // 比べられない。印は古いまま agreed へ戻す（unverified
        // のままだと意図ごとに読みを頼み続ける）。 次の合図で印がまた違えば比べ直す。
        mark_disk(tab, document.stamp, DiskState::agreed);
        return;
    }
}

void EditorController::cancel_outside_reads(bool all)
{
    if (outside_reads_.empty())
    {
        return;
    }
    std::vector<OutsideRead> kept;
    for (const OutsideRead &read : outside_reads_)
    {
        if (all || !tab_position_of(read.tab).has_value())
        {
            drop_outside_read(read.ticket);
            continue;
        }
        kept.push_back(read);
    }
    outside_reads_ = std::move(kept);
}

void EditorController::drop_outside_read(std::uint64_t ticket)
{
    ports_.reads.cancel(ticket);
    std::erase_if(outside_arrived_, [ticket](const DocumentReadFinished &finished)
                  { return finished.ticket == ticket; });
}

const Document *EditorController::outside_document(AutosaveId tab) const
{
    const auto position = tab_position_of(tab);
    if (!position.has_value())
    {
        return nullptr;
    }
    if (position.value() == state_.active_tab())
    {
        return &state_.document();
    }
    const DocumentState *const bundle = state_.parked_bundle_at(position.value());
    return bundle == nullptr ? nullptr : &bundle->document;
}

void EditorController::mark_disk(AutosaveId tab, std::optional<FileStamp> stamp, DiskState disk)
{
    const auto position = tab_position_of(tab);
    if (!position.has_value())
    {
        return;
    }
    if (position.value() != state_.active_tab())
    {
        state_ = state_.with_parked_disk(position.value(), stamp, disk);
        return;
    }
    Document document = state_.document();
    document.stamp = stamp;
    document.disk = disk;
    state_ = state_.with_document(std::move(document));
}

// 大きさが 0 でなければ、作った後に外の道具が書いた物なので合わせない（着地の読みか保存の前の
// 確かめに任せる）。
void EditorController::agree_created_file(const core::FilePath &path)
{
    const auto position = open_tab_of(path);
    if (!position.has_value())
    {
        return;
    }
    const AutosaveId tab = state_.autosave_ids().at(position.value());
    const Document *const document = outside_document(tab);
    if (document == nullptr || document->disk != DiskState::unwritten)
    {
        return;
    }
    const auto stamp = ports_.files.stamp(path);
    if (stamp.has_value() && stamp.value().size == 0)
    {
        mark_disk(tab, stamp.value(), DiskState::agreed);
    }
}

// 消えた・戻ったの文はファイル名を差し込むので、脇のタブのことでも分かる。外でも変わっているの文は
// 名前を持たないので、アクティブなタブのことだけ知らせる（脇のタブは帯の印で見せる）。
void EditorController::tell_outside(AutosaveId tab, core::UiMessage message)
{
    const Document *const document = outside_document(tab);
    if (document == nullptr || !document->path.has_value())
    {
        return;
    }
    if (message == core::UiMessage::notice_outside_missing ||
        message == core::UiMessage::notice_outside_returned)
    {
        state_ =
            state_.with_command_message(ui_notice(message, {document->path.value().file_name()}));
        return;
    }
    if (state_.autosave_ids().at(state_.active_tab()) == tab)
    {
        state_ = state_.with_command_message(ui_notice(message));
    }
}
} // namespace nenenib::application
