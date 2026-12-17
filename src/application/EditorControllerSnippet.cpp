// スニペットの穴埋め（ADR 0200 の 2026-12-11
// の追補・#2258）。言語サーバーの補完の確定と、本文の字と 範囲を渡す入口 insert_snippet の両方が
// begin_snippet で状態を作り、Tab / Shift+Tab で場所を回る。 文法は core の
// lsp_snippet、場所のずれは core の snippet_fields_edited の 1 本で、ここは入口・
// 終わり方・写し方だけを決める。状態はアクティブな文書の物で、ほかのタブ・もう 1 つの枠は持たない。
#include "EditorController.hpp"

#include "EditBoundary.hpp"
#include "EditMode.hpp"
#include "EditorFeature.hpp"
#include "FeatureCosts.hpp"
#include "FormattingPieces.hpp"
#include "IndentShift.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "LspSnippet.hpp"
#include "LspSnippetStop.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "Retab.hpp"
#include "Selection.hpp"
#include "SelectionAnchoring.hpp"
#include "SnippetField.hpp"
#include "SnippetFieldClear.hpp"
#include "SnippetFields.hpp"
#include "VimBlockEdit.hpp"
#include "VimIndent.hpp"
#include "VimKey.hpp"
#include "VimMode.hpp"
#include "VimSpecialKey.hpp"
#include "VimStepSource.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
namespace
{
[[nodiscard]] bool tab_key(const core::VimKey &key) noexcept
{
    const auto *character = std::get_if<core::VimCharacter>(&key);
    return character != nullptr && character->code == U'\t';
}

[[nodiscard]] bool special_key(const core::VimKey &key, core::VimSpecialKey wanted) noexcept
{
    const auto *special = std::get_if<core::VimSpecialKey>(&key);
    return special != nullptr && *special == wanted;
}

// 穴埋めの続かない状態（スイッチを切った・モードか文書が変わった・Vim で INSERT を離れた）。
[[nodiscard]] bool snippet_left(const EditorState &state, const SnippetSession &session)
{
    const bool left_insert =
        state.mode() == core::EditMode::vim && state.vim().mode != core::VimMode::insert;
    return left_insert || state.mode() != session.mode ||
           !core::feature_enabled(state.settings(), core::EditorFeature::snippets) ||
           state.autosave_ids().at(state.active_tab()) != session.document;
}
} // namespace

bool EditorController::snippet_active() const noexcept
{
    return snippet_.has_value();
}

const SnippetSession *EditorController::snippet() const noexcept
{
    return snippet_.has_value() ? &snippet_.value() : nullptr;
}

// 録画中と矩形の INSERT（`<C-v>` の `I` `A` `c` `C`）の間は穴埋めを始めない（語は平文）。矩形の
// INSERT の確定の本体は engine の補完が打った字として入れ、Esc で残りの行へ写る（穴埋めの場所へ
// 着く道はクリックと同じに INSERT を切るので、写しが 1 行目だけになる・#2269）。
bool EditorController::snippets_on() const noexcept
{
    const bool vim = state_.mode() == core::EditMode::vim;
    const bool recording = vim && state_.vim().macro_recording.has_value();
    const bool block = vim && state_.vim().block_insert.has_value();
    return core::feature_enabled(state_.settings(), core::EditorFeature::snippets) && !recording &&
           !block;
}

std::string EditorController::indent_at(core::Offset at) const
{
    const core::TextBuffer &text = state_.text();
    const core::LineNumber line = text.line_containing(at);
    std::string indent = core::leading_indent(text, line);
    indent.resize(std::min(indent.size(), at.value - text.line_start(line).value));
    return indent;
}

void EditorController::insert_snippet(const core::OffsetRange &range, std::string_view body)
{
    insert_read_snippet(range, core::lsp_snippet(body));
}

