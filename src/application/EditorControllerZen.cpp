// Zen（ADR 0208）。状態は controller の zen_ の 1 つで、設定にもセッションにも保存しない。隠す物の
// 値（木・ミニマップ・割り）は変えず、読む口（explorer_view / explorer_width / explorer_focused・
// minimap_shown・add_other_pane）が「出ていない」と答える。Esc を 2 回で出る数えは意図の入口の 1
// か所 （apply が zen_ のときだけ note_zen_escape を呼ぶ）。
#include "EditorController.hpp"

#include "CharacterCount.hpp"
#include "EditorControllerDetail.hpp"
#include "EditorOperation.hpp"
#include "VimSpecialKey.hpp"

#include <cstddef>
#include <optional>
#include <utility>
#include <variant>

namespace nenenib::application
{
namespace
{
// Esc の鍵か。
[[nodiscard]] bool escape_key(const core::VimKey &key) noexcept
{
    const auto *special = std::get_if<core::VimSpecialKey>(&key);
    return special != nullptr && *special == core::VimSpecialKey::escape;
}

// engine が次の鍵を待っていない NORMAL か（回数・オペレータ・1 鍵の引数・選んだレジスタ・
// イージーモーション）。
[[nodiscard]] bool resting_normal(const core::VimState &vim) noexcept
{
    return vim.mode == core::VimMode::normal && !vim.count.has_value() &&
           !vim.pending.has_value() && !vim.input_wait.has_value() &&
           !vim.selected_register.has_value() && !vim.register_count.has_value() &&
           !vim.easy_motion.has_value();
}
} // namespace

core::ZenMode EditorController::zen() const noexcept
{
    return zen_;
}

void EditorController::hold_zen_escape(bool repeated) noexcept
{
    zen_escape_repeated_ = repeated;
}

void EditorController::accept(const ToggleZen &)
{
    zen_escapes_ = 0;
    switch (zen_)
    {
    case core::ZenMode::off:
        zen_ = core::ZenMode::on;
        // 見えない木に鍵を渡さない。木が開いているかは変えない（決定 3）。
        focus_explorer(false);
        return;
    case core::ZenMode::on:
        zen_ = core::ZenMode::off;
        return;
    }
}

// 数える Esc の 2 回目で出る（決定 7）。合図は数を保ち、ほかの使う人の操作は数え直す。時計は
// 読まない。operation_request は begin_intent の後に立てるので、この意図の配達に載る。
void EditorController::note_zen_escape(const EditorIntent &intent)
{
    // 押し続けの連打の Esc は数を保つ（数えず、数え直しもしない）。
    if (detail::not_user_operation(intent) || std::exchange(zen_escape_repeated_, false))
    {
        return;
    }
    if (!quiet_escape(intent))
    {
        zen_escapes_ = 0;
        return;
    }
    ++zen_escapes_;
    if (zen_escapes_ < 2)
    {
        return;
    }
    zen_escapes_ = 0;
    state_ = state_.with_operation_request(core::EditorOperation::toggle_zen);
}

// 受ける前の状態で、Esc が何もしない（閉じる面も選択も待ちも無い）か。全面プレビューの Esc は
// プレビューをやめ、補完の面の Esc は面を閉じるので数えない。
bool EditorController::quiet_escape(const EditorIntent &intent) const
{
    if (state_.full_preview() != nullptr || state_.command_input().has_value() ||
        (completion_.has_value() && shows(completion_.value())))
    {
        return false;
    }
    if (const auto *press = std::get_if<VimKeyPress>(&intent); press != nullptr)
    {
        return escape_key(press->key) && state_.mode() == core::EditMode::vim &&
               state_.key_map_pending().empty() && resting_normal(state_.vim());
    }
    if (std::holds_alternative<CancelSelection>(intent))
    {
        return state_.mode() == core::EditMode::ordinary && !snippet_.has_value() &&
               !signature_tip_.has_value() && state_.selection().anchor == state_.selection().caret;
    }
    return false;
}

std::optional<std::size_t> EditorController::zen_characters()
{
    if (zen_ == core::ZenMode::off)
    {
        return std::nullopt;
    }
    const AutosaveId document = state_.autosave_ids().at(state_.active_tab());
    const std::size_t revision = state_.history().revision();
    if (!zen_count_.has_value() || !(zen_count_.value().document == document) ||
        zen_count_.value().revision != revision)
    {
        zen_count_ =
            ZenCharacterCount{document, revision, core::document_character_count(state_.text())};
    }
    return zen_count_.value().count;
}
} // namespace nenenib::application
