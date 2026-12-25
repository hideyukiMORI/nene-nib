#include "SearchLine.hpp"

#include <string>
#include <utility>

namespace nenenib::core
{
namespace
{
// preset を置いてキャレットを末尾に置いた入力。1 行の入力にならなければ空。
[[nodiscard]] InputText preset_input(std::string_view preset)
{
    const InputText empty{std::string{}, Offset{0}};
    auto filled = inserted_input(empty, preset);
    return filled && !overflows(filled.value()) ? std::move(filled).value() : empty;
}
} // namespace

SearchLine::SearchLine(InputText input, InputLinePrompt prompt)
    : input_(std::move(input)), prompt_(prompt)
{
}

SearchLine SearchLine::opened(VimSearchDirection direction)
{
    return SearchLine(InputText{std::string{}, Offset{0}}, direction == VimSearchDirection::forward
                                                               ? InputLinePrompt::search_forward
                                                               : InputLinePrompt::search_backward);
}

SearchLine SearchLine::opened_find(std::string_view preset)
{
    return SearchLine(preset_input(preset), InputLinePrompt::find);
}

SearchLine SearchLine::opened_replace_with(std::string_view preset)
{
    return SearchLine(preset_input(preset), InputLinePrompt::replace_with);
}

SearchLine SearchLine::opened_rename(std::string_view preset)
{
    return SearchLine(preset_input(preset), InputLinePrompt::rename);
}

SearchLine SearchLine::opened_explorer(VimSearchDirection direction)
{
    return SearchLine(InputText{std::string{}, Offset{0}},
                      direction == VimSearchDirection::forward
                          ? InputLinePrompt::explorer_forward
                          : InputLinePrompt::explorer_backward);
}

SearchLine SearchLine::opened_wrap_abbreviation()
{
    return SearchLine(InputText{std::string{}, Offset{0}}, InputLinePrompt::wrap_abbreviation);
}

SearchLine SearchLine::opened_new_file()
{
    return SearchLine(InputText{std::string{}, Offset{0}}, InputLinePrompt::explorer_new_file);
}

SearchLine SearchLine::opened_new_folder()
{
    return SearchLine(InputText{std::string{}, Offset{0}}, InputLinePrompt::explorer_new_folder);
}

SearchLine SearchLine::opened_entry_rename(std::string_view preset)
{
    return SearchLine(preset_input(preset), InputLinePrompt::explorer_rename);
}

SearchLine SearchLine::opened_go_to_line()
{
    return SearchLine(InputText{std::string{}, Offset{0}}, InputLinePrompt::go_to_line);
}

std::string_view SearchLine::text() const noexcept
{
    return input_.text;
}

Offset SearchLine::caret() const noexcept
{
    return input_.caret;
}

bool SearchLine::overflowed() const noexcept
{
    return overflows(input_);
}

VimSearchDirection SearchLine::direction() const noexcept
{
    return prompt_ == InputLinePrompt::search_backward ||
                   prompt_ == InputLinePrompt::explorer_backward
               ? VimSearchDirection::backward
               : VimSearchDirection::forward;
}

char SearchLine::separator() const noexcept
{
    if (prompt_ == InputLinePrompt::search_forward)
    {
        return '/';
    }
    return prompt_ == InputLinePrompt::search_backward ? '?' : '\0';
}

InputLinePrompt SearchLine::prompt() const noexcept
{
    return prompt_;
}

std::expected<SearchLine, ExFailure> SearchLine::inserted(std::string_view text) const
{
    // Vim の `/` `?` の行は Tab を文字として入れる（Vim の nextwild は検索の行で補完を持たず、
    // Tab をふつうの文字に返す・#1643）。通常モードの「検索: 」などは今のまま断る。
    const bool vim_search =
        prompt_ == InputLinePrompt::search_forward || prompt_ == InputLinePrompt::search_backward;
    auto next = vim_search ? inserted_tab_input(input_, text) : inserted_input(input_, text);
    if (!next)
    {
        return std::unexpected(next.error());
    }
    return SearchLine(std::move(next).value(), prompt_);
}

SearchLine SearchLine::edited(CommandEdit edit) const
{
    // 補完は無い（却下した選択肢の 4 行目）。Tab の 2 つは文字列もキャレットも変えない。
    return SearchLine(edited_input(input_, edit), prompt_);
}

bool SearchLine::recalls(const InputHistory &history, CommandEdit direction) const
{
    return history.stepped(input_, history_walk_, direction).has_value();
}

SearchLine SearchLine::recalled(const InputHistory &history, CommandEdit direction) const
{
    const auto walk = history.stepped(input_, history_walk_, direction);
    if (!walk.has_value())
    {
        return *this;
    }
    SearchLine line(history.shown(walk.value(), separator()), prompt_);
    line.history_walk_ = walk;
    return line;
}
} // namespace nenenib::core
