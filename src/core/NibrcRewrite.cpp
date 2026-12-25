#include "Nibrc.hpp"

#include "FontSize.hpp"
#include "NibrcLimits.hpp"
#include "NibrcLines.hpp"
#include "NibrcMapLines.hpp"
#include "NibrcOptions.hpp"
#include "NibrcReplacement.hpp"
#include "NibrcRewrite.hpp"
#include "SettingsRows.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
using detail::NibrcReplacement;
// 鍵の値を最後に決めた引数（行の番号・ファイルの先頭からの範囲・打った綴り・`:colorscheme` は綴りが
// 空）。
using Decider = std::tuple<std::size_t, OffsetRange, std::string>;
using Deciders = std::map<std::string, Decider, std::less<>>;
// 値の字を引く窓の状態と配色の一覧。
using Places = std::pair<const ExWindowState &, const ThemeCatalog &>;
// 行が決めている値と、書きたい値。
using Layers = std::pair<const EditorSettings &, const EditorSettings &>;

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

[[nodiscard]] Deciders deciders_of(std::string_view bytes, const std::set<std::size_t> &errors)
{
    Deciders deciders;
    for (const NibrcLine &line : nibrc_lines(bytes).lines)
    {
        if (line.kind != NibrcLineKind::command || errors.contains(line.number))
        {
            continue;
        }
        for (auto &[key, typed, range] : detail::nibrc_decided(nibrc_command(bytes, line)))
        {
            deciders.insert_or_assign(
                std::move(key),
                Decider{line.number, shifted(range, line.command), std::move(typed)});
        }
    }
    return deciders;
}

// 字体の引数。`:h` の無い行（`guifont=Consolas`）は大きさを決めていないので、名前だけを書く。
[[nodiscard]] std::string font_argument(std::string_view typed, std::string_view written,
                                        const EditorSettings &line, const EditorSettings &after)
{
    const std::string named = std::string(typed) + "=" + std::string(after.font_family.text());
    if (written.find(":h") != std::string_view::npos)
    {
        return named + ":h" + font_size_text(after.font_size);
    }
    return line.font_family.text() == after.font_family.text() ? std::string(written) : named;
}

// 鍵の値の字 `key=value`（`:colorscheme` は配色の名前・「Windows に合わせる」は行の書き方が無いので
// 値なし）。
[[nodiscard]] std::optional<std::string>
value_text(std::string_view key, const EditorSettings &settings, const Places &places)
{
    if (key == colorscheme_key)
    {
        return settings.theme.has_value()
                   ? std::optional{std::string(settings.theme.value().name())}
                   : std::nullopt;
    }
    return detail::nibrc_asked_value(key, settings, places.first, places.second);
}

// 打った綴り typed の引数を after の値 now（`key=value`）で書いた字。真偽は `name` か `noname`
// （`no{name}?` が問いになる option だけ）、ほかは `name=<値>`。
[[nodiscard]] std::string argument_text(std::string_view typed, std::string_view now,
                                        const EditorSettings &after, const Places &places)
{
    const std::string_view value = detail::nibrc_value_part(now);
    const std::string negated = "no" + std::string(typed);
    if (detail::nibrc_asked_value(negated, after, places.first, places.second).has_value() &&
        (value == "on" || value == "off"))
    {
        return value == "on" ? std::string(typed) : negated;
    }
    return std::string(typed) + "=" + std::string(value);
}

// 書いた字の 1 行だけを after に重ねて after のままか（知らせの字を切り詰める長い `root=` や、
// 行の字にすると読めない値を書かない）。
[[nodiscard]] bool holds(const std::string &command, const EditorSettings &after,
                         const ExWindowState &window, const ThemeCatalog &themes)
{
    const auto overlay = nibrc_overlay(command, after, window, themes);
    return error_lines(overlay).empty() && same_settings(overlay.settings, after);
}

// 1 つの鍵の、行の綴りのままの引数の字。書けない値・書いても after にならない字は値なし。
[[nodiscard]] std::optional<std::string> decided_text(const Deciders::value_type &entry,
                                                      std::string_view written,
                                                      const Layers &layers, const Places &places)
{
    const auto &[key, decider] = entry;
    const auto &[line, after] = layers;
    const std::string &typed = std::get<2>(decider);
    const auto now = value_text(key, after, places);
    if (!now.has_value())
    {
        return std::nullopt;
    }
    const bool theme = key == colorscheme_key;
    const bool font = typed == "guifont" || typed == "gfn";
    std::string text = theme  ? now.value()
                       : font ? font_argument(typed, written, line, after)
                              : argument_text(typed, now.value(), after, places);
    if (text == written ||
        holds((theme ? "colorscheme " : "set ") + text, after, places.first, places.second))
    {
        return text;
    }
    return std::nullopt;
}