void EditorController::insert_read_snippet(const core::OffsetRange &range,
                                           const core::LspSnippet &read)
{
    insert_placed_snippet(range, read.text,
                          snippets_on() ? std::span<const core::LspSnippetStop>{read.stops}
                                        : std::span<const core::LspSnippetStop>{});
}

std::string EditorController::indent_step() const
{
    const core::VimIndent &indent = state_.vim_indent();
    // 1 段の幅は vim_shift_columns の 1 本（sw=0 は tabstop に従う・#2264 の 2 回目のレビュー
    // M1）。
    return indent.expand_tab ? std::string(core::vim_shift_columns(indent), ' ')
                             : std::string("\t");
}

void EditorController::insert_placed_snippet(const core::OffsetRange &range, std::string_view text,
                                             std::span<const core::LspSnippetStop> stops)
{
    const std::string indent = indent_at(range.begin);
    const std::string step = indent_step();
    const core::LspSnippet placed = core::lsp_snippet_placed(
        text, stops, core::SnippetPlacement{indent, core::newline_of(state_.line_ending()), step});
    replace(range, placed.text, core::EditBoundary::separate);
    begin_snippet(range.begin, placed.stops);
}

// 場所が無い（平文・壊れた形）なら何もしない（キャレットは入れた字の終わり・今のまま）。場所が
// 最後の場所（`$0`）1 つだけで、キャレットがもうそこに在るとき（gopls が `fmt` などを
// insertTextFormat=2 の平文で返す形）も何もしない。外側の穴埋めの場所の中の確定でも穴埋めが
// 続き、Vim の INSERT も切らない（#2269）。
void EditorController::begin_snippet(core::Offset at, std::span<const core::LspSnippetStop> stops)
{
    if (stops.empty() || (stops.size() == 1U && stops.front().begin == stops.front().end &&
                          state_.selection().caret.value == at.value + stops.front().begin))
    {
        return;
    }
    snippet_ = SnippetSession{.document = state_.autosave_ids().at(state_.active_tab()),
                              .mode = state_.mode(),
                              .fields = core::snippet_fields_at(stops, at)};
    static_cast<void>(land_snippet_field(0));
}

void EditorController::enter_snippet(core::Offset at, std::span<const core::LspSnippetStop> stops)
{
    if (stops.size() < 2U || !snippets_on())
    {
        return;
    }
    snippet_ = SnippetSession{.document = state_.autosave_ids().at(state_.active_tab()),
                              .mode = state_.mode(),
                              .fields = core::snippet_fields_at(stops, at)};
    snippet_.value().untouched = !core::is_empty(snippet_.value().fields.front().range);
}

bool EditorController::land_snippet_field(std::size_t index)
{
    if (!snippet_.has_value() || index >= snippet_.value().fields.size())
    {
        return false;
    }
    SnippetSession &session = snippet_.value();
    const core::OffsetRange range = session.fields.at(index).range;
    const bool last = index + 1U == session.fields.size();
    session.current = index;
    session.untouched = !core::is_empty(range) && !last;
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        state_ = state_.with_selection(core::Selection{range.begin, range.end});
        follow_caret();
        break;
    case core::EditMode::vim:
        // クリックと同じ道（INSERT の単位と `.` の記録はここで切れる・限界）。
        interrupt_vim_insert();
        move_caret_to(range.begin, core::SelectionAnchoring::collapse);
        break;
    }
    if (last)
    {
        snippet_.reset();
    }
    return true;
}

