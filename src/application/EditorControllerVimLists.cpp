#include "EditorController.hpp"

#include "CommandChoice.hpp"
#include "CommandChoiceKind.hpp"
#include "CommandPalette.hpp"
#include "DisplayText.hpp"
#include "Document.hpp"
#include "ExPaletteRequest.hpp"
#include "ExViewRequest.hpp"
#include "ExViewVerb.hpp"
#include "FilePath.hpp"
#include "PaletteOrigin.hpp"
#include "PaletteScope.hpp"
#include "SaveState.hpp"
#include "UiMessage.hpp"
#include "VimClipboardText.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"
#include "VimStep.hpp"
#include "VimViewCommand.hpp"
#include "VimViewLines.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

// 状態を見るだけの Vim の命令（#2193 の段 2・ADR 0197 の 2026-12-16 の追補）。一覧は Ctrl+P の面
// （`:ls` `:marks` と同じ面）、1 行の物は知らせ。本文・キャレット・undo の単位・待ちは動かさない。
namespace nenenib::application
{
namespace
{
// 知らせの履歴の上限（Vim 9.1 の `:help :messages`「The number of remembered messages is fixed at
// 200」）。
constexpr std::size_t message_history_limit = 200;

[[nodiscard]] bool names_clipboard(std::string_view names) noexcept
{
    return names.empty() || names.find('*') != std::string_view::npos ||
           names.find('+') != std::string_view::npos;
}

// 出どころ → 候補の印。見るだけの一覧でなければ値なし。
[[nodiscard]] std::optional<core::PaletteOrigin> view_origin(core::PaletteScope scope) noexcept
{
    switch (scope)
    {
    case core::PaletteScope::registers:
        return core::PaletteOrigin::register_line;
    case core::PaletteScope::jumps:
        return core::PaletteOrigin::jump_line;
    case core::PaletteScope::changes:
        return core::PaletteOrigin::change_line;
    case core::PaletteScope::messages:
        return core::PaletteOrigin::message_line;
    case core::PaletteScope::files:
    case core::PaletteScope::tabs:
    case core::PaletteScope::bookmarks:
    case core::PaletteScope::history:
    case core::PaletteScope::folder:
    case core::PaletteScope::commands:
    case core::PaletteScope::operations:
    case core::PaletteScope::project_hits:
    case core::PaletteScope::diagnostics:
    case core::PaletteScope::references:
    case core::PaletteScope::symbols:
    case core::PaletteScope::code_actions:
    case core::PaletteScope::marks:
        return std::nullopt;
    }
    std::unreachable();
}

// 一覧の 1 行の候補。選んでも跳ばない（land_palette_choice が面を閉じるだけ）。
void append_line(std::vector<core::CommandChoice> &entries, std::string_view line,
                 core::PaletteOrigin origin)
{
    auto label = core::clipped_display_text(line);
    if (!label.has_value())
    {
        return;
    }
    entries.push_back(core::CommandChoice{std::move(label).value(),
                                          std::string{},
                                          core::CommandChoiceKind::land,
                                          std::nullopt,
                                          origin,
                                          std::nullopt,
                                          {}});
}
} // namespace

void EditorController::run_view_request(const core::ExViewRequest &request)
{
    switch (request.verb)
    {
    case core::ExViewVerb::registers:
        register_names_ = request.names;
        register_clipboard_ = names_clipboard(request.names);
        run_palette_request(core::ExPaletteRequest{core::PaletteScope::registers, {}});
        return;
    case core::ExViewVerb::jumps:
        run_palette_request(core::ExPaletteRequest{core::PaletteScope::jumps, {}});
        return;
    case core::ExViewVerb::changes:
        run_palette_request(core::ExPaletteRequest{core::PaletteScope::changes, {}});
        return;
    case core::ExViewVerb::messages:
        run_palette_request(core::ExPaletteRequest{core::PaletteScope::messages, {}});
        return;
    case core::ExViewVerb::clear_messages:
        message_history_.clear();
        return;
    case core::ExViewVerb::file:
        state_ = state_.with_command_message(file_information());
        return;
    case core::ExViewVerb::ascii:
        state_ = state_.with_command_message(
            core::clipped_display_text(
                core::vim_ascii_information(state_.text(), state_.selection().caret))
                .value());
        return;
    case core::ExViewVerb::working_folder:
        answer_working_folder();
        return;
    }
    std::unreachable();
}

void EditorController::perform(const core::VimViewCommand &effect)
{
    run_view_request(core::ExViewRequest{effect.verb, {}});
}

// `:f` と `Ctrl-G` の 1 行（Vim の fileinfo）。未保存の印は save_state_of の 1 か所。
core::DisplayText EditorController::file_information() const
{
    const auto &path = state_.document().path;
    const bool modified = save_state_of(state_.document(), state_.history().content_position()) ==
                          core::SaveState::modified;
    const std::string line = core::vim_file_information(
        path.has_value() ? std::optional{path.value().text()} : std::nullopt, modified,
        state_.text(), state_.selection().caret);
    return core::clipped_display_text(line).value();
}

// `"%` は `:f` と同じパスの全体（Nib は作業フォルダを持たないので、Vim の相対の名前に縮めない・
// #769）。無題の文書は空で、`"%` は空のレジスタになる。
std::string_view EditorController::vim_file_name() const noexcept
{
    const auto &path = state_.document().path;
    return path.has_value() ? path.value().text() : std::string_view{};
}

// `:pw`。Nib は作業フォルダを持たないので、全文検索と同じ root（設定の root か、文書のフォルダ）を
// 答える。どちらも無ければ 1 行知らせる。
void EditorController::answer_working_folder()
{
    const auto root = project_search_root();
    if (!root.has_value())
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_no_working_folder));
        return;
    }
    state_ = state_.with_command_message(core::clipped_display_text(root.value().text()).value());
}

