#include "Nibrc.hpp"

#include "FeatureCosts.hpp"
#include "FontSize.hpp"
#include "NibrcLimits.hpp"
#include "NibrcLines.hpp"
#include "NibrcMapLines.hpp"
#include "NibrcOptions.hpp"
#include "NibrcReplacement.hpp"
#include "NibrcRewrite.hpp"
#include "SettingsRows.hpp"
#include "SettingsSubject.hpp"
#include "SettingsValue.hpp"
#include "TypingSounds.hpp"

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

constexpr std::string_view colorscheme_key = "colorscheme";
// `guifont=名前:h大きさ` は 2 つの値なので、名前と大きさを別の鍵で持つ（Nib で変えた方だけを替え、
// もう片方は行の今の値を残す・D173）。値の字の無い `guifont&` は `guifont` のまま両方を決める。
constexpr std::string_view font_key = "guifont";
constexpr std::string_view family_key = "guifont=";
constexpr std::string_view size_key = "guifont:h";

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

// 引数の値の区切り（Ex と同じく名前の直後の `=` か `:`・`+=` などと区切りの無い形は 0）。
[[nodiscard]] char separator_of(std::string_view argument) noexcept
{
    const std::size_t name = detail::nibrc_option_name(argument).size();
    const char letter = name < argument.size() ? argument[name] : '\0';
    return letter == '=' || letter == ':' ? letter : '\0';
}

// 字体の引数 argument を名前と大きさに分けて入れる。名前の綴りの欄は、大きさが続けば `:h`。
void decide_font(Deciders &deciders, std::string_view argument, Decider whole)
{
    const auto &[line, range, typed] = whole;
    if (separator_of(argument) == '\0')
    {
        deciders.erase(std::string(family_key));
        deciders.erase(std::string(size_key));
        deciders.insert_or_assign(std::string(font_key), std::move(whole));
        return;
    }
    const std::size_t name = detail::nibrc_option_name(argument).size() + 1;
    const std::size_t begin = range.begin.value + name;
    const std::string_view value = argument.substr(name);
    const std::size_t separator = value.rfind(":h");
    const bool sized = separator != std::string_view::npos;
    const OffsetRange family{Offset{begin}, sized ? Offset{begin + separator} : range.end};
    deciders.insert_or_assign(std::string(family_key), Decider{line, family, sized ? ":h" : ""});
    if (sized)
    {
        const OffsetRange size{Offset{begin + separator + 2}, range.end};
        deciders.insert_or_assign(std::string(size_key), Decider{line, size, std::string{}});
        deciders.erase(std::string(font_key));
    }
}

// 1 行の引数を順に入れる（同じ鍵は後の引数が勝つ）。
void decide_line(Deciders &deciders, const NibrcLine &line, std::string_view command)
{
    for (auto &[key, typed, range] : detail::nibrc_decided(command))
    {
        Decider decider{line.number, shifted(range, line.command), std::move(typed)};
        if (key != font_key)
        {
            deciders.insert_or_assign(std::move(key), std::move(decider));
            continue;
        }
        const std::size_t length = range.end.value - range.begin.value;
        decide_font(deciders, command.substr(range.begin.value, length), std::move(decider));
    }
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
        decide_line(deciders, line, nibrc_command(bytes, line));
    }
    return deciders;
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
    if (key == family_key)
    {
        return std::string(settings.font_family.text());
    }
    if (key == size_key)
    {
        return font_size_text(settings.font_size);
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

// 値の字 now だけを置く鍵（配色と字体の名前・大きさ）を確かめる 1 行。ほかの鍵は値なし。
[[nodiscard]] std::optional<std::string> plain_command(const Deciders::value_type &entry,
                                                       const std::string &now,
                                                       const EditorSettings &after)
{
    const auto &[key, decider] = entry;
    if (key == colorscheme_key)
    {
        return "colorscheme " + now;
    }
    if (key == size_key)
    {
        return "set fontsize=" + now;
    }
    if (key != family_key)
    {
        return std::nullopt;
    }
    const std::string &suffix = std::get<2>(decider);
    return "set guifont=" + now +
           (suffix.empty() ? suffix : suffix + font_size_text(after.font_size));
}

// 1 つの鍵の、行の綴りのままの字。書けない値・書いても after にならない字は値なし。
[[nodiscard]] std::optional<std::string> decided_text(const Deciders::value_type &entry,
                                                      std::string_view written,
                                                      const EditorSettings &after,
                                                      const Places &places)
{
    const auto now = value_text(entry.first, after, places);
    if (!now.has_value())
    {
        return std::nullopt;
    }
    const auto plain = plain_command(entry, now.value(), after);
    std::string text = plain.has_value()
                           ? now.value()
                           : argument_text(std::get<2>(entry.second), now.value(), after, places);
    // 使う人の区切りの字（`so:3` の `:`）を残す。
    const std::size_t typed = std::get<2>(entry.second).size();
    if (!plain.has_value() && separator_of(written) == ':' && separator_of(text) == '=')
    {
        text.at(typed) = ':';
    }
    if (text == written || holds(plain.value_or("set " + text), after, places.first, places.second))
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
        replacements.push_back(
            {line, range, decided_text(entry, written, change.after, places), key, held, fresh});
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

namespace
{
// 音の種類の行は `:set` の名前を持たず、種類ごとの名前の行のうち最後の行が決める（ADR 0211）。
template <typename LineOf> [[nodiscard]] std::size_t sound_kind_line(const LineOf &line_of)
{
    std::size_t line = 0;
    for (const auto &[kind, feature] : typing_sound_kinds)
    {
        line = feature.has_value() ? std::max(line, line_of(feature_cost(feature.value()).name))
                                   : line;
    }
    return line;
}
} // namespace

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
    std::ranges::transform(
        settings_rows, lines.begin(),
        [&](const SettingsRow &row)
        {
            const auto name = settings_row_set_name(row.subject);
            if (row.subject == SettingsSubject{SettingsValue::typing_sound_kind})
            {
                return sound_kind_line(line_of);
            }
            if (name == "fontsize")
            {
                return std::max(line_of(name), std::max(line_of(size_key), line_of(font_key)));
            }
            return name == font_key ? std::max(line_of(family_key), line_of(font_key))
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
