// 補完の `completionItem/resolve`（#2270・ADR 0200 の 2026-12-16 の追補・段 R1 と R2 と、
// 2026-12-17 の追補・#2347）。
// rust-analyzer は未 import の名前の候補（flyimport）の `use` の行を resolve の答えにだけ入れる。
// 確定の時だけ頼み（A1）、答えを短く同期で待ち（B1・port の await_answer・時刻は adapter だけが
// 読む）、届いた `additionalTextEdits` を候補に持たせて #2266 の確定の道（通常モードは
// commit_completion_entry・Vim の INSERT は begin_vim_snippet）へそのまま渡す。時間切れは
// `$/cancelRequest` を送って本体だけ（知らせなし・C）。
// pyright と typescript-language-server は `documentation` を resolve の答えにだけ入れるので、面で
// 選んでいる行が落ち着いたら（CompletionNoteTick）その行だけを頼み、答えを待たずに受けて候補に
// 足す（説明の欄は frame を作る settle_completion_note が作り直す）。確定の時は、その答えが
// 既にあれば使い、同じ行の頼みが飛んでいればそれを今の予算で待つ（頼む口と読む口は 1 本）。
#include "EditorController.hpp"

#include "CompletionEdits.hpp"
#include "JsonParse.hpp"
#include "LanguageServerLink.hpp"
#include "LspAnswers.hpp"
#include "LspCompletionItem.hpp"
#include "LspIncoming.hpp"
#include "LspMessages.hpp"
#include "LspNoteContext.hpp"
#include "LspRequestKind.hpp"
#include "LspResponse.hpp"
#include "LspTextEdit.hpp"
#include "PendingLspRequest.hpp"
#include "ServerAbilities.hpp"
#include "VimState.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
namespace
{
// resolve の答え → 項目。誤りの答え・null・label の無い答えは値なし。
[[nodiscard]] std::optional<core::LspCompletionItem>
resolved_item_of(const core::LspResponse &response)
{
    return response.result.has_value() ? core::lsp_resolved_item(response.result.value())
                                       : std::nullopt;
}

// resolve の答えの本文 → 追加の編集。読めない本文・誤りの答え・崩れた形は空（本体だけ）。
[[nodiscard]] std::vector<core::LspTextEdit> resolved_edits(std::string_view body)
{
    const auto value = core::parse_json(body);
    if (!value.has_value())
    {
        return {};
    }
    const auto incoming = core::lsp_incoming(value.value());
    const auto *response =
        incoming.has_value() ? std::get_if<core::LspResponse>(&incoming.value()) : nullptr;
    auto item = response != nullptr ? resolved_item_of(*response) : std::nullopt;
    return item.has_value() ? std::move(item.value().additional_edits)
                            : std::vector<core::LspTextEdit>{};
}

[[nodiscard]] bool note_request(const PendingLspRequest &request) noexcept
{
    return request.kind == LspRequestKind::completion_resolve &&
           std::holds_alternative<LspNoteContext>(request.context);
}

// 説明の resolve の項目が keep か（keep が nullptr ならどれも残さない）。
[[nodiscard]] bool kept_note(const PendingLspRequest &request, const core::JsonValue *keep) noexcept
{
    const auto *note = std::get_if<LspNoteContext>(&request.context);
    return keep != nullptr && note != nullptr && note->item.get() == keep;
}

// 説明の resolve の答え item（値なしは誤り・読めない答え）を候補 entry に足す。最初の答えに無かった
// `documentation` と `detail`、edits（スイッチ autoimport）なら空の追加の編集。答えても失敗しても
// resolve_item を外す（同じ行を頼み直さない）。
void note_answered(core::CompletionEntry &entry, const std::optional<core::LspCompletionItem> &item,
                   bool edits)
{
    entry.resolve_item = nullptr;
    if (!item.has_value())
    {
        return;
    }
    if (entry.documentation.text.empty())
    {
        entry.documentation = item.value().documentation;
    }
    if (entry.detail.empty())
    {
        entry.detail = item.value().detail;
    }
    if (edits && entry.additional_edits.empty())
    {
        entry.additional_edits = item.value().additional_edits;
    }
}

// 説明を頼む行: `data` を持ち（resolve_item・答えか失敗を受けたら外れる）、説明がまだ無い。
[[nodiscard]] bool note_wanted(const core::CompletionEntry &entry) noexcept
{
    return entry.resolve_item != nullptr && entry.documentation.text.empty();
}
} // namespace

// 確定の時の resolve（文脈なし）が答えを待つ列に残っているか。説明の resolve（LspNoteContext）は
// 数えない（確定の入口で同じ行なら待ち、違う行なら取り消す）。
bool EditorController::resolve_overdue(LanguageServerSlot slot) const
{
    const auto &pending = language_servers_.links.at(slot_index(slot)).pending;
    return std::ranges::any_of(
        pending, [](const PendingLspRequest &request)
        { return request.kind == LspRequestKind::completion_resolve && !note_request(request); });
}

