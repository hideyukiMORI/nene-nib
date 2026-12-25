#include "NibrcOptions.hpp"

#include "DisplayLanguageNames.hpp"
#include "ExArgumentRanges.hpp"
#include "ExOptionLetter.hpp"
#include "ExResult.hpp"
#include "ExSettingsOf.hpp"
#include "FontSize.hpp"
#include "VimOptions.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace nenenib::core::detail
{
namespace
{
constexpr std::string_view set_prefix = "set ";

// 問いの答えの知らせに値が載らない option の `key=value`: 字体（`fontsize` `guifont` `gfn`）と、
// 長い経路を知らせが切り詰める `root`（#2483）。
[[nodiscard]] std::optional<std::string> stored_text(std::string_view name,
                                                     const EditorSettings &settings)
{
    if (name == "fontsize")
    {
        return "fontsize=" + font_size_text(settings.font_size);
    }
    if (name == "guifont" || name == "gfn")
    {
        return "guifont=" + std::string(settings.font_family.text()) + ":h" +
               font_size_text(settings.font_size);
    }
    if (name == "root")
    {
        return "root=" + (settings.root.has_value() ? std::string(settings.root.value().text())
                                                    : std::string{});
    }
    return std::nullopt;
}

// 値を置かない答えの `key=value`。知らせを持たない controller の問い（`clipboard?` `lsp?`
// `language?`）は今の設定から同じ形を作る。
[[nodiscard]] std::optional<std::string> asked_text(const ExResult &result,
                                                    const EditorSettings &settings)
{
    if (result.clipboard.has_value())
    {
        return std::string(settings.clipboard_unnamed ? "clipboard=unnamed" : "clipboard=");
    }
    if (result.lsp.has_value())
    {
        return std::string(settings.lsp ? "lsp=on" : "lsp=off");
    }
    if (result.display_language.has_value())
    {
        return "language=" + std::string(display_language_choice_name(settings.ui_language));
    }
    const std::string_view message = result.message.text();
    if (message.find('=') == std::string_view::npos)
    {
        return std::nullopt;
    }
    return std::string(message);
}
} // namespace

ExWindowState nibrc_window_of(const EditorSettings &settings, ExWindowState window)
{
    window.indent = settings.indent;
    window.local_indent = IndentOverride{};
    window.whichwrap = settings.whichwrap;
    return window;
}

std::optional<std::string> nibrc_asked_value(std::string_view name, const EditorSettings &settings,
                                             const ExWindowState &window,
                                             const ThemeCatalog &themes)
{
    if (auto stored = stored_text(name, settings))
    {
        return stored;
    }
    const std::string question = std::string(set_prefix) + std::string(name) + "?";
    const auto answer = evaluate_ex(question, settings, nibrc_window_of(settings, window), themes);
    if (!answer || ex_answer_kind(answer.value()) != ExAnswerKind::asked)
    {
        return std::nullopt;
    }
    return asked_text(answer.value(), settings);
}

std::optional<std::pair<std::string, std::string>> nibrc_spelling(std::string_view argument)
{
    const std::string_view name = nibrc_option_name(argument);
    for (const std::string_view prefix :
         {std::string_view{}, std::string_view{"no"}, std::string_view{"inv"}})
    {
        if (!name.starts_with(prefix) || name.size() == prefix.size())
        {
            continue;
        }
        const std::string_view typed = name.substr(prefix.size());
        if (const auto row = vim_option_named(typed))
        {
            return std::pair{std::string(typed), std::string(row.value().name)};
        }
        if (vim_option_known(typed))
        {
            return std::pair{std::string(typed), std::string(typed)};
        }
    }
    return std::nullopt;
}

std::string_view nibrc_option_name(std::string_view argument) noexcept
{
    // Nib の機能の名前（`idleplay_ink`）は `_` を含む。
    const auto stop = std::ranges::find_if_not(
        argument, [](char letter) { return ex_option_letter(letter) || letter == '_'; });
    return argument.substr(0, static_cast<std::size_t>(stop - argument.begin()));
}

std::vector<NibrcDecided> nibrc_decided(std::string_view command)
{
    if (const auto scheme = ex_colorscheme_argument_range(command))
    {
        return {NibrcDecided{"colorscheme", std::string{}, scheme.value()}};
    }
    std::vector<NibrcDecided> decided;
    for (const OffsetRange &range :
         ex_set_argument_ranges(command).value_or(std::vector<OffsetRange>{}))
    {
        const auto argument =
            command.substr(range.begin.value, range.end.value - range.begin.value);
        auto spelling = nibrc_spelling(argument);
        if (spelling.has_value())
        {
            auto [typed, key] = std::move(spelling).value();
            decided.emplace_back(std::move(key), std::move(typed), range);
        }
    }
    return decided;
}

VimOptionType nibrc_option_type(std::string_view typed) noexcept
{
    // `features=` の名前は表に無く、どれも真偽。
    const auto row = vim_option_named(typed);
    return row.has_value() ? row.value().type : VimOptionType::flag;
}

NibrcArgumentForm nibrc_argument_form(std::string_view argument) noexcept
{
    const std::string_view name = nibrc_option_name(argument);
    const std::string_view rest = argument.substr(name.size());
    if (rest.starts_with("+=") || rest.starts_with("-=") || rest.starts_with("^="))
    {
        return NibrcArgumentForm::operated;
    }
    if (rest.starts_with('!') || name.starts_with("inv"))
    {
        return NibrcArgumentForm::toggled;
    }
    return NibrcArgumentForm::assigned;
}

bool nibrc_moves_value(std::string_view argument)
{
    const auto spelling = nibrc_spelling(argument);
    if (!spelling.has_value())
    {
        return false;
    }
    const NibrcArgumentForm form = nibrc_argument_form(argument);
    switch (nibrc_option_type(spelling.value().first))
    {
    case VimOptionType::flag:
        return form == NibrcArgumentForm::toggled;
    case VimOptionType::number:
        return form == NibrcArgumentForm::operated;
    // 並びと字の並びの `+=` `-=` `^=` は 2 回あてても同じ値になる（決定 A）。文字列と閉じた値の 1
    // つは動かす書き方を評価が持たない。
    case VimOptionType::text:
    case VimOptionType::choice:
    case VimOptionType::list:
    case VimOptionType::letters:
        return false;
    }
    std::unreachable();
}

bool nibrc_asks(std::string_view argument, const EditorSettings &settings,
                const ExWindowState &window, const ThemeCatalog &themes)
{
    const std::string line = std::string(set_prefix) + std::string(argument);
    const auto answer = evaluate_ex(line, settings, nibrc_window_of(settings, window), themes);
    // 受けて効かないと知らせた物（`set all` は一覧で、まだ無い物・#2336）は問いではない。
    if (!answer || ex_answer_kind(answer.value()) != ExAnswerKind::asked ||
        !answer.value().unapplied.empty())
    {
        return false;
    }
    if (argument.ends_with('?') || argument.find('=') != std::string_view::npos)
    {
        return argument.ends_with('?');
    }
    const auto spelling = nibrc_spelling(argument);
    return !spelling.has_value() ||
           nibrc_option_type(spelling.value().first) != VimOptionType::flag;
}

std::string_view nibrc_value_part(std::string_view asked) noexcept
{
    const std::size_t equals = asked.find('=');
    return equals == std::string_view::npos ? std::string_view{} : asked.substr(equals + 1);
}
} // namespace nenenib::core::detail