// OS のクリップボードの本文を `"+` の写しの形で読む（ADR 0051 の決定 3・読めなければ空の
// レジスタ）。`vim_step` の直前に写しを置く所（place_vim_clipboard）と `:reg` の 1 本。
core::VimRegister EditorController::clipboard_register()
{
    const auto pasted = ports_.clipboard.read();
    return pasted ? core::vim_register_of_clipboard(pasted.value())
                  : core::VimRegister{std::string{}, core::VimRegisterKind::uninitialized};
}

// レジスタの行（`:reg` の名前とクリップボードの読みは使って消す）。`"+` `"*` は使う人が `:reg`
// `:di` を打ったときだけ読む。
std::vector<std::string> EditorController::register_view_lines()
{
    const std::string names = std::exchange(register_names_, std::nullopt).value_or(std::string{});
    if (!std::exchange(register_clipboard_, false))
    {
        return core::vim_register_lines(state_.vim(), names, false, vim_file_name());
    }
    return core::vim_register_lines(core::vim_clipboard_loaded(state_.vim(), clipboard_register()),
                                    names, true, vim_file_name());
}

void EditorController::append_view_choices(core::PaletteScope scope,
                                           std::vector<core::CommandChoice> &entries)
{
    const auto origin = view_origin(scope);
    if (!origin.has_value())
    {
        return;
    }
    if (scope == core::PaletteScope::messages)
    {
        for (const core::DisplayText &message : message_history_)
        {
            append_line(entries, message.text(), origin.value());
        }
        return;
    }
    const std::vector<std::string> lines =
        scope == core::PaletteScope::registers ? register_view_lines()
        : scope == core::PaletteScope::jumps
            ? core::vim_jump_lines(state_.vim_marks().jumps, state_.text())
            : core::vim_change_lines(state_.vim_marks().changes, state_.text());
    for (const std::string &line : lines)
    {
        append_line(entries, line, origin.value());
    }
}

// 見るだけの一覧を見せるときに 1 回だけ候補を作る（settle_listed_answers の頭・参照と同じ形）。
// 作ったら真。
bool EditorController::settle_view_lines()
{
    const auto &input = state_.command_input();
    const auto *palette =
        input.has_value() ? std::get_if<core::CommandPalette>(&input.value()) : nullptr;
    if (palette == nullptr || !view_origin(palette->scope()).has_value() ||
        std::ranges::contains(view_lines_listed_, palette->scope()))
    {
        return false;
    }
    const core::PaletteScope scope = palette->scope();
    view_lines_listed_.push_back(scope);
    std::vector<core::CommandChoice> more;
    append_view_choices(scope, more);
    extend_palette(more);
    return true;
}

// 一覧の下の案内の欄に出す 1 行。参照は頼んだ所、レジスタ・ジャンプ・変更は Vim の見出し（訳さ
// ない）。
std::optional<core::DisplayText> EditorController::palette_subject(core::PaletteScope scope) const
{
    if (scope == core::PaletteScope::registers)
    {
        return core::DisplayText::parse(core::vim_registers_title).value();
    }
    if (scope == core::PaletteScope::jumps)
    {
        return core::DisplayText::parse(core::vim_jumps_title).value();
    }
    if (scope == core::PaletteScope::changes)
    {
        return core::DisplayText::parse(core::vim_changes_title).value();
    }
    return held_references_subject(scope);
}

// いちばん外の意図の出口で、ステータスに出ている知らせを履歴へ集める（知らせを立てる口は
// with_command_message の 1 本だが呼ぶ所が多いので、口を増やさずに出口で拾う）。前の意図から
// 残っている同じ知らせ（合図の意図は知らせを消さない）は数え直さない。
void EditorController::record_message()
{
    const auto &message = state_.command_message();
    if (!message.has_value())
    {
        message_seen_.reset();
        return;
    }
    if (message_seen_.has_value() && message_seen_.value().text() == message.value().text())
    {
        return;
    }
    message_seen_ = message;
    remember_message(message.value());
}

// 知らせの履歴に 1 つ積む 1 本（上限を超えたら古い方から落とす）。ステータスに出ない知らせ
// （起動の途中の知らせの後ろに来た `.nibrc` の知らせ・#2373）もここを通す。
void EditorController::remember_message(const core::DisplayText &message)
{
    message_history_.push_back(message);
    if (message_history_.size() > message_history_limit)
    {
        message_history_.pop_front();
    }
}
} // namespace nenenib::application
