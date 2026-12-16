// 補完の確定の `completionItem/resolve`（#2270・ADR 0200 の 2026-12-16 の追補・段 R1 と R2）。
// rust-analyzer は未 import の名前の候補（flyimport）の `use` の行を resolve の答えにだけ入れる。
// 確定の時だけ頼み（A1）、答えを短く同期で待ち（B1・port の await_answer・時刻は adapter だけが
// 読む）、届いた `additionalTextEdits` を候補に持たせて #2266 の確定の道（通常モードは
// commit_completion_entry・Vim の INSERT は begin_vim_snippet）へそのまま渡す。時間切れは
// `$/cancelRequest` を送って本体だけ（知らせなし・C）。
#include "EditorController.hpp"

#include "CompletionEdits.hpp"
#include "JsonParse.hpp"
#include "LanguageServerLink.hpp"
#include "LspAnswers.hpp"
#include "LspIncoming.hpp"
#include "LspMessages.hpp"
#include "LspRequestKind.hpp"
#include "LspResponse.hpp"
#include "LspTextEdit.hpp"
#include "PendingLspRequest.hpp"
#include "ServerAbilities.hpp"
#include "VimState.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
namespace
{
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
    if (response == nullptr || !response->result.has_value())
    {
        return {};
    }
    return core::lsp_resolved_additional_edits(response->result.value());
}
} // namespace

bool EditorController::resolve_overdue(LanguageServerSlot slot) const
{
    const auto &pending = language_servers_.links.at(slot_index(slot)).pending;
    return std::ranges::any_of(pending, [](const PendingLspRequest &request)
                               { return request.kind == LspRequestKind::completion_resolve; });
}

// 頼むのは、スイッチ autoimport がオンで、候補が `data` を持ち（resolve_item）追加の編集を持た
// ず、アクティブな文書を開いた席が running で、その席に時間切れの後の resolve が残っていない
// ときだけ（サーバーの `resolveProvider` は見ない: rust-analyzer は `additionalTextEdits` だけを
// 名乗る client に false を返すが resolve に答える）。時間切れなら要求は答えを待つ列に残し、遅れた
// 答え（取り消しの答えを含む）か古さか席の止まりで下りるまで、その席では頼まない（止まった子で
// 確定のたびに待たない）。子の終わりは取り消しを送らない（列は止まりで空になる）。
core::CompletionEntry EditorController::resolved_entry(core::CompletionEntry entry)
{
    if (entry.resolve_item == nullptr || !entry.additional_edits.empty() || !auto_import_on())
    {
        return entry;
    }
    const auto slot = requestable_slot(&ServerAbilities::completion);
    if (!slot.has_value() || resolve_overdue(slot.value()))
    {
        return entry;
    }
    const std::int64_t id = language_servers_.next_id;
    send_lsp_request(slot.value(), LspRequestKind::completion_resolve, *entry.resolve_item);
    const auto body =
        ports_.language_server.await_answer(slot.value(), id, completion_resolve_budget);
    if (!body.has_value())
    {
        if (body.error() == AnswerWaitFailure::timed_out)
        {
            send_lsp_cancel(slot.value(), id);
        }
        return entry;
    }
    std::erase_if(link_of(slot.value()).pending,
                  [id](const PendingLspRequest &request) { return request.id == id; });
    entry.additional_edits = resolved_edits(body.value());
    return entry;
}

// Vim の INSERT の確定（段 R2）。頼む条件・予算・時間切れは通常モードと同じ resolved_entry の 1 本。
// 再生の中（`@a` `.`）は頼まず待たない（再生は追加の編集を当てない・#2266 の限界）。矩形の INSERT
// も頼まない（landing_edit_plan が当てない）。録画中は当てるが、字を消す・置き換える編集は当てない
// （再生で本体だけが入ると受け手の残った壊れた本文になる・choose_auto_vim_row の lands と同じ読み）。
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

std::optional<std::pair<core::Offset, core::CompletionEntry>> EditorController::vim_resolved_choice(
    std::optional<std::pair<core::Offset, core::CompletionEntry>> choice)
{
    if (choice.has_value())
    {
        choice.value().second = vim_resolved_entry(std::move(choice.value().second));
    }
    return choice;
}
} // namespace nenenib::application