// 頼むのは、スイッチ autoimport がオンで、候補が `data` を持ち（resolve_item）追加の編集を持た
// ず、アクティブな文書を開いた席が running で、その席に時間切れの後の resolve が残っていない
// ときだけ（サーバーの `resolveProvider` は見ない: rust-analyzer は `additionalTextEdits` だけを
// 名乗る client に false を返すが resolve に答える）。時間切れなら要求は答えを待つ列に残し、遅れた
// 答え（取り消しの答えを含む）か古さか席の止まりで下りるまで、その席では頼まない（止まった子で
// 確定のたびに待たない）。子の終わりは取り消しを送らない（列は止まりで空になる）。
// 選んだ時の説明の resolve（#2347）が答えを受けた候補は resolve_item が外れていて頼まない（追加
// の編集は答えから候補に移してある）。同じ候補の説明の resolve が飛んでいれば新しく頼まずその答えを
// 同じ予算で待ち（時間切れなら確定の時の resolve と同じに列に残す）、違う候補のものは取り消す。
core::CompletionEntry EditorController::resolved_entry(core::CompletionEntry entry)
{
    if (entry.resolve_item == nullptr || !entry.additional_edits.empty() || !auto_import_on())
    {
        return entry;
    }
    cancel_note_resolve(entry.resolve_item.get());
    const auto slot = requestable_slot(&ServerAbilities::completion);
    const auto id =
        slot.has_value() ? commit_resolve_id(slot.value(), entry.resolve_item) : std::nullopt;
    if (!slot.has_value() || !id.has_value())
    {
        return entry;
    }
    const auto body =
        ports_.language_server.await_answer(slot.value(), id.value(), completion_resolve_budget);
    if (!body.has_value())
    {
        if (body.error() == AnswerWaitFailure::timed_out)
        {
            resolve_timed_out(slot.value(), id.value());
        }
        return entry;
    }
    std::erase_if(link_of(slot.value()).pending,
                  [&id](const PendingLspRequest &request) { return request.id == id.value(); });
    entry.additional_edits = resolved_edits(body.value());
    return entry;
}

// 確定で待つ resolve の id。同じ項目の説明の resolve が飛んでいればその id（新しく頼まない）、
// 確定の時の resolve が列に残っていれば値なし（頼まない）、ほかは項目を送ってその id。
std::optional<std::int64_t>
EditorController::commit_resolve_id(LanguageServerSlot slot,
                                    const std::shared_ptr<const core::JsonValue> &item)
{
    const auto flying = note_resolve_flying(slot, item.get());
    if (flying.has_value() || resolve_overdue(slot))
    {
        return flying;
    }
    const std::int64_t id = language_servers_.next_id;
    send_lsp_request(slot, LspRequestKind::completion_resolve, *item);
    return id;
}

// 確定の待ちの時間切れ。取り消しを送り、要求は列に残して、説明の resolve だったものも文脈を外して
// 確定の時の resolve と同じに数える（遅れた答えか古さまでその席では頼まない・resolve_overdue）。
void EditorController::resolve_timed_out(LanguageServerSlot slot, std::int64_t id)
{
    send_lsp_cancel(slot, id);
    for (PendingLspRequest &request : link_of(slot).pending)
    {
        if (request.id == id)
        {
            request.context = PendingLspContext{};
        }
    }
}

// Vim の INSERT の確定（段 R2）。頼む条件・予算・時間切れは通常モードと同じ
// resolved_entry の 1 本。再生の中（`@a` `.`）は頼まず待たない（再生は追加の編集を
// 当てない・#2266 の限界）。矩形の INSERT も頼まない（landing_edit_plan が当てない）。
// 録画中は当てるが、届いた字を消す・置き換える編集は外して本体だけを入れる（再生は追加の編集を当てない）。前から分かっている消す編集の行は
// choose_auto_vim_row の lands が確定そのものを断るのと違い、ここは確定の後なので編集だけを外す。
core::CompletionEntry EditorController::vim_resolved_entry(core::CompletionEntry entry)
{
    const core::VimState &vim = state_.vim();
    if (entry.resolve_item == nullptr || !entry.additional_edits.empty() ||
        replay_depth_.has_value() || vim.block_insert.has_value())
    {
        return entry;
    }
    entry = resolved_entry(std::move(entry));
    if (state_.vim().macro_recording.has_value() && core::edits_remove_text(entry.additional_edits))
    {
        entry.additional_edits.clear();
    }
    return entry;
}

