// 外で書き換わったファイル（ADR 0202・段 1）。保存の前の確かめ（決定 6）と読み直し（決定 5）。
// 保存の前の確かめは入口の guarded_save の 1 か所。FilePort::stamp を呼ぶ道は、ここのほかに
// 追補 5（#2251）の 2 つ（分ける前の refused_before_split・木の `a` の agree_created_file）と、
// すべてのタブを書く道の outside_change_now と、`:e {名前}` の面の new_file_choice（#2538）と、
// 自動退避から戻すときの restored_disk（#2533）。
#include "EditorController.hpp"
#include "EditorControllerDetail.hpp"

#include "AutosaveId.hpp"
#include "DiskState.hpp"
#include "DisplayInquiryCause.hpp"
#include "Document.hpp"
#include "DocumentByteLimit.hpp"
#include "DocumentReadFinished.hpp"
#include "DocumentReadRequest.hpp"
#include "EditBoundary.hpp"
#include "FileFailure.hpp"
#include "LineEnding.hpp"
#include "LineEndingConversion.hpp"
#include "OpenFailureReply.hpp"
#include "OutsideChange.hpp"
#include "OutsideQuestion.hpp"
#include "ReloadSpan.hpp"
#include "ReloadedBytes.hpp"
#include "SaveGuard.hpp"
#include "SaveIdentity.hpp"
#include "SaveState.hpp"
#include "SavedText.hpp"
#include "Selection.hpp"
#include "TabMissReason.hpp"
#include "UiMessage.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <variant>

namespace nenenib::application
{
// 比べる相手は「保存したら書かれる形」: 保存時点の本文を保存時点の改行の形へ写した物（写し方は
// encoded_parts と同じ line_endings_converted の 1 本・#2166 のレビュー m2）。
bool detail::matches_saved(const OpenedDocument &disk, const core::TextBuffer &text,
                           const core::EditHistory &history, const Document &document)
{
    if (disk.encoding != document.saved_encoding.value_or(document.encoding))
    {
        return false;
    }
    const core::LineEnding body = text.line_ending();
    const core::LineEnding written =
        document.saved_line_ending.value_or(save_line_ending_of(document, body));
    const auto as_written = [body, written](const core::TextBuffer &buffer)
    {
        return written == body ? buffer.text()
                               : core::line_endings_converted(buffer.text(), written);
    };
    const std::string after = disk.text.text();
    const std::size_t position = history.content_position();
    if (document.saved_position.has_value() && document.saved_position.value() == position)
    {
        return as_written(text) == after;
    }
    const auto saved = saved_text_of(text, history, document.saved_position);
    return saved.has_value() && as_written(saved.value()) == after;
}
using detail::matches_saved;
using detail::new_file_line;

// 確かめるのは、今の文書のファイルへ書き、印を覚えているか 1 度も書いていない文書で、問いの答えでも
// `:w!` でもない保存だけ（名前を付けて別のファイルへ・`:w 名前` は確かめない）。
bool EditorController::checks_outside(const SaveDocument &intent) const
{
    const Document &document = state_.document();
    return intent.guard != SaveGuard::overwrite &&
           intent.identity == SaveIdentity::update_document && document.path.has_value() &&
           (document.stamp.has_value() || document.disk == DiskState::unwritten) &&
           ports_.files.same_file(document.path.value(), intent.path);
}

// 無ければ書く。外で先に出来ていたら、中身を比べずに聞く（#2251・Vim の E13）。
bool EditorController::guarded_first_write(const SaveDocument &intent)
{
    if (!ports_.files.stamp(intent.path).has_value())
    {
        return true;
    }
    ask_outside(OutsideChange::created, intent);
    return false;
}

bool EditorController::guarded_save(const SaveDocument &intent)
{
    if (!checks_outside(intent))
    {
        return true;
    }
    const Document &document = state_.document();
    if (document.disk == DiskState::unwritten)
    {
        return guarded_first_write(intent);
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
        state_ = state_.with_document(std::move(missing));
        ask_outside(OutsideChange::missing, intent);
        return false;
    }
    if (stamp.value() == document.stamp.value() && document.disk != DiskState::diverged)
    {
        return true;
    }
    if (agreed_on_disk(intent.path, stamp.value()))
    {
        return true;
    }
    ask_outside(OutsideChange::changed, intent);
    return false;
}

// 問いは立てた文書と止めた保存を運ぶ（#2166 のレビュー m1）。再生（マクロ・map・`.`）の中なら
// Ex の失敗と同じく断りの数を進めて残りの鍵を打ち切る（`:w<CR>gt` の `gt` を走らせない）。
void EditorController::ask_outside(OutsideChange change, const SaveDocument &intent)
{
    state_ = state_.with_outside_question(
        OutsideQuestion{change, state_.autosave_ids().at(state_.active_tab()), intent});
    ++refusals_;
}

// 問いの答え（answering）が、問いを立てた文書と違う文書に届いた（間にタブが替わった）。何もせず
// 1 行知らせる（#2166 のレビュー m1）。
bool EditorController::answers_other_tab(const std::optional<AutosaveId> &answering)
{
    if (!answering.has_value() ||
        answering.value() == state_.autosave_ids().at(state_.active_tab()))
    {
        return false;
    }
    state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_outside_tab_changed));
    return true;
}

