#include "NibrcOptions.hpp"

#include "DisplayLanguageNames.hpp"
#include "ExArgumentRanges.hpp"
#include "ExOptionLetter.hpp"
#include "ExResult.hpp"
#include "ExSettingsOf.hpp"
#include "FontSize.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace nenenib::core::detail
{
namespace
{
constexpr std::string_view set_prefix = "set ";
// 2 回あてても同じ値になる字の並びの option（決定 A）。
constexpr std::array<std::string_view, 2> list_options{"whichwrap", "clipboard"};

// 問いの答えを知らせに持たない字体の option（`fontsize` `guifont` `gfn`）の `key=value`。
[[nodiscard]] std::optional<std::string> font_text(std::string_view name,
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
    window.whichwrap = settings.whichwrap;
    return window;
}

std::vector<std::string> nibrc_option_names()
{
    std::vector<std::string> names;
    for (const std::string &candidate : ex_command_candidates())
    {
        if (!candidate.starts_with(set_prefix))
        {
            continue;
        }
        std::string name = candidate.substr(set_prefix.size());
        name = name.substr(0, name.find('='));
        if (!name.empty() && std::ranges::find(names, name) == names.end())
        {
            names.push_back(std::move(name));
        }
    }
    return names;
}

std::optional<std::string> nibrc_asked_value(std::string_view name, const EditorSettings &settings,
                                             const ExWindowState &window,
                                             const ThemeCatalog &themes)
{
    if (auto font = font_text(name, settings))
    {
        return font;
    }
    const std::string question = std::string(set_prefix) + std::string(name) + "?";
    const auto answer = evaluate_ex(question, settings, nibrc_window_of(settings, window), themes);
    if (!answer || ex_answer_kind(answer.value()) != ExAnswerKind::asked)
    {
        return std::nullopt;
    }
    return asked_text(answer.value(), settings);
}

std::optional<std::pair<std::string, std::string>> nibrc_spelling(std::string_view argument,
                                                                  const EditorSettings &settings,
                                                                  const ExWindowState &window,
                                                                  const ThemeCatalog &themes)
{
    const std::string_view name = nibrc_option_name(argument);
    for (const std::string_view prefix :
         {std::string_view{"inv"}, std::string_view{"no"}, std::string_view{}})
    {
        if (!name.starts_with(prefix) || name.size() == prefix.size())
        {
            continue;
        }
        const std::string_view typed = name.substr(prefix.size());
        const auto asked = nibrc_asked_value(typed, settings, window, themes);
        if (asked.has_value())
        {
            const std::string &text = asked.value();
            return std::pair{std::string(typed), text.substr(0, text.find('='))};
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

std::vector<NibrcDecided> nibrc_decided(std::string_view command, const EditorSettings &settings,
                                        const ExWindowState &window, const ThemeCatalog &themes)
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
        auto spelling = nibrc_spelling(argument, settings, window, themes);
        if (spelling.has_value())
        {
            auto [typed, key] = std::move(spelling).value();
            decided.emplace_back(std::move(key), std::move(typed), range);
        }
    }
    return decided;
}

NibrcOptionType nibrc_option_type(std::string_view typed, const EditorSettings &settings,
                                  const ExWindowState &window, const ThemeCatalog &themes)
{
    if (nibrc_asked_value("no" + std::string(typed), settings, window, themes).has_value())
    {
        return NibrcOptionType::flag;
    }
    const auto asked = nibrc_asked_value(typed, settings, window, themes).value_or("");
    const std::string_view key = std::string_view(asked).substr(0, asked.find('='));
    if (std::ranges::find(list_options, key) != list_options.end())
    {
        return NibrcOptionType::list;
    }
    const std::string_view value = nibrc_value_part(asked);
    const bool digits =
        !value.empty() &&
        std::ranges::all_of(value, [](char letter) { return letter >= '0' && letter <= '9'; });
    return digits ? NibrcOptionType::number : NibrcOptionType::text;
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

bool nibrc_moves_value(std::string_view argument, const EditorSettings &settings,
                       const ExWindowState &window, const ThemeCatalog &themes)
{
    const auto spelling = nibrc_spelling(argument, settings, window, themes);
    if (!spelling.has_value())
    {
        return false;
    }
    const NibrcArgumentForm form = nibrc_argument_form(argument);
    switch (nibrc_option_type(spelling.value().first, settings, window, themes))
    {
    case NibrcOptionType::flag:
        return form == NibrcArgumentForm::toggled;
    case NibrcOptionType::number:
        return form == NibrcArgumentForm::operated;
    case NibrcOptionType::list:
    case NibrcOptionType::text:
        return false;
    }
    std::unreachable();
}

bool nibrc_asks(std::string_view argument, const EditorSettings &settings,
                const ExWindowState &window, const ThemeCatalog &themes)
{
    const std::string line = std::string(set_prefix) + std::string(argument);
    const auto answer = evaluate_ex(line, settings, nibrc_window_of(settings, window), themes);
    if (!answer || ex_answer_kind(answer.value()) != ExAnswerKind::asked)
    {
        return false;
    }
    if (argument.ends_with('?') || argument.find('=') != std::string_view::npos)
    {
        return argument.ends_with('?');
    }
    const auto spelling = nibrc_spelling(argument, settings, window, themes);
    return !spelling.has_value() || nibrc_option_type(spelling.value().first, settings, window,
                                                      themes) != NibrcOptionType::flag;
}

std::string_view nibrc_value_part(std::string_view asked) noexcept
{
    const std::size_t equals = asked.find('=');
    return equals == std::string_view::npos ? std::string_view{} : asked.substr(equals + 1);
}
} // namespace nenenib::core::detail
