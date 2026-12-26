#include "CommandLine.hpp"

#include "AsciiCase.hpp"
#include "CommandLayout.hpp"
#include "ExResult.hpp"
#include "FontValueCandidates.hpp"
#include "InputText.hpp"
#include "ListWindow.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
// UTF-8 の続きのバイト（10xxxxxx）。共通の接頭辞をコードポイントの途中で切らないために読む。
[[nodiscard]] constexpr bool continuation_byte(char byte) noexcept
{
    return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

// 候補の共通の接頭辞の長さ（ADR 0150 の決定 3）。ASCII の大文字小文字は畳んで比べ（#696 の
// AsciiCase）、コードポイントの途中では切らない。埋める文字は最初の候補のバイト（候補の表示の
// 大文字小文字）。
[[nodiscard]] std::size_t common_prefix_size(const std::vector<std::string> &candidates)
{
    const std::string_view head = candidates.front();
    std::size_t size = head.size();
    for (const std::string &other : candidates)
    {
        const std::string_view kept = head.substr(0, size);
        const auto found =
            std::ranges::mismatch(kept, std::string_view(other), {}, ascii_folded, ascii_folded);
        size = static_cast<std::size_t>(found.in1 - kept.begin());
    }
    while (size > 0 && size < head.size() && continuation_byte(head[size]))
    {
        --size;
    }
    return size;
}
// 巡回の次の位置。at が空（打った元の文字）なら先頭（逆は末尾）、端の次は空（元の文字）。
[[nodiscard]] std::optional<std::size_t> cycled_index(std::optional<std::size_t> at,
                                                      std::size_t count, bool backwards) noexcept
{
    const std::size_t last = count - 1;
    if (!at.has_value())
    {
        return backwards ? last : 0;
    }
    if (at.value() == (backwards ? 0 : last))
    {
        return std::nullopt;
    }
    return backwards ? at.value() - 1 : at.value() + 1;
}
} // namespace

CommandLine::CommandLine(std::string text, Offset caret, ThemeCatalog themes, FontFamilies fonts,
                         DisplayLanguage language, TypingSoundMaterial typing_sounds)
    : text_(std::move(text)), caret_(caret), completion_rows_(command_completion_row_limit),
      themes_(std::move(themes)), fonts_(std::move(fonts)), language_(language),
      typing_sounds_(typing_sounds)
{
}

CommandLine CommandLine::empty(ThemeCatalog themes)
{
    return CommandLine({}, Offset{0}, std::move(themes), FontFamilies::none(),
                       DisplayLanguage::japanese, TypingSoundMaterial::absent);
}

const FontFamilies &CommandLine::fonts() const & noexcept
{
    return fonts_;
}

CommandLine CommandLine::with_fonts(FontFamilies fonts) const
{
    CommandLine next = *this;
    next.fonts_ = std::move(fonts);
    return next;
}

CommandLine CommandLine::with_typing_sounds(TypingSoundMaterial material) const
{
    CommandLine next = *this;
    next.typing_sounds_ = material;
    return next;
}

TypingSoundMaterial CommandLine::typing_sounds() const noexcept
{
    return typing_sounds_;
}

CommandLine CommandLine::with_font_size(FontSize size) const
{
    CommandLine next = *this;
    next.font_size_ = size;
    return next;
}

CommandLine CommandLine::with_language(DisplayLanguage language) const
{
    CommandLine next = *this;
    next.language_ = language;
    return next;
}

DisplayLanguage CommandLine::language() const noexcept
{
    return language_;
}

const ThemeCatalog &CommandLine::catalog() const & noexcept
{
    return themes_;
}

std::string_view CommandLine::text() const noexcept
{
    return text_;
}

Offset CommandLine::caret() const noexcept
{
    return caret_;
}

bool CommandLine::overflowed() const noexcept
{
    return lost_ || text_.size() > input_line_limit;
}

InputText CommandLine::input() const
{
    return InputText{text_, caret_, lost_};
}

std::vector<std::string> CommandLine::completions() const
{
    const auto &prefix = completion_seed_.has_value() ? completion_seed_.value() : text_;
    return command_completions(prefix, themes_, fonts_, typing_sounds_);
}

std::optional<std::size_t> CommandLine::completion_index() const noexcept
{
    if (!completion_seed_.has_value())
    {
        return std::nullopt;
    }
    return completion_index_;
}

bool CommandLine::cycles_completions() const
{
    return completion_seed_.has_value() && completions().size() > 1;
}

std::size_t CommandLine::completion_first() const noexcept
{
    return completion_first_;
}

std::size_t CommandLine::completion_rows() const noexcept
{
    return completion_rows_;
}

CommandLine CommandLine::with_completion_rows(std::size_t rows) const
{
    CommandLine next = *this;
    next.completion_rows_ = std::max(rows, std::size_t{1});
    next.completion_first_ =
        list_window_first(completion_first_, completion_index().value_or(completion_first_),
                          next.completion_rows_, completions().size());
    return next;
}

std::expected<CommandLine, ExFailure> CommandLine::inserted(std::string_view text) const
{
    // 文字列とキャレットの規則は検索の入力行と共用する（ADR 0032 の決定 1・ARC-001）。
    auto next = inserted_input(input(), text);
    if (!next)
    {
        return std::unexpected(next.error());
    }
    const auto caret = next.value().caret;
    const bool lost = next.value().lost;
    CommandLine line(std::move(next).value().text, caret, themes_, fonts_, language_,
                     typing_sounds_);
    line.completion_rows_ = completion_rows_;
    line.lost_ = lost;
    return line;
}

