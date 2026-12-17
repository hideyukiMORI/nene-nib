// 補完の確定の `additionalTextEdits`（ADR 0200 の 2026-12-11 の追補・段 3 の自動の import・
// #2266）。本体の編集と追加の編集を core の completion_edit_plan の 1 本で組み、整形と同じ
// apply_edits_per_piece で 1 回の置き換え（1 つの undo の単位）に畳む。当てる前の検査（文書の
// 中・重ならない・上限）に 1 つでも外れたら、追加の編集は全部捨てて本体だけを当てる（知らせは
// 出さない）。スイッチ autoimport がオフの間は、追加の編集を持つ候補を面の列に入れない（後置の
// 補完の受け手が残る壊れた本文を入れない）。
#include "EditorController.hpp"

#include "CompletionEditPlan.hpp"
#include "CompletionEditRequest.hpp"
#include "CompletionEdits.hpp"
#include "CompletionEntries.hpp"
#include "CompletionNoteTexts.hpp"
#include "CompletionSource.hpp"
#include "DocumentByteLimit.hpp"
#include "EditBoundary.hpp"
#include "EditMode.hpp"
#include "EditorControllerDetail.hpp"
#include "EditorFeature.hpp"
#include "FeatureCosts.hpp"
#include "Language.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "LspSnippet.hpp"
#include "LspSnippetStop.hpp"
#include "LspTextEdit.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "ScopedValue.hpp"
#include "SnippetPlacement.hpp"
#include "SyntaxLines.hpp"
#include "TextBuffer.hpp"
#include "VimBlockEdit.hpp"
#include "VimInsertStart.hpp"
#include "VimMode.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::application
{
bool EditorController::auto_import_on() const noexcept
{
    return core::feature_enabled(state_.settings(), core::EditorFeature::auto_import);
}

bool EditorController::commit_changes_text(const core::CompletionEntry &entry,
                                           const core::VimBlockEdit &main, bool same_spelling) const
{
    return !same_spelling || entry.source == core::CompletionSource::user_snippet ||
           landing_edit_plan(main, entry).has_value();
}

std::vector<core::CompletionEntry>
EditorController::server_entries(const core::LspCompletionList &list) const
{
    std::vector<core::CompletionEntry> entries = core::completion_entries_of(list);
    if (!auto_import_on())
    {
        std::erase_if(entries, [](const core::CompletionEntry &entry)
                      { return !entry.additional_edits.empty(); });
    }
    // 説明の欄の字の列は答えが届いたこの 1 回だけ作る（署名は今の文書の言語の字句器で読み、
    // markdown は記号を落とす・#2337）。
    const core::Language language = walked_language(state_);
    for (core::CompletionEntry &entry : entries)
    {
        entry.note = core::completion_note_text(entry, language, state_.display_language());
    }
    return entries;
}

std::optional<core::CompletionEditPlan>
EditorController::additional_edit_plan(const core::VimBlockEdit &main,
                                       const core::CompletionEntry &entry,
                                       std::optional<core::Offset> fresh_from) const
{
    if (entry.additional_edits.empty() || !auto_import_on())
    {
        return std::nullopt;
    }
    const std::vector<core::LspTextEdit> edits =
        detail::edits_with_document_newlines(entry.additional_edits, state_.line_ending());
    return core::completion_edit_plan(
        state_.text(), core::CompletionEditRequest{.main = main,
                                                   .additional = edits,
                                                   .encoding = active_language_server().encoding,
                                                   .fresh_from = fresh_from,
                                                   .limit = core::maximum_document_bytes});
}

// 確定で追加の編集が実際に当たる計画（#2266 の再レビュー m2）。矩形の INSERT（`<C-v>` の `c` `C`
// `I` `A`）の間は当てない（engine が Esc で 1 行目の本文を残りの行へ写すための覚え block_insert の
// 行は engine の外の編集で写らない・#2266 の M1）。通常モードはキャレットの行の本体より後ろを外し
// （fresh_from は次の行の頭・最後の行なら値なし）、Vim の INSERT は本体より後ろを全部外す。当てる
// 道（commit_completion_entry・apply_vim_additional_edits）と「確定で本文が変わるか」の
// commit_changes_text がこの 1 本を読む。
std::optional<core::CompletionEditPlan>
EditorController::landing_edit_plan(const core::VimBlockEdit &main,
                                    const core::CompletionEntry &entry) const
{
    if (state_.vim().block_insert.has_value())
    {
        return std::nullopt;
    }
    if (state_.mode() == core::EditMode::vim)
    {
        return additional_edit_plan(main, entry, std::nullopt);
    }
    const core::TextBuffer &body = state_.text();
    const core::LineNumber line = body.line_containing(main.range.end);
    const std::optional<core::Offset> fresh_from =
        line.value + 1U < body.line_count() ? std::optional{body.line_terminator_end(line)}
                                            : std::nullopt;
    return additional_edit_plan(main, entry, fresh_from);
}

// 通常モードの確定。答えを頼んだ後に打った字は語の頭からキャレットまで（語の字だけ・改行を含まない）
// なので、キャレットの行より後ろの行の位置は頼んだ版のまま使える。キャレットの行の本体より後ろは
// 古い位置かもしれないので外す（fresh_from は次の行の頭・最後の行なら値なし）。
void EditorController::commit_completion_entry(const core::OffsetRange &range,
                                               const std::string &text,
                                               const core::CompletionEntry &entry)
{
    const bool placing =
        snippets_on() && entry.snippet_stops.has_value() && !entry.snippet_stops.value().empty();
    const std::string indent = placing ? indent_at(range.begin) : std::string{};
    const std::string step = placing ? indent_step() : std::string{};
    const core::LspSnippet placed =
        placing ? core::lsp_snippet_placed(
                      entry.insert, entry.snippet_stops.value(),
                      core::SnippetPlacement{indent, core::newline_of(state_.line_ending()), step})
                : core::LspSnippet{text, {}};
    const auto plan = landing_edit_plan(core::VimBlockEdit{range, placed.text}, entry);
    if (plan.has_value())
    {
        const core::Offset main_at = plan.value().main_at;
        apply_completion_pieces(plan.value(), core::Offset{main_at.value + placed.text.size()},
                                core::EditBoundary::separate);
        begin_snippet(main_at, placed.stops);
        return;
    }
    if (placing)
    {
        insert_placed_snippet(range, entry.insert, entry.snippet_stops.value());
        return;
    }
    if (state_.text().text_range(range.begin, range.end) != text)
    {
        replace(range, text, core::EditBoundary::separate);
    }
}

// Vim の INSERT の確定の後（engine が語を origin に入れ、キャレットはその終わり）。語は本文に入って
// いるので、本体は語をそのまま置き換える編集として組み（INSERT の undo の単位に畳むため・absorb）、
// 本体より後ろの追加の編集は全部外す（語が改行を含めば後ろの行の位置がずれる・限界）。INSERT を
// 始めた位置は手前の編集の長さの差だけ写す（`Ctrl-u` `Ctrl-w` の左端）。当てたら本体の新しい頭を
// 返し、当てなければ origin のまま。
core::Offset EditorController::apply_vim_additional_edits(core::Offset origin,
                                                          const core::CompletionEntry &entry)
{
    // 矩形の INSERT の間は当てない（landing_edit_plan の中・#2266 の M1）。
    const core::OffsetRange word{origin, core::Offset{origin.value + entry.insert.size()}};
    const auto plan = landing_edit_plan(core::VimBlockEdit{word, entry.insert}, entry);
    if (!plan.has_value())
    {
        return origin;
    }
    const std::optional<core::VimInsertStart> held = state_.vim().insert_start;
    const core::Offset main_at = plan.value().main_at;
    const std::optional<core::Offset> start =
        held.has_value() ? std::optional{core::offset_after_edits(
                               plan.value().pieces,
                               core::Offset{state_.text().line_start(held.value().line).value +
                                            held.value().byte_column})}
                         : std::nullopt;
    apply_completion_pieces(plan.value(), core::Offset{main_at.value + entry.insert.size()},
                            core::EditBoundary::absorb);
    core::VimState vim = state_.vim();
    if (held.has_value() && start.has_value() && vim.insert_start.has_value())
    {
        core::VimInsertStart moved = held.value();
        moved.line = state_.text().line_containing(start.value());
        moved.byte_column = start.value().value - state_.text().line_start(moved.line).value;
        vim.insert_start = moved;
        state_ = state_.with_vim(std::move(vim));
    }
    return main_at;
}

// 追加の編集つきの確定を当てる 1 か所。穴埋めの途中なら、場所の外の編集（import）は場所をずらす
// だけで穴埋めを終わらせない（#2266 の m1）。ほかの apply_edits_per_piece の使い手（行コメント・
// 整形・ドラッグ・rename）は #2258 の決めどおり、今の場所の外の編集で穴埋めが終わる（再レビュー
// m1）。
void EditorController::apply_completion_pieces(const core::CompletionEditPlan &plan,
                                               core::Offset caret, core::EditBoundary boundary)
{
    const ScopedValue<bool> following{snippet_follows_pieces_, true};
    apply_edits_per_piece(plan.pieces, caret, boundary);
}
} // namespace nenenib::application
