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
#include "SnippetFieldClear.hpp"
#include "SnippetFields.hpp"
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
} // namespace

bool EditorController::snippet_active() const noexcept
{
    return snippet_.has_value();
}

const SnippetSession *EditorController::snippet() const noexcept
{
    return snippet_.has_value() ? &snippet_.value() : nullptr;
}

bool EditorController::snippets_on() const noexcept
{
    const bool recording =
        state_.mode() == core::EditMode::vim && state_.vim().macro_recording.has_value();
    return core::feature_enabled(state_.settings(), core::EditorFeature::snippets) && !recording;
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
    const core::LspSnippet read = core::lsp_snippet(body);
    insert_placed_snippet(range, read.text,
                          snippets_on() ? std::span<const core::LspSnippetStop>{read.stops}
                                        : std::span<const core::LspSnippetStop>{});
}

void EditorController::insert_placed_snippet(const core::OffsetRange &range, std::string_view text,
                                             std::span<const core::LspSnippetStop> stops)
{
    const core::LspSnippet placed = core::lsp_snippet_placed(
        text, stops, indent_at(range.begin), core::newline_of(state_.line_ending()));
    replace(range, placed.text, core::EditBoundary::separate);
    begin_snippet(range.begin, placed.stops);
}

// 場所が無い（平文・壊れた形）なら何もしない（キャレットは入れた字の終わり・今のまま）。
void EditorController::begin_snippet(core::Offset at, std::span<const core::LspSnippetStop> stops)
{
    if (stops.empty())
    {
        return;
    }
    snippet_ = SnippetSession{.document = state_.autosave_ids().at(state_.active_tab()),
                              .mode = state_.mode(),
                              .fields = core::snippet_fields_at(stops, at)};
    land_snippet_field(0);
}

void EditorController::land_snippet_field(std::size_t index)
{
    if (!snippet_.has_value() || index >= snippet_.value().fields.size())
    {
        return;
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
}

// 面の確定（D110・窓の take_completion_key と Vim の
// triggered_confirm_took）の後、字下げ（#2250）と Tab の文字の前に読む 1 か所。Vim の engine
// の補完（Ctrl-n）の中と `map` の左辺の待ちの間は取らない。
bool EditorController::snippet_tab_took(core::IndentShift shift)
{
    if (!snippet_.has_value() || command_line_active() || state_.composition().has_value())
    {
        return false;
    }
    if (state_.mode() == core::EditMode::vim &&
        (state_.vim().mode != core::VimMode::insert || state_.vim().insert_completion != nullptr ||
         !state_.key_map_pending().empty()))
    {
        return false;
    }
    const std::size_t current = snippet_.value().current;
    switch (shift)
    {
    case core::IndentShift::deeper:
        land_snippet_field(current + 1U);
        return true;
    case core::IndentShift::shallower:
        land_snippet_field(current == 0 ? 0 : current - 1U);
        return true;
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
        return false;
    }
    const SnippetSession &session = snippet_.value();
    const core::OffsetRange field = session.fields.at(session.current).range;
    if (!session.untouched || state_.vim().input_wait.has_value() ||
        state_.vim().insert_completion != nullptr || !state_.key_map_pending().empty() ||
        replay_depth_.has_value() || state_.selection().caret != field.begin)
    {
        return false;
    }
    const bool erasing = special_key(key, core::VimSpecialKey::backspace) ||
                         special_key(key, core::VimSpecialKey::delete_key);
    if (!erasing && !std::holds_alternative<core::VimCharacter>(key))
    {
        return false;
    }
    static_cast<void>(stepped_vim(VimStepSource{SnippetFieldClear{field}}));
    if (snippet_.has_value())
    {
        snippet_.value().untouched = false;
    }
    return erasing;
}

void EditorController::follow_snippet(const core::Edit &edit)
{
    if (!snippet_.has_value())
    {
        return;
    }
    SnippetSession &session = snippet_.value();
    const core::OffsetRange edited{edit.at, core::Offset{edit.at.value + edit.removed.size()}};
    auto moved = state_.autosave_ids().at(state_.active_tab()) == session.document
                     ? core::snippet_fields_edited(session.fields, session.current, edited,
                                                   edit.inserted.size())
                     : std::nullopt;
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
}

void EditorController::settle_snippet()
{
    if (!snippet_.has_value())
    {
        return;
    }
    SnippetSession &session = snippet_.value();
    const bool left_insert =
        state_.mode() == core::EditMode::vim && state_.vim().mode != core::VimMode::insert;
    const auto held =
        core::snippet_field_holding(session.fields, session.current, state_.selection().caret);
    if (left_insert || state_.mode() != session.mode ||
        state_.autosave_ids().at(state_.active_tab()) != session.document || !held.has_value())
    {
        snippet_.reset();
        return;
    }
    if (held.value() != session.current)
    {
        session.current = held.value();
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
    if (!entry.snippet_stops.has_value() || entry.snippet_stops.value().empty() ||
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
    const auto &[origin, entry] = choice.value();
    const core::Offset end{origin.value + entry.insert.size()};
    if (state_.selection().caret != end || state_.text().text_range(origin, end) != entry.insert)
    {
        return;
    }
    // vim_snippet_choice が場所のある候補だけを渡す（空なら begin_snippet は何もしない）。
    begin_snippet(origin, entry.snippet_stops.value_or(std::vector<core::LspSnippetStop>{}));
}
} // namespace nenenib::application