// 席 slot で飛んでいる説明の resolve のうち、項目が item のものの id（無ければ値なし）。
std::optional<std::int64_t> EditorController::note_resolve_flying(LanguageServerSlot slot,
                                                                  const core::JsonValue *item) const
{
    const auto &pending = language_servers_.links.at(slot_index(slot)).pending;
    const auto found = std::ranges::find_if(
        pending,
        [item](const PendingLspRequest &request)
        {
            return note_request(request) &&
                   std::get<LspNoteContext>(request.context).item.get() == item;
        });
    return found != pending.end() ? std::optional{found->id} : std::nullopt;
}

// 飛んでいる説明の resolve を取り消して答えを待つ列から外す。項目が keep のものは残す（nullptr
// なら全部）。遅れた答えは列に無いので receive_lsp が捨てる。
void EditorController::cancel_note_resolve(const core::JsonValue *keep)
{
    const auto cancelled = [keep](const PendingLspRequest &request)
    { return note_request(request) && !kept_note(request, keep); };
    for (const LanguageServerSlot slot : language_server_slots)
    {
        auto &pending = link_of(slot).pending;
        for (const PendingLspRequest &request : pending | std::views::filter(cancelled))
        {
            send_lsp_cancel(slot, request.id);
        }
        std::erase_if(pending, cancelled);
    }
}

// 意図の出口（いちばん外の意図だけ・中の意図の出口では比べない）。選んでいる行（面の通し番号と
// 項目の JSON）が前の意図の出口と違えば、ほかの行の頼みを取り消し、説明を頼む行なら落ち着きの
// 待ちを張り直し、頼まない行で待ちを張っていれば外す。面が閉じた・選んでいない行も「違う行」。
void EditorController::settle_note_wait()
{
    if (intent_depth_ != 1)
    {
        return;
    }
    const core::CompletionEntry *chosen = chosen_completion_entry();
    std::pair<std::uint64_t, std::shared_ptr<const core::JsonValue>> seen{};
    if (chosen != nullptr && completion_.has_value())
    {
        seen = {completion_.value().id, chosen->resolve_item};
    }
    if (seen == completion_note_seen_)
    {
        return;
    }
    completion_note_seen_ = std::move(seen);
    cancel_note_resolve(completion_note_seen_.second.get());
    const bool wanted = chosen != nullptr && note_wanted(*chosen);
    if (wanted || completion_note_armed_)
    {
        completion_note_timer_ = wanted ? CompletionNoteTimer::start : CompletionNoteTimer::stop;
        completion_note_armed_ = wanted;
    }
}

// 落ち着いた合図（#2347）。そのとき選んでいる行がまだ説明を頼む行で、席が running で、確定の時の
// resolve が残っておらず、説明の resolve が 1 つも飛んでいなければ、その行だけを頼む（答えは
// 待たない・見えるものは変わらないので描き直さない）。
void EditorController::accept(const CompletionNoteTick &)
{
    repaint_ = false;
    completion_note_armed_ = false;
    const core::CompletionEntry *chosen = chosen_completion_entry();
    if (chosen == nullptr || !note_wanted(*chosen) || !completion_.has_value())
    {
        return;
    }
    const auto slot = requestable_slot(&ServerAbilities::completion);
    if (!slot.has_value() || resolve_overdue(slot.value()) ||
        std::ranges::any_of(language_server_slots, [this](LanguageServerSlot each)
                            { return std::ranges::any_of(link_of(each).pending, note_request); }))
    {
        return;
    }
    send_lsp_request(
        slot.value(), LspRequestKind::completion_resolve, *chosen->resolve_item,
        LspNoteContext{.session = completion_.value().id, .item = chosen->resolve_item});
}

// 説明の resolve の答え（#2347）。同じ面の、同じ項目の JSON を持つ候補（LSP の列と面の列の両方）
// にだけ足す: 最初の答えに無かった `documentation` と `detail`、スイッチ autoimport がオンなら
// 追加の編集（確定で使う）。答えても失敗しても resolve_item を外し、面が開いている間は同じ行を
// 頼み直さない（確定でも頼まない）。面の幅（detailed）・行・選びは動かさない。
void EditorController::take_completion_note(const PendingLspRequest &request,
                                            const core::LspResponse &response)
{
    const auto *note = std::get_if<LspNoteContext>(&request.context);
    if (note == nullptr || !completion_.has_value() || completion_.value().id != note->session)
    {
        return;
    }
    const auto item = resolved_item_of(response);
    const bool edits = auto_import_on();
    const auto settle = [&note, &item, edits](core::CompletionEntry &entry)
    {
        if (entry.resolve_item == note->item)
        {
            note_answered(entry, item, edits);
        }
    };
    CompletionSession &session = completion_.value();
    std::ranges::for_each(session.server, settle);
    std::ranges::for_each(session.entries, settle);
}
} // namespace nenenib::application