[[nodiscard]] std::vector<NibrcReplacement> option_replacements(std::string_view bytes,
                                                                const std::set<std::size_t> &errors,
                                                                const NibrcChange &change,
                                                                const Places &places)
{
    // 行が決めている値。土台を既定に固定するので、前に読んだ中身の値と比べられる。
    const EditorSettings lines =
        nibrc_overlay(bytes, default_editor_settings(), places.first, places.second).settings;
    std::vector<NibrcReplacement> replacements;
    for (const auto &entry : deciders_of(bytes, errors))
    {
        const std::string &key = entry.first;
        const auto &[line, range, typed] = entry.second;
        const std::string held = value_text(key, lines, places).value_or(std::string{});
        const bool fresh =
            value_text(key, change.before, places) != value_text(key, change.after, places);
        if (!fresh && !detail::nibrc_still_pending(change, key, held))
        {
            continue;
        }
        const auto written = bytes.substr(range.begin.value, range.end.value - range.begin.value);
        replacements.push_back({line, range,
                                decided_text(entry, written, {lines, change.after}, places), key,
                                held, fresh});
    }
    return replacements;
}

[[nodiscard]] std::size_t earliest(std::size_t found, std::size_t line) noexcept
{
    return found == 0 || line == 0 ? std::max(found, line) : std::min(found, line);
}

// 置き換えを後ろから当てる。字の無い置き換え（書き直せない行）と without の行は当てない。もう同じ
// 字の所は書き直しに数えない。
[[nodiscard]] NibrcRewrite applied(std::string_view bytes,
                                   const std::vector<NibrcReplacement> &replacements,
                                   const std::set<std::size_t> &without)
{
    NibrcRewrite rewrite{std::string(bytes)};
    for (const auto &[line, range, text, key, held, fresh] : replacements)
    {
        const std::size_t told = fresh ? line : 0;
        if (!text.has_value() || without.contains(line))
        {
            rewrite.kept = earliest(rewrite.kept, told);
            continue;
        }
        const std::size_t length = range.end.value - range.begin.value;
        if (text.value() == bytes.substr(range.begin.value, length))
        {
            continue;
        }
        rewrite.rewritten = earliest(rewrite.rewritten, line);
        rewrite.fresh = earliest(rewrite.fresh, told);
        rewrite.pending.insert_or_assign(key, held);
        rewrite.bytes.replace(range.begin.value, length, text.value());
    }
    return rewrite;
}
} // namespace

NibrcRewrite nibrc_rewritten(std::string_view bytes, const NibrcChange &change,
                             const ExWindowState &window, const ThemeCatalog &themes)
{
    if (bytes.size() > nibrc_byte_limit)
    {
        return NibrcRewrite{std::string(bytes)};
    }
    const auto errors = error_lines(nibrc_overlay(bytes, change.before, window, themes));
    auto replacements = option_replacements(bytes, errors, change, {window, themes});
    std::ranges::move(detail::nibrc_map_replacements(bytes, errors, change),
                      std::back_inserter(replacements));
    if (replacements.empty())
    {
        return NibrcRewrite{std::string(bytes)};
    }
    std::ranges::sort(replacements, std::greater<>{}, [](const NibrcReplacement &replacement)
                      { return replacement.range.begin.value; });
    NibrcRewrite rewrite = applied(bytes, replacements, {});
    // 書き直しで読めなくなった行（1 行の上限を超えたなど）は書き直さない。行の番号は動かない。
    std::set<std::size_t> broken =
        error_lines(nibrc_overlay(rewrite.bytes, change.before, window, themes));
    std::erase_if(broken, [&errors](std::size_t line) { return errors.contains(line); });
    if (!broken.empty())
    {
        rewrite = applied(bytes, replacements, broken);
    }
    return rewrite.bytes.size() > nibrc_byte_limit
               ? NibrcRewrite{std::string(bytes), 0, earliest(rewrite.kept, rewrite.fresh)}
               : rewrite;
}

std::vector<std::size_t> nibrc_settings_lines(std::string_view bytes,
                                              const EditorSettings &settings,
                                              const ExWindowState &window,
                                              const ThemeCatalog &themes)
{
    std::vector<std::size_t> lines(settings_rows.size(), 0);
    if (bytes.size() > nibrc_byte_limit)
    {
        return lines;
    }
    const auto deciders =
        deciders_of(bytes, error_lines(nibrc_overlay(bytes, settings, window, themes)));
    const auto line_of = [&deciders](std::string_view key) -> std::size_t
    {
        const auto found = deciders.find(key);
        return found == deciders.end() ? 0 : std::get<0>(found->second);
    };
    const auto font = deciders.find("guifont");
    std::size_t sized = 0;
    if (font != deciders.end())
    {
        const auto &[line, range, typed] = font->second;
        const auto written = bytes.substr(range.begin.value, range.end.value - range.begin.value);
        sized = written.find(":h") == std::string_view::npos ? 0 : line;
    }
    std::ranges::transform(settings_rows, lines.begin(),
                           [&](const SettingsRow &row)
                           {
                               const auto name = settings_row_set_name(row.subject);
                               return name == "fontsize" ? std::max(line_of(name), sized)
                                                         : line_of(name);
                           });
    return lines;
}

std::size_t nibrc_mapping_line(std::string_view bytes, const ExMapRequest &request,
                               const EditorSettings &settings, const ExWindowState &window)
{
    if (bytes.size() > nibrc_byte_limit)
    {
        return 0;
    }
    return detail::nibrc_mapping_line_of(bytes, error_lines(nibrc_overlay(bytes, settings, window)),
                                         request);
}
} // namespace nenenib::core