// 面の確定（D110・窓の take_completion_key と Vim の
// triggered_confirm_took）の後、字下げ（#2250）と Tab の文字の前に読む 1 か所。Vim の engine
// の補完（Ctrl-n）の中・`map` の左辺の待ち・engine が次の鍵を待つ間（INSERT の `<C-r>` など・
// vim_waits_for_key）は取らない。動けなければ偽で、鍵は次の段（字下げ・Tab の文字）へ行く。
// 最初の場所の Shift+Tab はそこに留まって取る（VS Code と同じ・字下げを戻さない）。
bool EditorController::snippet_tab_took(core::IndentShift shift)
{
    if (!snippet_.has_value() || command_line_active() || state_.composition().has_value())
    {
        return false;
    }
    if (state_.mode() == core::EditMode::vim &&
        (state_.vim().mode != core::VimMode::insert || state_.vim().insert_completion != nullptr ||
         !state_.key_map_pending().empty() || vim_waits_for_key()))
    {
        return false;
    }
    const std::size_t current = snippet_.value().current;
    switch (shift)
    {
    case core::IndentShift::deeper:
        return land_snippet_field(current + 1U);
    case core::IndentShift::shallower:
        return land_snippet_field(current == 0 ? 0 : current - 1U);
    }
    std::unreachable();
}

bool EditorController::snippet_vim_key_took(const core::VimKey &key)
{
    if (!snippet_.has_value() || state_.mode() != core::EditMode::vim ||
        state_.vim().mode != core::VimMode::insert)
    {
        return false;
    }
    if (tab_key(key))
    {
        return snippet_tab_took(core::IndentShift::deeper);
    }
    if (special_key(key, core::VimSpecialKey::escape))
    {
        snippet_.reset();
    }
    return false;
}

std::optional<core::OffsetRange> EditorController::clearable_snippet_field() const
{
    if (!snippet_.has_value() || !snippet_.value().untouched ||
        state_.mode() != core::EditMode::vim || replay_depth_.has_value() ||
        state_.command_input().has_value())
    {
        return std::nullopt;
    }
    const core::VimState &vim = state_.vim();
    const SnippetSession &session = snippet_.value();
    const core::OffsetRange field = session.fields.at(session.current).range;
    if (vim.mode != core::VimMode::insert || vim.input_wait.has_value() ||
        vim.insert_completion != nullptr || state_.selection().caret != field.begin)
    {
        return std::nullopt;
    }
    return field;
}

// 「鍵が届いた時」でなく「engine が鍵を字として受け取る時」に消すので、`inoremap jk <Esc>` の
// `j` の待ちでは消さず、待ちが解けて `<Esc>` が流れれば既定の字は残る（レビュー m2）。
bool EditorController::snippet_field_cleared_before(const core::VimKey &key)
{
    const auto field = clearable_snippet_field();
    if (!field.has_value())
    {
        return false;
    }
    const bool erasing = special_key(key, core::VimSpecialKey::backspace) ||
                         special_key(key, core::VimSpecialKey::delete_key);
    const bool typing = std::holds_alternative<core::VimCharacter>(key) ||
                        special_key(key, core::VimSpecialKey::enter);
    if (!erasing && !typing)
    {
        return false;
    }
    static_cast<void>(stepped_vim(VimStepSource{SnippetFieldClear{field.value()}}));
    if (snippet_.has_value())
    {
        snippet_.value().untouched = false;
    }
    return erasing;
}

std::optional<std::vector<core::SnippetField>>
EditorController::snippet_fields_after_pieces(const SnippetSession &session,
                                              std::span<const core::VimBlockEdit> pieces)
{
    std::optional<std::vector<core::SnippetField>> fields = session.fields;
    for (auto piece = pieces.rbegin(); piece != pieces.rend() && fields.has_value(); ++piece)
    {
        auto inside = core::snippet_fields_edited(fields.value(), session.current, piece->range,
                                                  piece->utf8.size());
        fields = inside.has_value()
                     ? std::move(inside)
                     : core::snippet_fields_aside(fields.value(), piece->range, piece->utf8.size());
    }
    return fields;
}

void EditorController::follow_snippet(const core::Edit &edit, const EditLines &lines)
{
    if (!snippet_.has_value())
    {
        return;
    }
    SnippetSession &session = snippet_.value();
    const core::OffsetRange edited{edit.at, core::Offset{edit.at.value + edit.removed.size()}};
    const bool here = state_.autosave_ids().at(state_.active_tab()) == session.document;
    const auto *pieces = snippet_follows_pieces_ ? std::get_if<FormattingPieces>(&lines) : nullptr;
    auto moved = !here               ? std::nullopt
                 : pieces != nullptr ? snippet_fields_after_pieces(session, pieces->pieces)
                                     : core::snippet_fields_edited(session.fields, session.current,
                                                                   edited, edit.inserted.size());
    if (!moved.has_value())
    {
        snippet_.reset();
        return;
    }
    session.fields = std::move(moved).value();
    session.untouched = false;
}

