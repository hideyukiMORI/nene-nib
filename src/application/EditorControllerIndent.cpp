// 通常モード（Vim でないモード）の Tab / Shift+Tab / Backspace の字下げ（#2250・ADR 0196 の
// 2026-12-10 の追補 #2250）。形は VS Code（TabOperation・ShiftCommand・deleteLeft の
// useTabStops）を 写した core の OrdinaryIndent の純関数の 1
// 本で、ここは入口・値・写し方・知らせだけを決める。値は Vim のモードの engine と同じ
// EditorState::vim_indent()（正本は settings.v8）で、通常モード用の 別の値を持たない。Vim
// のモードの Tab と Backspace は engine の道で、ここを通らない。
#include "EditorController.hpp"

#include "DisplayForm.hpp"
#include "DocumentByteLimit.hpp"
#include "EditBoundary.hpp"
#include "EditMode.hpp"
#include "IndentShift.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OrdinaryIndent.hpp"
#include "QuantityText.hpp"
#include "Retab.hpp"
#include "RetabFailure.hpp"
#include "Selection.hpp"
#include "TypingSoundCue.hpp"
#include "UiMessage.hpp"
#include "VimIndent.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace nenenib::application
{
namespace
{
// Tab が字を入れるか（行を動かさないか）。選択なしと、1 行の中の選択（行の全体でない）なら入れる。
// ほかの選択（2 行以上にまたがる・1 行の全体）と Shift+Tab は行を動かす（VS Code の TabOperation と
// outdent）。
[[nodiscard]] bool types_tab(const core::TextBuffer &text, const core::Selection &selection,
                             core::IndentShift shift)
{
    switch (shift)
    {
    case core::IndentShift::deeper:
        break;
    case core::IndentShift::shallower:
        return false;
    }
    const core::OffsetRange range = core::selection_range(selection);
    const core::LineNumber line = text.line_containing(range.begin);
    const bool whole_line =
        range.begin == text.line_start(line) && range.end == text.line_end(line);
    return core::is_empty(range) || (text.line_containing(range.end) == line && !whole_line);
}

// 空白と Tab だけのキャレットの行を 1 段の空白に置き換える区間と字（VS Code の空の行の枝）。当たら
// ない・1 段が文書の上限の残り room に収まらないなら値なし。
[[nodiscard]] std::optional<std::pair<core::OffsetRange, std::string>>
blank_line_retyped(const core::TextBuffer &text, core::Offset caret, const core::VimIndent &indent,
                   std::size_t room)
{
    const core::LineNumber line = text.line_containing(caret);
    const core::OffsetRange whole{text.line_start(line), text.line_end(line)};
    const std::string blanks = core::leading_indent(text, line);
    if (blanks.size() != whole.end.value - whole.begin.value ||
        core::vim_shift_columns(indent) > room + blanks.size())
    {
        return std::nullopt;
    }
    auto unit = core::ordinary_blank_line_indent(blanks, indent);
    if (!unit.has_value())
    {
        return std::nullopt;
    }
    return std::pair{whole, std::move(unit).value()};
}
} // namespace

// 変換中は IME の確定を待ち（鍵は今までの Tab の 1 文字のまま）、格子表示（巨大な行の文書）も今の
// まま。どちらも Backspace は 1 文字消し。
bool EditorController::keeps_plain_indent_keys() const noexcept
{
    return state_.composition().has_value() || state_.display() == core::DisplayForm::grid;
}

// Tab / Shift+Tab の順（ADR 0200 の 2026-12-11 の追補の表・#2258）: 補完の面の確定（D110）は窓の
// take_completion_key が先に取り、ここへ来た鍵は穴埋めが先（snippet_tab_took の 1 か所）、次に
// 自分で登録するスニペットの prefix の展開（snippet_prefix_took・ADR 0205 の決定 8）、次に通常
// モードの Tab の Emmet（emmet_tab_took・#2366・IME の変換中と格子表示は見ない）、その後に
// 字下げ（#2250）。Vim のモードの ShiftIndent は穴埋めの途中の Shift+Tab
// だけで、穴埋めが取らなければ 今までどおり Tab の文字として engine へ流す。重なる鍵を Windows の側
// に合わせた Vim の NORMAL と VISUAL は行の字下げ（ADR 0210 の決定 4）。
void EditorController::accept(const ShiftIndent &intent)
{
    if (command_line_active() || snippet_tab_took(intent.shift) ||
        shifted_windows_tab(intent.shift) ||
        (intent.shift == core::IndentShift::deeper && snippet_prefix_took()))
    {
        return;
    }
    if (state_.mode() != core::EditMode::ordinary)
    {
        accept(VimKeyPress{core::VimKey{core::VimCharacter{U'\t'}}});
        return;
    }
    if (keeps_plain_indent_keys())
    {
        accept(InsertText{std::string("\t")});
        return;
    }
    if (intent.shift == core::IndentShift::deeper && emmet_tab_took())
    {
        return;
    }
    if (types_tab(state_.text(), state_.selection(), intent.shift))
    {
        type_indent_tab();
        return;
    }
    shift_selected_lines(intent.shift);
}

// 「Tab で字下げ」は Tab の 1 文字（今の InsertText の道のまま・1 バイトも変えない）。「空白で
// 字下げ」は次の字下げの位置まで空白（VS Code の _replaceJumpToNextIndent）。選択なしで行が空白と
// Tab だけなら、行が 1 段の空白で始まらないとき行の全体を 1 段の空白に置き換える（VS Code の空の
// 行の枝）。入れた後の文書が上限を超えるなら本文を変えずに知らせる。
void EditorController::type_indent_tab()
{
    const core::VimIndent indent = state_.vim_indent();
    if (!indent.expand_tab)
    {
        accept(InsertText{std::string("\t")});
        return;
    }
    const core::TextBuffer &text = state_.text();
    const core::Selection selection = state_.selection();
    const core::OffsetRange range = core::selection_range(selection);
    const std::size_t kept = text.size_bytes() - (range.end.value - range.begin.value);
    const std::size_t room =
        core::maximum_document_bytes - std::min(core::maximum_document_bytes, kept);
    if (!core::has_selection(selection))
    {
        const auto retyped = blank_line_retyped(text, selection.caret, indent, room);
        if (retyped.has_value())
        {
            replace(retyped.value().first, retyped.value().second, core::EditBoundary::separate);
            cue_typing_sound(core::TypingSoundCue::key);
            return;
        }
    }
    // 行頭からキャレットまでだけを数える（行の残りを写さない・Vim の INSERT の Tab と同じ 1 本）。
    const std::size_t column = core::virtual_columns_before(text, range.begin);
    const std::size_t spaces = core::ordinary_tab_spaces(column, indent);
    if (spaces > room)
    {
        state_ = state_.with_command_message(
            ui_notice(core::UiMessage::notice_retab_too_large,
                      {core::binary_size_text(core::maximum_document_bytes)}));
        return;
    }
    accept(InsertText{std::string(spaces, ' ')});
}

// 選んだ行を 1 段動かす（VS Code の ShiftCommand）。行の選び方は行コメントと同じ
// ordinary_selected_lines、編集の列は ordinary_shift_edits、写した後の選択は
// ordinary_shifted_selection の 1 本。本文は 1 回の置き換え（undo 1 単位）で、マークともう 1
// つの枠は 編集ごとに直す（apply_edits_per_piece・行コメントと F1
// の字下げの作り直しと同じ道）。変わる行が 無ければ何もしない。
void EditorController::shift_selected_lines(core::IndentShift shift)
{
    const core::TextBuffer &text = state_.text();
    const core::Selection before = state_.selection();
    auto edits = core::ordinary_shift_edits(text, core::ordinary_selected_lines(text, before),
                                            core::OrdinaryShift{shift, state_.vim_indent()},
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
        return;
    }
    const core::Selection after = core::ordinary_shifted_selection(text, before, edits.value());
    apply_edits_per_piece(std::move(edits).value(), after.caret, core::EditBoundary::separate);
    state_ = state_.with_selection(after);
    follow_caret();
    cue_typing_sound(core::TypingSoundCue::key);
}

std::optional<core::OffsetRange> EditorController::indent_erase_range() const
{
    const core::VimIndent indent = state_.vim_indent();
    if (state_.mode() != core::EditMode::ordinary || !indent.expand_tab ||
        core::has_selection(state_.selection()) || keeps_plain_indent_keys())
    {
        return std::nullopt;
    }
    return core::ordinary_indent_erased(state_.text(), state_.selection().caret, indent);
}
} // namespace nenenib::application
