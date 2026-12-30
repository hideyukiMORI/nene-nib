#include "CommandPalette.hpp"

#include "ListWindow.hpp"
#include "PaletteLayout.hpp"
#include "PaletteMarks.hpp"
#include "PaletteQuery.hpp"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <string>
#include <utility>

namespace nenenib::core
{
namespace
{
// 結果の 1 件の読み方は結果の種類ごとに 1 つ（std::visit で選ぶ・種類が増えたらここが落ちる）。
[[nodiscard]] const CommandChoice &row_of(const std::vector<std::size_t> &positions,
                                          const std::vector<CommandChoice> &entries,
                                          std::size_t index)
{
    return entries.at(positions.at(index));
}

[[nodiscard]] const CommandChoice &row_of(const std::vector<CommandChoice> &choices,
                                          const std::vector<CommandChoice> & /*entries*/,
                                          std::size_t index)
{
    return choices.at(index);
}

// 選んでいた候補の列の中の位置（ADR 0062 の決定 16）。結果が空なら無し。設定のコマンドの結果は
// 列に依らないので無し。
[[nodiscard]] std::optional<std::size_t> entry_position(const std::vector<std::size_t> &positions,
                                                        std::size_t selected)
{
    if (selected >= positions.size())
    {
        return std::nullopt;
    }
    return positions.at(selected);
}

[[nodiscard]] std::optional<std::size_t>
entry_position(const std::vector<CommandChoice> & /*choices*/, std::size_t /*selected*/)
{
    return std::nullopt;
}

// 伸ばした後の結果の中で、列の位置 kept の候補の番号。無ければ先頭。
[[nodiscard]] std::size_t carried_index(const std::vector<std::size_t> &positions,
                                        std::optional<std::size_t> kept, std::size_t /*selected*/)
{
    if (!kept.has_value())
    {
        return 0;
    }
    const auto found = std::ranges::find(positions, kept.value());
    return found == positions.end()
               ? 0
               : static_cast<std::size_t>(std::ranges::distance(positions.begin(), found));
}

// 設定のコマンドの結果は列に依らないので、選択の番号はそのまま。
[[nodiscard]] std::size_t carried_index(const std::vector<CommandChoice> & /*choices*/,
                                        std::optional<std::size_t> /*kept*/, std::size_t selected)
{
    return selected;
}
} // namespace

CommandPalette::CommandPalette(CommandLine input, std::size_t selected, std::size_t first,
                               std::size_t visible, PaletteMode mode, Entries entries,
                               std::shared_ptr<const Result> result)
    : input_(std::move(input)), selected_(selected), first_(first),
      visible_(std::max(visible, std::size_t{1})), mode_(mode), entries_(std::move(entries)),
      result_(std::move(result))
{
}

CommandPalette CommandPalette::opened(const std::vector<CommandChoice> &entries,
                                      std::string_view input, EditMode mode, CommandLine empty)
{
    return opened(entries, input, palette_mode_of(mode), std::move(empty));
}

CommandPalette CommandPalette::opened(const std::vector<CommandChoice> &entries,
                                      std::string_view input, PaletteMode mode, CommandLine empty)
{
    return filtered(empty.inserted(input).value_or(empty), palette_row_limit, mode,
                    std::make_shared<const std::vector<CommandChoice>>(entries));
}

CommandPalette CommandPalette::filtered(CommandLine input, std::size_t visible, PaletteMode mode,
                                        Entries entries)
{
    auto result = std::make_shared<const Result>(result_of(input, mode, *entries));
    return CommandPalette(std::move(input), 0, 0, visible, mode, std::move(entries),
                          std::move(result));
}

CommandPalette::Result CommandPalette::result_of(const CommandLine &input, PaletteMode mode,
                                                 const std::vector<CommandChoice> &entries)
{
    const PaletteQuery query = palette_query_of(input.text());
    switch (query.scope)
    {
    case PaletteScope::commands:
        // palette_choices は先頭の `:` を自分で剥がす（結果は Ctrl+P が `:`
        // で開いていた頃と同じ）。
        return Result{palette_choices(input)};
    case PaletteScope::operations:
        return Result{operation_choices(query.query, mode, input.language())};
    case PaletteScope::files:
    case PaletteScope::tabs:
    case PaletteScope::bookmarks:
    case PaletteScope::history:
    case PaletteScope::folder:
    case PaletteScope::diagnostics:
    case PaletteScope::references:
    case PaletteScope::symbols:
    case PaletteScope::code_actions:
    case PaletteScope::marks:
    case PaletteScope::registers:
    case PaletteScope::jumps:
    case PaletteScope::changes:
    case PaletteScope::messages:
        return Result{listed_positions(entries, query.scope, query.query)};
    case PaletteScope::project_hits:
        // 入力は検索語で、面の絞り込みの文字ではない（ADR 0167 の決定 5）。当たりの候補を列の順の
        // まま全部出す（候補を足すのは controller・段 G2）。
        return Result{listed_positions(entries, query.scope, {})};
    }
    std::unreachable();
}

CommandPalette CommandPalette::reselected(std::size_t selected) const
{
    return CommandPalette(input_, selected, list_window_first(first_, selected, visible_, count()),
                          visible_, mode_, entries_, result_);
}

CommandPalette CommandPalette::refiltered(CommandLine input) const
{
    if (input.text() == input_.text())
    {
        return CommandPalette(std::move(input), 0, 0, visible_, mode_, entries_, result_);
    }
    auto result = std::make_shared<const Result>(
        std::visit([this, &input](const auto &previous) { return updated_result(input, previous); },
                   *result_));
    return CommandPalette(std::move(input), 0, 0, visible_, mode_, entries_, std::move(result));
}

CommandPalette::Result
CommandPalette::updated_result(const CommandLine &input,
                               const std::vector<std::size_t> &positions) const
{
    const PaletteQuery before = palette_query_of(input_.text());
    const PaletteQuery next = palette_query_of(input.text());
    // 全文検索の入力は検索語で、面の絞り込みの文字ではない（ADR 0167 の決定 5）。照合し直さず
    // result_of の 1 本へ回す。
    if (next.scope == before.scope && next.scope != PaletteScope::project_hits &&
        next.query.starts_with(before.query))
    {
        return Result{listed_positions(*entries_, next.scope, next.query, positions)};
    }
    return result_of(input, mode_, *entries_);
}

CommandPalette::Result
CommandPalette::updated_result(const CommandLine &input,
                               const std::vector<CommandChoice> & /*choices*/) const
{
    return result_of(input, mode_, *entries_);
}

PaletteScope CommandPalette::scope() const noexcept
{
    return palette_query_of(input_.text()).scope;
}

const CommandLine &CommandPalette::input() const noexcept
{
    return input_;
}

std::size_t CommandPalette::count() const noexcept
{
    return std::visit([](const auto &result) noexcept { return result.size(); }, *result_);
}

const CommandChoice &CommandPalette::row(std::size_t index) const
{
    return std::visit([this, index](const auto &result) -> const CommandChoice &
                      { return row_of(result, *entries_, index); }, *result_);
}

std::optional<CommandChoice> CommandPalette::choice_at(std::size_t index) const
{
    if (index >= count())
    {
        return std::nullopt;
    }
    return row(index);
}

std::vector<CommandChoice> CommandPalette::rows(std::size_t first, std::size_t limit) const
{
    const std::size_t total = count();
    std::vector<CommandChoice> listed;
    if (first >= total)
    {
        return listed;
    }
    const std::size_t last = first + std::min(limit, total - first);
    listed.reserve(last - first);
    for (std::size_t index = first; index < last; ++index)
    {
        listed.push_back(row(index));
    }
    return listed;
}

bool CommandPalette::shares_result_with(const CommandPalette &other) const noexcept
{
    return result_ == other.result_;
}

std::size_t CommandPalette::selected() const noexcept
{
    return selected_;
}

std::size_t CommandPalette::first() const noexcept
{
    return first_;
}

std::size_t CommandPalette::visible() const noexcept
{
    return visible_;
}

CommandPalette CommandPalette::with_visible(std::size_t rows) const
{
    return CommandPalette(input_, selected_, first_, rows, mode_, entries_, result_)
        .reselected(selected_);
}

CommandPalette CommandPalette::scrolled(std::int32_t lines) const
{
    const auto total = count();
    if (total == 0)
    {
        return *this;
    }
    const auto last_first = total > visible_ ? total - visible_ : 0;
    const auto distance = static_cast<std::size_t>(std::abs(static_cast<std::int64_t>(lines)));
    const auto first = lines < 0 ? first_ - std::min(first_, distance)
                                 : std::min(first_ + std::min(distance, last_first), last_first);
    const auto selected = std::clamp(selected_, first, std::min(first + visible_, total) - 1);
    return CommandPalette(input_, selected, first, visible_, mode_, entries_, result_);
}

std::expected<CommandPalette, ExFailure> CommandPalette::inserted(std::string_view text) const
{
    auto next = input_.inserted(text);
    if (!next)
    {
        return std::unexpected(next.error());
    }
    return refiltered(std::move(next).value());
}

CommandPalette CommandPalette::moved(CommandEdit direction) const
{
    const auto total = count();
    if (total == 0)
    {
        return *this;
    }
    const auto step = direction == CommandEdit::complete_previous ? total - 1 : 1;
    return reselected((selected_ + step) % total);
}

CommandPalette CommandPalette::paged(CommandEdit direction) const
{
    const auto total = count();
    if (total == 0)
    {
        return *this;
    }
    const auto last = total - 1;
    switch (direction)
    {
    case CommandEdit::page_previous:
        return reselected(selected_ - std::min(selected_, visible_));
    case CommandEdit::page_next:
        return reselected(std::min(selected_ + visible_, last));
    case CommandEdit::list_first:
        return reselected(0);
    case CommandEdit::list_last:
        return reselected(last);
    case CommandEdit::left:
    case CommandEdit::right:
    case CommandEdit::home:
    case CommandEdit::end:
    case CommandEdit::backspace:
    case CommandEdit::erase:
    case CommandEdit::erase_word:
    case CommandEdit::erase_to_start:
    case CommandEdit::complete_next:
    case CommandEdit::complete_previous:
    case CommandEdit::history_previous:
    case CommandEdit::history_next:
    case CommandEdit::line_start:
    case CommandEdit::line_end:
    case CommandEdit::word_left:
    case CommandEdit::word_right:
    case CommandEdit::history_older:
    case CommandEdit::history_newer:
    case CommandEdit::register_paste:
    case CommandEdit::cursor_big_word:
        return *this;
    }
    std::unreachable();
}

CommandPalette CommandPalette::edited(CommandEdit edit) const
{
    switch (edit)
    {
    case CommandEdit::complete_next:
    case CommandEdit::complete_previous:
        return moved(edit);
    case CommandEdit::page_previous:
    case CommandEdit::page_next:
    case CommandEdit::list_first:
    case CommandEdit::list_last:
        return paged(edit);
    case CommandEdit::history_previous:
    case CommandEdit::history_next:
        // 面の上下は候補の選択（ADR 0150 の決定 2）。入力の履歴は持たない（#725）。
    case CommandEdit::erase_word:
    case CommandEdit::erase_to_start:
        // 面の Ctrl+W / Ctrl+U は Windows の標準のまま何もしない（D82・#1550）。Vim の行だけの
        // 行頭行末・語の左右・履歴・レジスタの待ち（#2192）も面では何もしない。
    case CommandEdit::line_start:
    case CommandEdit::line_end:
    case CommandEdit::word_left:
    case CommandEdit::word_right:
    case CommandEdit::history_older:
    case CommandEdit::history_newer:
    case CommandEdit::register_paste:
    case CommandEdit::cursor_big_word:
        return *this;
    case CommandEdit::left:
    case CommandEdit::right:
    case CommandEdit::home:
    case CommandEdit::end:
    case CommandEdit::backspace:
    case CommandEdit::erase:
        return refiltered(input_.edited(edit));
    }
    std::unreachable();
}

CommandPalette CommandPalette::selected_at(std::size_t index) const
{
    if (index >= count())
    {
        return *this;
    }
    return reselected(index);
}

// 候補の列を持ったまま、入力を `:<command>` にする（ADR 0060 の決定 5）。
std::expected<CommandPalette, ExFailure> CommandPalette::filled(std::string_view command) const
{
    // 表示言語も写す（`?` の操作の一覧と `set language=` の説明が読む・V-1601 の M1）。
    auto input = CommandLine::empty(input_.catalog())
                     .with_fonts(input_.fonts())
                     .with_language(input_.language())
                     .with_typing_sounds(input_.typing_sounds())
                     .inserted(":" + std::string(command));
    if (!input)
    {
        return std::unexpected(input.error());
    }
    return refiltered(std::move(input).value());
}

CommandPalette CommandPalette::with_fonts(FontFamilies fonts) const
{
    return filtered(input_.with_fonts(std::move(fonts)), visible_, mode_, entries_);
}

bool CommandPalette::lists_only_new_file() const
{
    return count() == 1 && row(0).origin == std::optional{PaletteOrigin::new_file};
}

CommandPalette CommandPalette::extended(const std::vector<CommandChoice> &more) const
{
    if (more.empty())
    {
        return *this;
    }
    auto grown = std::make_shared<std::vector<CommandChoice>>();
    grown->reserve(entries_->size() + more.size());
    grown->insert(grown->end(), entries_->begin(), entries_->end());
    grown->insert(grown->end(), more.begin(), more.end());
    const auto kept = lists_only_new_file()
                          ? std::nullopt
                          : std::visit([this](const auto &result)
                                       { return entry_position(result, selected_); }, *result_);
    const CommandPalette next = filtered(input_, visible_, mode_, std::move(grown));
    const auto index =
        std::visit([this, kept](const auto &result)
                   { return carried_index(result, kept, selected_); }, *next.result_);
    return next.reselected(index);
}

CommandPalette CommandPalette::dropped(PaletteOrigin origin) const
{
    if (std::ranges::none_of(*entries_, [origin](const CommandChoice &choice)
                             { return choice.origin == std::optional{origin}; }))
    {
        return *this;
    }
    auto kept = std::make_shared<std::vector<CommandChoice>>();
    kept->reserve(entries_->size());
    std::ranges::copy_if(*entries_, std::back_inserter(*kept), [origin](const CommandChoice &choice)
                         { return choice.origin != std::optional{origin}; });
    return filtered(input_, visible_, mode_, std::move(kept));
}
} // namespace nenenib::core
