#include "Nibrc.hpp"

#include "NibrcLimits.hpp"
#include "NibrcLines.hpp"
#include "NibrcOptions.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
// 鍵の値を最後に決めた引数（ファイルの先頭からの範囲と打った綴り・`:colorscheme` は綴りが空）。
using Decider = std::pair<OffsetRange, std::string>;
using Deciders = std::map<std::string, Decider, std::less<>>;
// 置き換え（ファイルの先頭からの範囲と新しい字）。
using Replacement = std::pair<OffsetRange, std::string>;

constexpr std::string_view colorscheme_key = "colorscheme";

[[nodiscard]] OffsetRange shifted(OffsetRange range, std::size_t by) noexcept
{
    return OffsetRange{Offset{range.begin.value + by}, Offset{range.end.value + by}};
}

// 誤りのある行の番号（警告の行は書き直す）。
[[nodiscard]] std::set<std::size_t> error_lines(const NibrcOverlay &overlay)
{
    std::set<std::size_t> lines;
    for (const NibrcIssue &issue : overlay.issues)
    {
        if (issue.severity == DiagnosticSeverity::error)
        {
            lines.insert(issue.line);
        }
    }
    return lines;
}

[[nodiscard]] Deciders deciders_of(std::string_view bytes, const EditorSettings &before,
                                   const ExWindowState &window, const ThemeCatalog &themes)
{
    const auto errors = error_lines(nibrc_overlay(bytes, before, window, themes));
    Deciders deciders;
    for (const NibrcLine &line : nibrc_lines(bytes).lines)
    {
        if (line.kind != NibrcLineKind::command || errors.contains(line.number))
        {
            continue;
        }
        for (auto &[key, typed, range] :
             detail::nibrc_decided(nibrc_command(bytes, line), before, window, themes))
        {
            deciders.insert_or_assign(std::move(key),
                                      Decider{shifted(range, line.command), std::move(typed)});
        }
    }
    return deciders;
}

// 打った綴りの引数を after の値で書いた字（before と同じ値なら値なし）。真偽は `name` か
// `noname`（`no{name}?` が問いになる option だけ）、ほかは `name=<値>`。
[[nodiscard]] std::optional<std::string> argument_text(std::string_view typed,
                                                       const NibrcChange &change,
                                                       const ExWindowState &window,
                                                       const ThemeCatalog &themes)
{
    const EditorSettings &after = change.after;
    const auto was = detail::nibrc_asked_value(typed, change.before, window, themes);
    const auto now = detail::nibrc_asked_value(typed, after, window, themes);
    if (!now.has_value() || was == now)
    {
        return std::nullopt;
    }
    const std::string_view value = detail::nibrc_value_part(now.value());
    const std::string negated = "no" + std::string(typed);
    if (detail::nibrc_asked_value(negated, after, window, themes).has_value() &&
        (value == "on" || value == "off"))
    {
        return value == "on" ? std::string(typed) : negated;
    }
    return std::string(typed) + "=" + std::string(value);
}

[[nodiscard]] std::optional<std::string> theme_text(const EditorSettings &before,
                                                    const EditorSettings &after)
{
    if (before.theme == after.theme || !after.theme.has_value())
    {
        return std::nullopt;
    }
    return std::string(after.theme.value().name());
}
} // namespace

std::string nibrc_rewritten(std::string_view bytes, const NibrcChange &change,
                            const ExWindowState &window, const ThemeCatalog &themes)
{
    std::string text(bytes);
    if (bytes.size() > nibrc_byte_limit)
    {
        return text;
    }
    std::vector<Replacement> replacements;
    for (const auto &[key, decider] : deciders_of(bytes, change.before, window, themes))
    {
        const auto written = key == colorscheme_key
                                 ? theme_text(change.before, change.after)
                                 : argument_text(decider.second, change, window, themes);
        if (written.has_value())
        {
            replacements.emplace_back(decider.first, written.value());
        }
    }
    std::ranges::sort(replacements, std::greater<>{},
                      [](const Replacement &replacement)
                      { return replacement.first.begin.value; });
    for (const auto &[range, written] : replacements)
    {
        text.replace(range.begin.value, range.end.value - range.begin.value, written);
    }
    return text;
}
} // namespace nenenib::core