bool EditorController::agreed_on_disk(const core::FilePath &path, FileStamp stamp)
{
    const auto disk = compared_disk(path, stamp);
    if (!disk.has_value() ||
        !matches_saved(disk.value(), state_.text(), state_.history(), state_.document()))
    {
        return false;
    }
    Document agreed = state_.document();
    agreed.stamp = stamp;
    agreed.disk = DiskState::agreed;
    state_ = state_.with_document(std::move(agreed));
    return true;
}

// 比べるのは呼んだスレッドで揃う大きさまで（決定 4・64 MiB を超えるファイルは読まずに聞く）。
std::optional<OpenedDocument> EditorController::compared_disk(const core::FilePath &path,
                                                              FileStamp stamp)
{
    if (stamp.size > core::outside_compare_bytes)
    {
        return std::nullopt;
    }
    auto disk = read_now(path);
    if (!disk.has_value() || !disk.value().has_value())
    {
        return std::nullopt;
    }
    return std::move(disk.value()).value();
}

bool EditorController::same_as_saved(const OpenedDocument &disk) const
{
    return matches_saved(disk, state_.text(), state_.history(), state_.document());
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
void EditorController::accept(const ReloadDocument &intent)
{
    if (intent.answering.has_value())
    {
        answer_miss_ = std::nullopt;
    }
    if (answers_other_tab(intent.answering))
    {
        return;
    }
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
        answer_miss_ = intent.answering.has_value() ? std::optional{TabMissReason::reload_too_large}
                                                    : std::nullopt;
        return;
    }
    if (!read.value())
    {
        fail_reload(path.value(), read.value().error(), intent.answering.has_value());
        return;
    }
    reload_from(std::move(read.value()).value(), DisplayInquiryCause::reload);
}

void EditorController::fail_reload(const core::FilePath &path, FileFailure failure, bool answering)
{
    if (failure == FileFailure::not_found && state_.document().disk == DiskState::unwritten)
    {
        empty_unwritten(path);
        return;
    }
    // 読めなかった理由は、すべてのタブを書く続きの文にも使う（#2202 のレビュー 3）。
    answer_miss_ = answering ? std::optional{TabMissReason::reload_unread} : std::nullopt;
    fail(failure);
}

// まだ 1 度も書いていない文書の `:e!` は空に戻す（Vim と同じ・#2251）。当て方は読み直しの 1 本で、
// undo の 1 歩で戻せる。
void EditorController::empty_unwritten(const core::FilePath &path)
{
    reload_from(OpenedDocument{core::TextBuffer::empty(), state_.document().encoding},
                DisplayInquiryCause::reload);
    Document emptied = state_.document();
    emptied.disk = DiskState::unwritten;
    state_ = state_.with_document(std::move(emptied)).with_command_message(new_file_line(path));
}