void EditorController::settle_completion_and_snippet()
{
    settle_completion();
    settle_snippet();
    settle_note_wait();
}

// キャレットが最後の場所（`$0`）に入れば、End・クリック・→ のどれでも終わる（レビュー M1）。
// スイッチを途中で切っても終わる（n4）。Vim でキャレットが場所の頭を離れたら、もう「まだ触って
// いない」とは描かない（n5）。
void EditorController::settle_snippet()
{
    if (!snippet_.has_value())
    {
        return;
    }
    SnippetSession &session = snippet_.value();
    const core::Offset caret = state_.selection().caret;
    const auto held = core::snippet_field_holding(session.fields, session.current, caret);
    if (snippet_left(state_, session) || !held.has_value() ||
        held.value() + 1U == session.fields.size())
    {
        snippet_.reset();
        return;
    }
    if (held.value() != session.current)
    {
        session.current = held.value();
        session.untouched = false;
    }
    if (state_.mode() == core::EditMode::vim &&
        caret != session.fields.at(session.current).range.begin)
    {
        session.untouched = false;
    }
}

std::optional<std::pair<core::Offset, core::CompletionEntry>>
EditorController::vim_snippet_choice(std::optional<std::size_t> index) const
{
    const auto &engine = state_.vim().insert_completion;
    if (engine == nullptr || !completion_.has_value())
    {
        return std::nullopt;
    }
    const std::size_t chosen = index.value_or(engine->selected);
    const CompletionSession &session = completion_.value();
    if (chosen >= session.shown.size() || chosen >= engine->words->size())
    {
        return std::nullopt;
    }
    const core::CompletionEntry &entry = session.entries.at(session.shown.at(chosen));
    const bool placing = entry.snippet_stops.has_value() && !entry.snippet_stops.value().empty();
    // 追加の編集を resolve で引く候補（#2270・段 R2）も確定の道に乗せる。
    if ((!placing && entry.additional_edits.empty() && entry.resolve_item == nullptr) ||
        engine->words->at(chosen) != entry.insert)
    {
        return std::nullopt;
    }
    return std::pair{engine->begin, entry};
}

void EditorController::begin_vim_snippet(
    const std::optional<std::pair<core::Offset, core::CompletionEntry>> &choice)
{
    if (!choice.has_value() || state_.mode() != core::EditMode::vim ||
        state_.vim().mode != core::VimMode::insert)
    {
        return;
    }
    const core::Offset origin = choice.value().first;
    const core::Offset end{origin.value + choice.value().second.insert.size()};
    if (state_.selection().caret != end ||
        state_.text().text_range(origin, end) != choice.value().second.insert)
    {
        return;
    }
    // 語が本文に入った後の確定（Ctrl-n の歩の後の Ctrl-y・Enter・Tab）は、確定が起きたと確かめた
    // ここで resolve を頼む（#2270・段 R2・頼む前に語の入った本文の didChange が出るので、
    // 届く編集の位置は今の本文の位置）。語の前に頼み済みの候補は resolve_item が外れていて
    // 頼まない。
    const core::CompletionEntry entry = vim_resolved_entry(choice.value().second);
    // 追加の編集を当て（#2266・本体の頭が手前の編集でずれる）、場所があれば穴埋めを始める（空なら
    // begin_snippet は何もしない）。
    const core::Offset at = apply_vim_additional_edits(origin, entry);
    begin_snippet(at, entry.snippet_stops.value_or(std::vector<core::LspSnippetStop>{}));
}
} // namespace nenenib::application
