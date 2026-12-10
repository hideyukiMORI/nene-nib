#include "EditorController.hpp"

#include "CancelTextDrag.hpp"
#include "CaretMove.hpp"
#include "CaretUnit.hpp"
#include "DisplayForm.hpp"
#include "DisplayInquiry.hpp"
#include "DocumentByteLimit.hpp"
#include "DragText.hpp"
#include "DropText.hpp"
#include "EditBoundary.hpp"
#include "EditMode.hpp"
#include "EditorFeature.hpp"
#include "EditsFit.hpp"
#include "FeatureCosts.hpp"
#include "GiantLineWindow.hpp"
#include "HoldText.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "PlaceCaret.hpp"
#include "PointText.hpp"
#include "PointerClicks.hpp"
#include "QuantityText.hpp"
#include "Selection.hpp"
#include "SelectionAnchoring.hpp"
#include "TextCaret.hpp"
#include "TextDropping.hpp"
#include "UiMessage.hpp"
#include "VisualTextView.hpp"

#include <optional>
#include <string>
#include <utility>

// 選んだ文字をマウスで掴んで動かす（#2186 の段 1・採用案 docs/design/2026-12-10-drag-selected-
// text.md）。掴む・動かす・落とす・やめるはここの 4 つの意図と状態 text_drag_ の 1 つで、ui
// は意図を 送り frame の印の欄を読むだけ（ARC-011）。落とす編集は core の text_dropped の 1
// 本で、行コメント と同じ apply_edits_per_piece が 1 回の置き換え（1 つの undo の単位）に畳む。OS
// のクリップボードと Vim のレジスタには触れない（ADR 0051 / 0134）。
namespace nenenib::application
{
std::optional<TextDragPhase> EditorController::text_drag_phase() const noexcept
{
    return text_drag_.transform([](const TextDrag &drag) { return drag.phase; });
}

// 掴めるのは通常モードの本文の選択だけ（仮の決め 1・7）。機能がオフ・変換中・全面プレビュー・
// 格子・表示の問いの間・押した点が巨大な行の窓・点の下の文字が選択の外なら掴まない。
std::optional<core::TextCaret> EditorController::grabbing_caret(const PointText &pointed)
{
    const core::Selection selection = state_.selection();
    if (!core::feature_enabled(state_.settings(), core::EditorFeature::drag_drop) ||
        state_.mode() != core::EditMode::ordinary || state_.composition().has_value() ||
        state_.full_preview() != nullptr || state_.display() != core::DisplayForm::text ||
        display_pending(state_.display_inquiry()) || !core::has_selection(selection))
    {
        return std::nullopt;
    }
    const auto caret = pointed_caret(pointed);
    if (!caret.has_value() ||
        giant_line_index(state_.text(), caret.value().position.line) != nullptr)
    {
        return std::nullopt;
    }
    auto view = visual_view();
    const auto under =
        pointed_character(view, caret.value(), pointed.x + settled_scroll().horizontal);
    // 測れなければ掴まずに今のクリックへ渡す（失敗の記録はクリックの道に任せる・レビュー n7）。
    if (!under)
    {
        return std::nullopt;
    }
    const core::OffsetRange range = core::selection_range(selection);
    if (under.value().value < range.begin.value || !(under.value().value < range.end.value))
    {
        return std::nullopt;
    }
    return caret;
}

void EditorController::accept(const HoldText &intent)
{
    text_drag_.reset();
    const auto caret = grabbing_caret(intent.pointed);
    if (!caret.has_value())
    {
        // 掴めなければ今のクリックと同じ 1 本（オフなら 1 つも変わらない・仮の決め 2）。
        accept(intent.pointed);
        return;
    }
    text_drag_ = TextDrag{TextDragPhase::held,
                          core::selection_range(state_.selection()),
                          caret.value(),
                          state_.autosave_ids().at(state_.active_tab()),
                          state_.history().revision(),
                          std::nullopt,
                          core::TextDropKind::move};
}

bool EditorController::text_drag_current() const
{
    if (!text_drag_.has_value())
    {
        return false;
    }
    const TextDrag &drag = text_drag_.value();
    return state_.mode() == core::EditMode::ordinary && !state_.composition().has_value() &&
           state_.full_preview() == nullptr && state_.display() == core::DisplayForm::text &&
           drag.document == state_.autosave_ids().at(state_.active_tab()) &&
           drag.revision == state_.history().revision() &&
           drag.grabbed == core::selection_range(state_.selection());
}

// 落とす位置は押しと同じ位置の解決（pointed_caret）を、クリックの正本 placed_caret に通した所
// （行の内容の中・コードポイントの境目・結合文字の列の先頭・#2186 のレビュー m1）。印も同じ値から
// 作る。巨大な行の窓の上には落とさない（仮の決め 7）。
std::optional<core::TextCaret> EditorController::drop_caret(const std::optional<PointText> &pointed)
{
    if (!pointed.has_value())
    {
        return std::nullopt;
    }
    const auto caret = pointed_caret(pointed.value());
    if (!caret.has_value() ||
        giant_line_index(state_.text(), caret.value().position.line) != nullptr)
    {
        return std::nullopt;
    }
    const core::Offset placed =
        core::placed_caret(state_.text(), caret.value().position, core::CaretUnit::ordinary);
    return core::TextCaret{state_.text().position_of(placed), caret.value().affinity};
}

void EditorController::accept(const DragText &intent)
{
    if (!text_drag_.has_value() || !text_drag_current())
    {
        text_drag_.reset();
        return;
    }
    TextDrag &drag = text_drag_.value();
    drag.phase = TextDragPhase::dragging;
    drag.drop = drop_caret(intent.pointed);
    drag.kind = intent.kind;
}

void EditorController::accept(const DropText &intent)
{
    if (!text_drag_.has_value())
    {
        return;
    }
    const TextDrag drag = text_drag_.value();
    const bool current = text_drag_current();
    text_drag_.reset();
    switch (drag.phase)
    {
    // 越えずに離した押しは今のクリック: 押した所へキャレットを置き、離した所まで伸ばす（仮の決め
    // 3）。
    case TextDragPhase::held:
        // 掴みかけの間に全面プレビューが開いていたら、掴みを終えるだけで本文に触れない（レビュー
        // n1）。
        if (state_.full_preview() != nullptr)
        {
            return;
        }
        accept(PlaceCaret{drag.press.position, core::SelectionAnchoring::collapse,
                          drag.press.affinity});
        if (intent.pointed.has_value())
        {
            accept(PointText{intent.pointed.value().x, intent.pointed.value().row,
                             core::SelectionAnchoring::extend, PointerClicks::single});
        }
        return;
    case TextDragPhase::dragging:
        break;
    }
    if (current)
    {
        drop_grabbed(drag, intent.pointed, intent.kind);
    }
}

// 選択の中か端・操作中の枠の外へ落としたら何も変えない（選択も残す・仮の決め 5・7）。落とした後は
// 落とした文字を選ぶ（仮の決め 4）。
void EditorController::drop_grabbed(const TextDrag &drag, const std::optional<PointText> &pointed,
                                    core::TextDropKind kind)
{
    const auto caret = drop_caret(pointed);
    if (!caret.has_value())
    {
        return;
    }
    const core::Offset drop = state_.text().offset_of(caret.value().position);
    const std::string moved = state_.text().text_range(drag.grabbed.begin, drag.grabbed.end);
    auto dropped = core::text_dropped(drag.grabbed, moved, drop, kind);
    if (!dropped.has_value())
    {
        return;
    }
    // 文書の上限は行コメントと同じ edits_fit の 1 本（増えるのは複写だけ）。越えるなら本文も選択も
    // 変えずに 1 行知らせる（入力行の確定ではないので鳴らさない・ADR 0153）。
    if (!core::edits_fit(state_.text(), dropped.value().pieces, core::maximum_document_bytes))
    {
        state_ = state_.with_command_message(
            ui_notice(core::UiMessage::notice_text_drop_too_large,
                      {core::binary_size_text(core::maximum_document_bytes)}));
        return;
    }
    const core::Selection after = dropped.value().selection;
    apply_edits_per_piece(std::move(dropped.value().pieces), after.caret,
                          core::EditBoundary::separate);
    state_ = state_.with_selection(after).with_caret_affinity(core::CaretAffinity::leading);
    follow_caret();
}

void EditorController::accept(const CancelTextDrag &)
{
    text_drag_.reset();
}

std::optional<TextDropView> EditorController::shown_text_drop() const
{
    if (!text_drag_.has_value() || !text_drag_current())
    {
        return std::nullopt;
    }
    const TextDrag &drag = text_drag_.value();
    if (drag.phase != TextDragPhase::dragging || !drag.drop.has_value())
    {
        return std::nullopt;
    }
    return TextDropView{drag.drop.value().position, drag.drop.value().affinity, drag.kind};
}
} // namespace nenenib::application
