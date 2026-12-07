// 外で書き換わったファイル（ADR 0202・段 1）。保存の前の確かめ（決定 6）と読み直し（決定 5）。
// 確かめは保存の入口の guarded_save の 1 か所で、FilePort::stamp を呼ぶのもここだけ（決定 9）。
#include "EditorController.hpp"

#include "DiskState.hpp"
#include "Document.hpp"
#include "DocumentByteLimit.hpp"
#include "DocumentReadFinished.hpp"
#include "DocumentReadRequest.hpp"
#include "EditBoundary.hpp"
#include "FileFailure.hpp"
#include "OutsideQuestion.hpp"
#include "ReloadSpan.hpp"
#include "SaveGuard.hpp"
#include "SaveIdentity.hpp"
#include "SavedText.hpp"
#include "Selection.hpp"
#include "UiMessage.hpp"
#include "VimLineMarks.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <variant>

namespace nenenib::application
{
bool EditorController::guarded_save(const SaveDocument &intent)
{
    const Document &document = state_.document();
    // 確かめるのは、今の文書のファイルへ書き、印を覚えていて、問いの答えでも `:w!` でもない保存
    // だけ（名前を付けて別のファイルへ・`:w 名前` は確かめない）。
    if (intent.guard == SaveGuard::overwrite || intent.identity != SaveIdentity::update_document ||
        !document.path.has_value() || !document.stamp.has_value() ||
        !ports_.files.same_file(document.path.value(), intent.path))
    {
        return true;
    }
    const auto stamp = ports_.files.stamp(intent.path);
    if (!stamp)
    {
        // 読めない（拒否など）は保存を続ける。今の失敗の道が書けなかった理由を知らせる。
        if (stamp.error() != FileFailure::not_found)
        {
            return true;
        }
        Document missing = document;
        missing.disk = DiskState::missing;
        state_ = state_.with_document(std::move(missing))
                     .with_outside_question(OutsideQuestion::missing);
        return false;
    }
    if (stamp.value() == document.stamp.value() && document.disk != DiskState::diverged)
    {
        return true;
    }
    return agreed_on_disk(intent.path, stamp.value());
}

bool EditorController::agreed_on_disk(const core::FilePath &path, FileStamp stamp)
{
    // 比べるのは呼んだスレッドで揃う大きさまで（決定 4・64 MiB を超えるファイルは読まずに聞く）。
    if (stamp.size <= core::outside_compare_bytes)
    {
        const auto disk = read_now(path);
        if (disk.has_value() && disk.value().has_value() && same_as_saved(disk.value().value()))
        {
            Document agreed = state_.document();
            agreed.stamp = stamp;
            agreed.disk = DiskState::agreed;
            state_ = state_.with_document(std::move(agreed));
            return true;
        }
    }
    state_ = state_.with_outside_question(OutsideQuestion::changed);
    return false;
}

bool EditorController::same_as_saved(const OpenedDocument &disk) const
{
    const Document &document = state_.document();
    if (disk.encoding != document.saved_encoding.value_or(document.encoding))
    {
        return false;
    }
    const std::string after = disk.text.text();
    const std::size_t position = state_.history().content_position();
    if (document.saved_position.has_value() && document.saved_position.value() == position)
    {
        return state_.text().text() == after;
    }
    const auto saved = saved_text_of(state_.text(), state_.history(), document.saved_position);
    return saved.has_value() && saved.value().text() == after;
}

std::optional<std::expected<OpenedDocument, FileFailure>>
EditorController::read_now(const core::FilePath &path)
{
    const std::uint64_t ticket = ++read_tickets_;
    auto outcome =
        ports_.reads.request(DocumentReadRequest{path, ticket, core::maximum_document_bytes});
    auto *finished =
        outcome.has_value() ? std::get_if<DocumentReadFinished>(&outcome.value()) : nullptr;
    if (finished == nullptr || finished->ticket != ticket)
    {
        ports_.reads.cancel(ticket);
        return std::nullopt;
    }
    return std::move(finished->document);
}

// 未保存の変更を捨てるかは ui が先に聞いている（`:e!` と F1 の操作・問いの答えは undo で戻せる）。
void EditorController::accept(const ReloadDocument & /*intent*/)
{
    const auto path = state_.document().path;
    if (!path.has_value())
    {
        reject(ui_notice(core::UiMessage::notice_reload_untitled));
        return;
    }
    auto read = read_now(path.value());
    if (!read.has_value())
    {
        // 64 MiB を超える（読みが裏へ回る）ファイルは段 3 で読み直せるようになる。鐘は鳴らさず
        // 1 行だけ知らせる（無題は Vim の E32 と同じく誤りで、上の reject のまま）。
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_reload_too_large));
        return;
    }
    if (!read.value())
    {
        fail(read.value().error());
        return;
    }
    reload_from(std::move(read.value()).value());
}

// 差分は頭と尻の共通の部分を除いた 1 区間で、replace の 1 回の編集（undo の 1 歩・言語サーバーへ
// 1 通・マークは区間の外ならずれるだけ）。当て方は整形の前例と同じく、置き換えてからキャレットを
// 置き直す。保存時点・文字コード・印は reloaded_document の 1 本で、本文の改行の形は読んだ本文の
// 形へ置き直す（どちらも undo に載せない）。
void EditorController::reload_from(OpenedDocument opened)
{
    const auto span =
        core::reload_span(state_.text().text(), opened.text.text(), state_.selection().caret);
    if (span.range.begin != span.range.end || !span.text.empty())
    {
        replace(span.range, span.text, core::EditBoundary::separate, core::VimLineMarks::shifted);
        move_caret_to(span.caret, core::SelectionAnchoring::collapse);
    }
    // 続く入力が読み直しの単位に混ざらない（保存の直後と同じ）。
    const auto history = state_.history().sealed();
    auto text = state_.text().line_ending() == opened.text.line_ending()
                    ? state_.text()
                    : state_.text().with_line_ending(opened.text.line_ending());
    auto document = reloaded_document(state_.document(), opened.encoding,
                                      history.content_position(), opened.stamp);
    state_ = state_.with_edit(std::move(text), state_.selection(), history, std::move(document));
    state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_reloaded));
}
} // namespace nenenib::application