void EditorController::adopt_landing(OpenedDocument opened)
{
    const bool empty = opened.text.size_bytes() == 0;
    const auto told = state_.command_message();
    state_ = state_.with_composition(std::nullopt);
    reload_from(std::move(opened), DisplayInquiryCause::reload);
    if (empty)
    {
        // 戻す物が無いので、読み直しの知らせは出さない。
        state_ = state_.with_command_message(told);
    }
}

void EditorController::settle_unwritten_landing(AutosaveId landed)
{
    const Document &document = state_.document();
    if (document.disk != DiskState::unwritten || !document.path.has_value() ||
        state_.autosave_ids().at(state_.active_tab()) != landed)
    {
        return;
    }
    const core::FilePath path = document.path.value();
    if (save_state_of(document, state_.history().content_position()) != core::SaveState::saved)
    {
        if (ports_.files.stamp(path).has_value())
        {
            state_ = state_.with_command_message(
                ui_notice(core::UiMessage::notice_outside_created, {path.file_name()}));
        }
        return;
    }
    auto read = read_now(path);
    if (!read.has_value())
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_reload_too_large));
        return;
    }
    if (read.value().has_value())
    {
        adopt_landing(std::move(read.value()).value());
        return;
    }
    if (read.value().error() != FileFailure::not_found)
    {
        answer_unopened(path, read.value().error(), OpenFailureReply::notice);
    }
}

// 差分は頭と尻の共通の部分を除いた 1 区間で、replace の 1 回の編集（undo の 1 歩・言語サーバーへ
// 1 通・マークは区間の外ならずれるだけ）。当て方は整形の前例と同じく、置き換えてからキャレットを
// 置き直す。replace は ReloadedBytes で読んだバイトの通りに当て（Vim の eol
// の足し引きを通さない）、 eol の旗と本文の改行の形は読んだ本文から決め直す（どちらも undo
// に載せない・2026-12-07 の追補 2）。保存時点・文字コード・印は reloaded_document の 1
// 本で、当てた後の本文が読んだ本文と
// バイトで同じときだけ置く（違えば未保存のまま・印は古いままで、次の保存がもう一度聞く）。
// 開いたときの仕上げ（段の幅の推し当て・巨大な行の問い）もここで付ける（追補 6・#2537）。
// 知らせは cause（使う人が頼んだか、聞かずか）が決める（追補 8・#2554）。
void EditorController::reload_from(OpenedDocument opened, DisplayInquiryCause cause)
{
    leave_visual_for_formatting();
    const auto span =
        core::reload_span(state_.text().text(), opened.text.text(), state_.selection().caret);
    if (span.range.begin != span.range.end || !span.text.empty())
    {
        replace(span.range, span.text, core::EditBoundary::separate, ReloadedBytes{});
        move_caret_to(span.caret, core::SelectionAnchoring::collapse);
    }
    // 続く入力が読み直しの単位に混ざらない（保存の直後と同じ）。
    const auto history = state_.history().sealed();
    auto text = state_.text().line_ending() == opened.text.line_ending()
                    ? state_.text()
                    : state_.text().with_line_ending(opened.text.line_ending());
    const bool exact = text.text() == opened.text.text();
    auto document = reloaded_as(exact ? reloaded_document(state_.document(), opened.encoding,
                                                          history.content_position(), opened.stamp)
                                      : state_.document(),
                                opened.identity);
    document.indent_unit = guessed_unit_of(document.path, text);
    state_ = state_.with_edit(std::move(text), state_.selection(), history, std::move(document))
                 .with_vim_end_of_line_redecided();
    // 再生の前の単位を戻した後の読み直しも、保存と同じく保存時点を確かでないと覚える（#1672）。
    replay_save_unsure_ = replay_undone_;
    if (const auto told = reload_notice_of(cause); told.has_value())
    {
        state_ = state_.with_command_message(ui_notice(told.value()));
    }
    rejudge_display(cause);
}
} // namespace nenenib::application