CommandLine CommandLine::completed(CommandEdit direction) const
{
    const auto candidates = completions();
    if (candidates.empty())
    {
        // 候補が無くても Tab は履歴の歩きを終える（その内容が次の接頭辞・#725）。
        CommandLine next = *this;
        next.history_walk_.reset();
        return next;
    }
    if (completion_seed_.has_value())
    {
        return cycled(candidates, direction);
    }
    if (text_ == fontsize_command && font_size_.has_value())
    {
        return current_font_size(candidates, font_size_.value());
    }
    const auto common = common_prefix_size(candidates);
    if (common <= text_.size())
    {
        return cycled(candidates, direction);
    }
    std::string filled = candidates.front().substr(0, common);
    const Offset caret{filled.size()};
    CommandLine next(std::move(filled), caret, themes_, fonts_, language_, typing_sounds_);
    next.completion_rows_ = completion_rows_;
    next.lost_ = lost_;
    return next;
}

// 候補は段の格子を小さい順に並べた列（command_completions）。今の値より小さい段の数が、今の値の段
// （あれば）の位置。段の上に無い値（`:set fontsize=13.3`）は、その下の段に置いて次の Tab が上の段へ
// 着く。
CommandLine CommandLine::current_font_size(const std::vector<std::string> &candidates,
                                           FontSize size) const
{
    const auto steps = font_size_steps();
    const auto below = static_cast<std::size_t>(std::ranges::count_if(
        steps, [size](FontSize step) { return step.points() < size.points(); }));
    const bool on_step = below < steps.size() && steps.at(below).points() == size.points();
    const std::size_t at = on_step || below == 0 ? below : below - 1;
    std::string shown = std::string(fontsize_command) + font_size_text(size);
    const Offset caret{shown.size()};
    CommandLine next(std::move(shown), caret, themes_, fonts_, language_, typing_sounds_);
    next.completion_seed_ = text_;
    next.completion_index_ = std::min(at, candidates.size() - 1);
    next.completion_rows_ = completion_rows_;
    next.lost_ = lost_;
    next.completion_first_ = list_window_first(completion_first_, next.completion_index_.value(),
                                               completion_rows_, candidates.size());
    return next;
}

// 巡回の 1 歩。元の文字 → 先頭（Shift+Tab は末尾）→ … → 末尾（Shift+Tab は先頭）→ 元の文字。
CommandLine CommandLine::cycled(const std::vector<std::string> &candidates,
                                CommandEdit direction) const
{
    const auto index = cycled_index(completion_seed_.has_value() ? completion_index_ : std::nullopt,
                                    candidates.size(), direction == CommandEdit::complete_previous);
    std::string seed = completion_seed_.value_or(text_);
    std::string shown = index.has_value() ? candidates[index.value()] : seed;
    const Offset caret{shown.size()};
    CommandLine next(std::move(shown), caret, themes_, fonts_, language_, typing_sounds_);
    next.completion_seed_ = std::move(seed);
    next.completion_index_ = index;
    next.completion_rows_ = completion_rows_;
    next.lost_ = lost_;
    next.completion_first_ = list_window_first(completion_first_, index.value_or(completion_first_),
                                               completion_rows_, candidates.size());
    return next;
}

CommandLine CommandLine::edited(CommandEdit edit) const
{
    switch (edit)
    {
    case CommandEdit::complete_next:
    case CommandEdit::complete_previous:
        return completed(edit);
    case CommandEdit::page_previous:
    case CommandEdit::page_next:
    case CommandEdit::list_first:
    case CommandEdit::list_last:
        // `:` の行の一覧の送りは無い（ADR 0150 の決定 3）。
    case CommandEdit::history_previous:
    case CommandEdit::history_next:
    case CommandEdit::history_older:
    case CommandEdit::history_newer:
        // 履歴は recalled が歩く（履歴を持つのは application の状態・#725）。
    case CommandEdit::register_paste:
    case CommandEdit::cursor_big_word:
        // レジスタの待ちは application が持つ（#2192）。
        return *this;
    case CommandEdit::left:
    case CommandEdit::right:
    case CommandEdit::home:
    case CommandEdit::end:
    case CommandEdit::line_start:
    case CommandEdit::line_end:
    case CommandEdit::word_left:
    case CommandEdit::word_right:
    case CommandEdit::backspace:
    case CommandEdit::erase:
    case CommandEdit::erase_word:
    case CommandEdit::erase_to_start:
        break;
    }
    InputText next = edited_input(input(), edit);
    const auto caret = next.caret;
    CommandLine line(std::move(next.text), caret, themes_, fonts_, language_, typing_sounds_);
    line.completion_rows_ = completion_rows_;
    line.lost_ = next.lost;
    return line;
}

bool CommandLine::recalls(const InputHistory &history, CommandEdit direction) const
{
    return history.stepped(input(), history_walk_, direction).has_value();
}

CommandLine CommandLine::recalled(const InputHistory &history, CommandEdit direction) const
{
    const auto walk = history.stepped(input(), history_walk_, direction);
    if (!walk.has_value())
    {
        return *this;
    }
    InputText shown = history.shown(walk.value());
    const auto caret = shown.caret;
    CommandLine line(std::move(shown.text), caret, themes_, fonts_, language_, typing_sounds_);
    line.completion_rows_ = completion_rows_;
    line.lost_ = shown.lost;
    line.history_walk_ = walk;
    return line;
}
} // namespace nenenib::core
