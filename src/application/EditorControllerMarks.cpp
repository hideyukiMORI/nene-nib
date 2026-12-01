#include "EditorController.hpp"

#include "CommandChoice.hpp"
#include "CommandChoiceKind.hpp"
#include "CommandPalette.hpp"
#include "DisplayText.hpp"
#include "ExDelmarksRequest.hpp"
#include "ExPaletteRequest.hpp"
#include "LineNumber.hpp"
#include "NoticeLine.hpp"
#include "Offset.hpp"
#include "PaletteOrigin.hpp"
#include "PaletteScope.hpp"
#include "PaletteVimMark.hpp"
#include "PlaceCaret.hpp"
#include "PreviewAnchor.hpp"
#include "SelectionAnchoring.hpp"
#include "TextBuffer.hpp"
#include "TextPosition.hpp"
#include "UiMessage.hpp"
#include "Utf8.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimMarkEdits.hpp"
#include "VimMarkEntry.hpp"
#include "VimMarkList.hpp"
#include "VimMarks.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

// Vim のマークの一覧（Ctrl+P の `'`・`:marks`）と `:delmarks`（#1932・ADR 0197 の決定 1〜5）。
// 読むのは今の文書のマークと本文だけで、port を呼ばない。候補の形は診断の一覧（#1939）と同じ。
namespace nenenib::application
{
namespace
{
// 行の中身を読む窓の上限（候補の題名は DisplayText の 256 バイトで切るので、先頭の空白を飛ばした
// 後に足りる分。巨大な行でも行を写さない）。
constexpr std::size_t mark_line_window = 1024;
// マークの桁の 1 字を読む窓（結合文字を続けた 1 字に足りる分）。
constexpr std::size_t mark_character_window = 64;

// 候補の command（控えた列の位置の 10 進）→ 位置。
[[nodiscard]] std::optional<std::size_t> listed_index(std::string_view command) noexcept
{
    std::size_t index = 0;
    const auto parsed = std::from_chars(command.data(), command.data() + command.size(), index);
    if (parsed.ec != std::errc{} || parsed.ptr != command.data() + command.size())
    {
        return std::nullopt;
    }
    return index;
}

// 本文の [begin, end) のうち先頭の limit バイトまで（code point を割らない）。
[[nodiscard]] std::string window_of(const core::TextBuffer &text, core::Offset begin,
                                    core::Offset end, std::size_t limit)
{
    const std::size_t size = std::min(end.value - begin.value, limit);
    std::string window = text.text_range(begin, core::Offset{begin.value + size});
    window.resize(core::whole_code_points(window));
    return window;
}

// 題名（決定 2）。「字 行 行の中身」。中身は先頭の空白と Tab を飛ばし、制御文字は空白・長ければ
// 256 バイトで切る（notice_line の 1 本）。
[[nodiscard]] std::optional<core::DisplayText> mark_label(const core::TextBuffer &text,
                                                          const core::VimMarkEntry &entry)
{
    const core::Offset start = text.line_start(entry.at.line);
    const std::string window =
        window_of(text, start, text.line_end(entry.at.line), mark_line_window);
    const std::string_view content = core::vim_mark_line_text(window);
    std::string label = std::string(1, entry.name) + " " + std::to_string(entry.at.line.value);
    if (!content.empty())
    {
        label += " ";
        label += content;
    }
    return core::notice_line(label);
}

// プレビューの印（決定 3）。マークの行と、桁の 1 字（行の終わりなら幅 0）。
[[nodiscard]] PreviewAnchor mark_anchor(const core::TextBuffer &text, core::Offset at)
{
    const core::LineNumber line = text.line_containing(at);
    const std::size_t begin = at.value - text.line_start(line).value;
    const std::string window = window_of(text, at, text.line_end(line), mark_character_window);
    const std::size_t width = core::vim_character_end(window, core::Offset{0}).value;
    return PreviewAnchor{line, begin, begin + width};
}

// 一覧で消す字の要求（決定 4）。a〜z と `.` `^` は `:delmarks` と同じ要求、`'` は Vim と同じく
// 消せない（値なし）。
[[nodiscard]] std::optional<core::ExDelmarksRequest> deletion_of(char name)
{
    core::ExDelmarksRequest request;
    if (name >= 'a' && name <= 'z')
    {
        request.named.at(static_cast<std::size_t>(name - 'a')) = true;
        return request;
    }
    if (name == '.')
    {
        request.last_change = true;
        return request;
    }
    if (name == '^')
    {
        request.last_insert = true;
        return request;
    }
    return std::nullopt;
}
} // namespace

// 面を開くときに 1 回だけ作るマークの候補（決定 2・ADR 0062 の決定 15）。今の文書だけを Vim の
// `:marks` の順に並べ、補足は `行:桁`。行が本文の外のマークは出さない。
void EditorController::append_mark_choices(std::vector<core::CommandChoice> &entries)
{
    palette_vim_marks_.clear();
    const core::TextBuffer &body = state_.text();
    for (const core::VimMarkEntry &entry : core::vim_marks_listed(state_.vim_marks()))
    {
        const auto offset = core::vim_mark_offset(body, entry.at);
        auto label = offset.has_value() ? mark_label(body, entry) : std::nullopt;
        if (!label.has_value())
        {
            continue;
        }
        const core::TextPosition at = body.position_of(offset.value());
        entries.push_back(
            core::CommandChoice{std::move(label).value(),
                                std::to_string(palette_vim_marks_.size()),
                                core::CommandChoiceKind::land,
                                core::DisplayText::parse(std::to_string(at.line.value) + ":" +
                                                         std::to_string(at.column.value))
                                    .value(),
                                core::PaletteOrigin::mark,
                                std::nullopt,
                                {}});
        palette_vim_marks_.push_back(
            PaletteVimMark{at, mark_anchor(body, offset.value()), entry.name});
    }
}

std::optional<PaletteVimMark>
EditorController::palette_vim_mark_of(const core::CommandChoice &choice) const
{
    if (choice.kind != core::CommandChoiceKind::land ||
        choice.origin != std::optional{core::PaletteOrigin::mark})
    {
        return std::nullopt;
    }
    const auto index = listed_index(choice.command);
    if (!index.has_value() || index.value() >= palette_vim_marks_.size())
    {
        return std::nullopt;
    }
    return palette_vim_marks_.at(index.value());
}

// 候補を選ぶ（決定 4）。面を閉じ、`''` を置いて `` `{字} `` と同じに桁まで跳ぶ（診断の一覧と同じ
// 道・land_palette_diagnostic）。
void EditorController::land_palette_mark(const core::CommandChoice &choice)
{
    const auto target = palette_vim_mark_of(choice);
    close_command_input();
    if (!target.has_value())
    {
        return;
    }
    set_context_mark();
    accept(PlaceCaret{target.value().at, core::SelectionAnchoring::collapse});
}

// マークの一覧の上の toggle_bookmark（決定 4）。選んだ行のマークを消し、一覧を開いたまま候補を
// 作り直す（選びは同じ位置・あふれたら最後）。`''` は Vim と同じく消せない（E475）。変換中は
// 何もしない（ブックマークの鍵と同じ守り）。
void EditorController::delete_listed_mark()
{
    const auto &input = state_.command_input();
    const auto *palette =
        input.has_value() ? std::get_if<core::CommandPalette>(&input.value()) : nullptr;
    if (state_.composition().has_value() || palette == nullptr)
    {
        return;
    }
    const auto choice = palette->choice_at(palette->selected());
    const auto target = choice.has_value() ? palette_vim_mark_of(choice.value()) : std::nullopt;
    if (!target.has_value())
    {
        return;
    }
    const char name = target.value().name;
    const auto request = deletion_of(name);
    if (!request.has_value())
    {
        reject(core::vim_delmarks_refusal_message(std::string(1, name)));
        return;
    }
    state_ = state_.with_vim_marks(core::vim_marks_deleted(state_.vim_marks(), request.value()));
    const std::size_t selected = palette->selected();
    std::vector<core::CommandChoice> more;
    append_mark_choices(more);
    const core::CommandPalette rebuilt = palette->dropped(core::PaletteOrigin::mark).extended(more);
    const std::size_t count = rebuilt.count();
    state_ = state_.with_command_input(
        count == 0 ? rebuilt : rebuilt.selected_at(std::min(selected, count - 1)));
    state_ = state_.with_command_message(
        ui_notice(core::UiMessage::notice_mark_deleted, {std::string(1, name)}));
}

// `:delmarks`（決定 5）。消せた分を写し、E475 で止まった命令はそこで知らせて断る（Vim の emsg と
// 同じく再生を打ち切る）。
void EditorController::run_delmarks_request(const core::ExDelmarksRequest &request)
{
    state_ = state_.with_vim_marks(core::vim_marks_deleted(state_.vim_marks(), request));
    if (request.refused.has_value())
    {
        reject(core::vim_delmarks_refusal_message(request.refused.value()));
    }
}

// `:marks {字の列}` の字の列に置いてあるマークの字が 1 つも無ければ、一覧を開かずに Vim と同じ
// E283 で断る（決定 1）。ほかの要求と引数の無い `:marks` は真。
bool EditorController::marks_requested(const core::ExPaletteRequest &request)
{
    if (request.scope != core::PaletteScope::marks || request.query.empty() ||
        core::vim_marks_match(state_.vim_marks(), request.query))
    {
        return true;
    }
    reject(core::vim_marks_unmatched_message(request.query));
    return false;
}
} // namespace nenenib::application
