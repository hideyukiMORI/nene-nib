#include "EditorController.hpp"

#include "CommentToggle.hpp"
#include "CommentTokens.hpp"
#include "DocumentByteLimit.hpp"
#include "EditBoundary.hpp"
#include "EditMode.hpp"
#include "FormattedSpan.hpp"
#include "FormattingPieces.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "QuantityText.hpp"
#include "Selection.hpp"
#include "TextBuffer.hpp"
#include "UiMessage.hpp"
#include "VimBlockEdit.hpp"

#include <cstddef>
#include <span>
#include <utility>
#include <vector>

// 通常モードの行コメントの切り替え（#2150・ADR 0165 の追補 A3・A4）。付けるか外すかは core の
// comment_line_edits の 1 本（Vim の `gc` と同じ）で、ここは対象の行を決め、選択を写すだけ。
namespace nenenib::application
{
namespace
{
using CommentedLines = std::pair<core::LineNumber, core::LineNumber>;

// 対象の行（追補 A4-1）。キャレットの行か、選択の掛かる行の全部。選択の終わりが 2
// 行目以降の行頭なら その行は含めない（行を丸ごと選んだ形・VS Code と同じ）。
[[nodiscard]] CommentedLines commented_lines(const core::TextBuffer &text,
                                             const core::Selection &selection)
{
    const core::OffsetRange range = core::selection_range(selection);
    const core::LineNumber first = text.line_containing(range.begin);
    const core::LineNumber last = text.line_containing(range.end);
    const bool ends_at_line_start = core::has_selection(selection) && last.value > first.value &&
                                    range.end == text.line_start(last);
    return CommentedLines{first, ends_at_line_start ? core::LineNumber{last.value - 1} : last};
}

// 位置を編集に沿って写す（追補 A4-2）。編集は本文の順。前に入った字の分だけずらし、外した区間の中の
// 位置は区間の頭へ。ちょうど入れる位置にある位置は、後ろの端（trailing）だけ入れた字の後ろへ送る。
[[nodiscard]] core::Offset mapped_offset(core::Offset at, std::span<const core::VimBlockEdit> edits,
                                         bool trailing) noexcept
{
    std::size_t added = 0;
    std::size_t removed = 0;
    for (const core::VimBlockEdit &edit : edits)
    {
        const std::size_t begin = edit.range.begin.value;
        const std::size_t end = edit.range.end.value;
        const bool passes = at.value > begin || (at.value == begin && begin == end && trailing);
        if (!passes)
        {
            break;
        }
        if (at.value < end)
        {
            return core::Offset{begin + added - removed};
        }
        added += edit.utf8.size();
        removed += end - begin;
    }
    return core::Offset{at.value + added - removed};
}

// 選択を写した選択（追補 A4-2）。前の端は動かさない側、後ろの端と選択の無いキャレットは送る側。
// 錨とキャレットのどちらが前の端かは選択の向きで決まる（逆向きの選択ではキャレットが前の端・
// #2150 のレビュー m2）。
[[nodiscard]] core::Selection mapped_selection(const core::Selection &selection,
                                               std::span<const core::VimBlockEdit> edits) noexcept
{
    const bool anchor_leads = selection.anchor.value < selection.caret.value;
    const bool caret_trails = anchor_leads || !core::has_selection(selection);
    return core::Selection{mapped_offset(selection.anchor, edits, !anchor_leads),
                           mapped_offset(selection.caret, edits, caret_trails)};
}
} // namespace

void EditorController::accept(const ToggleComment &)
{
    // 変換中は IME の確定を待つ。入力行が開いていれば本文に触れない。Vim のモードは `gc`（追補
    // A4）。
    if (state_.composition().has_value() || command_line_active() ||
        state_.mode() != core::EditMode::ordinary)
    {
        return;
    }
    const auto tokens = core::comment_tokens(state_.language());
    if (!tokens.has_value())
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_comment_language));
        return;
    }
    const core::Selection before = state_.selection();
    const auto [first, last] = commented_lines(state_.text(), before);
    const std::vector<core::VimBlockEdit> edits =
        core::comment_line_edits(state_.text(), first, last, tokens.value());
    if (edits.empty())
    {
        return;
    }
    // 文書の上限（ADR 0165 の追補 A7）。判定は Vim の `gc` と同じ core の 1 本で、越えるなら本文を
    // 変えずに 1 行知らせる（通常モードの全件の置換と同じ流儀・入力行の確定ではないので鳴らさない・
    // ADR 0153）。
    if (!core::comment_edits_fit(state_.text(), edits, core::maximum_document_bytes))
    {
        state_ = state_.with_command_message(
            ui_notice(core::UiMessage::notice_comment_too_large,
                      {core::binary_size_text(core::maximum_document_bytes)}));
        return;
    }
    const core::Selection after = mapped_selection(before, edits);
    apply_edit_pieces(edits, after.caret, core::EditBoundary::separate);
    state_ = state_.with_selection(after);
    follow_caret();
}

void EditorController::apply_edit_pieces(const std::vector<core::VimBlockEdit> &edits,
                                         core::Offset caret, core::EditBoundary boundary)
{
    if (edits.empty())
    {
        move_caret_to(caret, core::SelectionAnchoring::collapse);
        return;
    }
    // 記号の文字列は改行を含まず、掴んだ文字（#2186）は本文のバイトのままなので、文書の改行の形へ
    // 直す所は無い（行の間のバイトは写すだけ）。
    core::FormattedSpan span{
        core::OffsetRange{edits.front().range.begin, edits.back().range.end}, {}, caret, edits};
    core::Offset at = span.range.begin;
    for (const core::VimBlockEdit &edit : edits)
    {
        span.text += state_.text().text_range(at, edit.range.begin);
        span.text += edit.utf8;
        at = edit.range.end;
    }
    const std::size_t before = state_.history().position();
    replace(span.range, span.text, boundary, FormattingPieces{span.pieces});
    remember_formatted_unit(before, span);
    move_caret_to(caret, core::SelectionAnchoring::collapse);
}
} // namespace nenenib::application
