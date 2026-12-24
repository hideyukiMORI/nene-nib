// F1 の操作「字下げを空白にする」「字下げを Tab にする」（#2231・ADR 0196 の 2026-12-09 の追補）。
// 作り直しは core の indent_reform_edits の 1 本で、ここは行の選び方・字下げの幅・写し方・知らせ
// だけを決める。Vim の `:retab` は engine の道（VimStepRetab.cpp）で、ここを通らない。
#include "EditorController.hpp"

#include "DocumentByteLimit.hpp"
#include "EditBoundary.hpp"
#include "EditMode.hpp"
#include "IndentReform.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "QuantityText.hpp"
#include "Retab.hpp"
#include "Selection.hpp"
#include "UiMessage.hpp"
#include "VimBlockEdit.hpp"
#include "VimIndent.hpp"
#include "VimMode.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::application
{
namespace
{
// 編集の列（上から・重ならない）を写した後の本文で、at が来る位置。字下げの中（頭を除く）にあった
// 位置は作り直した字下げの終わりへ寄せる（字下げの頭と字下げの後ろの位置はそのまま動く）。
[[nodiscard]] core::Offset retabbed_offset(std::span<const core::VimBlockEdit> edits,
                                           core::Offset at) noexcept
{
    std::size_t added = 0;
    std::size_t removed = 0;
    for (const core::VimBlockEdit &edit : edits)
    {
        if (edit.range.begin.value >= at.value)
        {
            break;
        }
        if (edit.range.end.value > at.value)
        {
            return core::Offset{edit.range.begin.value + added - removed + edit.utf8.size()};
        }
        added += edit.utf8.size();
        removed += edit.range.end.value - edit.range.begin.value;
    }
    return core::Offset{at.value + added - removed};
}
} // namespace

// 字下げの幅（Tab にするときの 1 段の桁・shiftwidth の 0 は文書の Tab の幅）。値は engine の view
// と 整形と同じ EditorState::vim_indent() の 1 本（設定の既定に文書の `:setlocal` を重ねた値・#1991
// #2463）から 読み、幅への写しは core の vim_shift_columns の 1 本。ここで値を決め直さない。
std::size_t EditorController::retab_shift_columns() const noexcept
{
    return core::vim_shift_columns(state_.vim_indent());
}

// 選択（Vim の VISUAL は Vim の規則の範囲・矩形は覆う行）の掛かる行。選択が次の行の頭で終わる
// なら、その行は含めない。選択が無ければ文書の全部。
std::pair<core::LineNumber, core::LineNumber> EditorController::retab_lines() const
{
    const core::TextBuffer &text = state_.text();
    const auto block = block_selection();
    if (block.has_value() && !block.value().lines.empty())
    {
        const core::LineNumber first = block.value().first;
        return {first, core::LineNumber{first.value + block.value().lines.size() - 1}};
    }
    // 選択が在るかは区間の空で決めない（Vim の空の 1 行の `V` は空の区間・#2231 のレビュー m2）。
    const bool selected = state_.mode() == core::EditMode::vim
                              ? core::is_visual_mode(state_.vim().mode)
                              : state_.selection().anchor != state_.selection().caret;
    if (!selected)
    {
        return {core::LineNumber{1}, core::LineNumber{text.line_count()}};
    }
    const core::OffsetRange range = highlighted_range();
    const core::LineNumber first = text.line_containing(range.begin);
    core::LineNumber last = text.line_containing(range.end);
    if (last.value > first.value && text.line_start(last) == range.end)
    {
        last = core::LineNumber{last.value - 1};
    }
    return {first, last};
}

// 変換中は IME の確定を待ち、入力行が開いていれば本文に触れない（一覧から選んだ後は閉じている）。
// 選択とキャレットは同じ行の同じ所へ写し、Vim の VISUAL は NORMAL へ戻す（整形と同じ）。
void EditorController::accept(const RetabIndent &intent)
{
    if (state_.composition().has_value() || command_line_active())
    {
        return;
    }
    auto edits = core::indent_reform_edits(state_.text(), retab_lines(),
                                           core::IndentReform{intent.form, retab_shift_columns()},
                                           core::maximum_document_bytes);
    if (!edits.has_value())
    {
        // 写し先が足りなければここでコンパイルが落ちる（CPP-002）。
        switch (edits.error())
        {
        case core::RetabFailure::too_large:
            state_ = state_.with_command_message(
                ui_notice(core::UiMessage::notice_retab_too_large,
                          {core::binary_size_text(core::maximum_document_bytes)}));
            return;
        }
        return;
    }
    if (edits.value().empty())
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_retab_unchanged));
        return;
    }
    const core::Selection before = state_.selection();
    const core::Selection after{retabbed_offset(edits.value(), before.anchor),
                                retabbed_offset(edits.value(), before.caret)};
    const std::size_t changed = edits.value().size();
    apply_edits_per_piece(std::move(edits).value(), after.caret, core::EditBoundary::separate);
    leave_visual_for_formatting();
    if (state_.mode() == core::EditMode::ordinary && after.anchor != after.caret)
    {
        state_ = state_.with_selection(after);
        follow_caret();
    }
    state_ = state_.with_command_message(
        ui_notice(core::UiMessage::notice_retab_changed, {std::to_string(changed)}));
}
} // namespace nenenib::application
