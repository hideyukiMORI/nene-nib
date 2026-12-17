#include "Nibrc.hpp"

#include "ClosestName.hpp"
#include "DocumentFormatKind.hpp"
#include "ExArgumentRanges.hpp"
#include "ExMapCommand.hpp"
#include "ExResult.hpp"
#include "ExSettingsOf.hpp"
#include "KeyMap.hpp"
#include "NibrcLimits.hpp"
#include "NibrcLines.hpp"
#include "NibrcOptions.hpp"

#include <expected>
#include <functional>
#include <map>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::core
{
namespace
{
// 問題と波線の範囲（行の中身の頭からのバイトの位置）。
using Located = std::pair<NibrcProblem, OffsetRange>;
// 重ねている値（設定と窓の記憶）。
using Layer = std::pair<EditorSettings, ExWindowState>;
// option の鍵 → 最後に決めた行の番号（警告 overridden のため）と、積んでいる問題。
using Decided = std::map<std::string, std::size_t, std::less<>>;
using Notes = std::pair<Decided, std::vector<NibrcIssue>>;
using Names = std::vector<std::string>;

[[nodiscard]] OffsetRange whole(std::string_view command) noexcept
{
    return OffsetRange{Offset{0}, Offset{command.size()}};
}

[[nodiscard]] std::string_view part(std::string_view command, OffsetRange range) noexcept
{
    return command.substr(range.begin.value, range.end.value - range.begin.value);
}

// 行の中の最初の name の範囲（無ければ行全体）。
[[nodiscard]] OffsetRange found(std::string_view command, std::string_view name) noexcept
{
    const std::size_t at = name.empty() ? std::string_view::npos : command.find(name);
    return at == std::string_view::npos ? whole(command)
                                        : OffsetRange{Offset{at}, Offset{at + name.size()}};
}

[[nodiscard]] std::string candidate_of(std::string_view typed, const Names &names)
{
    const std::vector<std::string_view> views(names.begin(), names.end());
    const auto closest = closest_name(typed, views);
    return closest.has_value() ? std::string(closest.value()) : std::string{};
}

// `:set` の行で断られた・止まった引数（左から順に、前の引数までの行の評価が通るかで決める）。
[[nodiscard]] std::optional<OffsetRange>
stopped_argument(std::string_view command, const Layer &layer, const ThemeCatalog &themes)
{
    const auto ranges = ex_set_argument_ranges(command);
    if (!ranges.has_value())
    {
        return std::nullopt;
    }
    for (const OffsetRange &range : ranges.value())
    {
        const auto answer =
            evaluate_ex(command.substr(0, range.end.value), layer.first, layer.second, themes);
        if (!answer || answer.value().stopped.has_value())
        {
            return range;
        }
    }
    return std::nullopt;
}

// `:set` の引数の失敗。名前が問いにならなければ知らない名前、なれば値か書き方の誤り。
[[nodiscard]] Located set_problem(std::string_view command, const Layer &layer,
                                  const ThemeCatalog &themes)
{
    const OffsetRange range = stopped_argument(command, layer, themes).value_or(whole(command));
    const std::string_view argument = part(command, range);
    const std::string_view name = detail::nibrc_option_name(argument);
    if (!name.empty() &&
        !detail::nibrc_spelling(argument, layer.first, layer.second, themes).has_value())
    {
        return Located{NibrcProblem{NibrcProblemKind::unknown_option, std::string(name),
                                    candidate_of(name, detail::nibrc_option_names())},
                       OffsetRange{range.begin, Offset{range.begin.value + name.size()}}};
    }
    return Located{NibrcProblem{NibrcProblemKind::invalid_value, std::string(argument)}, range};
}

// Ex の評価の失敗のうち、行の形で決まるもの（ほかは値なし）。
[[nodiscard]] std::optional<NibrcProblemKind> shaped_failure(ExFailure failure) noexcept
{
    switch (failure)
    {
    case ExFailure::too_long:
        return NibrcProblemKind::line_too_long;
    case ExFailure::invalid_text:
        return NibrcProblemKind::invalid_text;
    case ExFailure::no_range_allowed:
        return NibrcProblemKind::range;
    case ExFailure::unknown_command:
        return NibrcProblemKind::command;
    case ExFailure::unknown_option:
    case ExFailure::unknown_theme:
    case ExFailure::invalid_font_size:
    case ExFailure::invalid_font_family:
    case ExFailure::unsupported_argument:
    case ExFailure::invalid_argument:
    case ExFailure::letter_delimiter:
    case ExFailure::value_too_large:
    case ExFailure::trailing_characters:
    case ExFailure::no_bang_allowed:
    case ExFailure::global_pattern_missing:
    case ExFailure::argument_required:
    case ExFailure::illegal_character:
        return std::nullopt;
    }
    std::unreachable();
}

[[nodiscard]] Located failure_problem(std::string_view command, const ExEvaluationFailure &failure,
                                      const Layer &layer, const ThemeCatalog &themes)
{
    if (const auto *theme = std::get_if<ThemeLookupFailure>(&failure))
    {
        const std::string name(theme->name.text());
        return Located{NibrcProblem{NibrcProblemKind::unknown_theme, name,
                                    candidate_of(name, themes.names())},
                       ex_colorscheme_argument_range(command).value_or(whole(command))};
    }
    const auto *ex = std::get_if<ExFailure>(&failure);
    const auto shaped = ex == nullptr ? std::nullopt : shaped_failure(*ex);
    if (shaped.has_value())
    {
        const std::size_t limit =
            shaped.value() == NibrcProblemKind::line_too_long ? nibrc_line_limit : 0;
        return Located{NibrcProblem{shaped.value(), {}, {}, limit}, whole(command)};
    }
    if (ex_set_argument_ranges(command).has_value())
    {
        return set_problem(command, layer, themes);
    }
    return Located{NibrcProblem{NibrcProblemKind::ex_failure,
                                std::string(ex_failure_message(failure, command).text())},
                   whole(command)};
}

// map の知らない鍵（左辺か右辺の最初の知らない `<名前>` と、近い鍵の名前）。
[[nodiscard]] Located unknown_key_problem(std::string_view command, const ExMapRequest &request)
{
    const auto name = unknown_key_name(request.lhs).or_else([&request]
                                                            { return unknown_key_name(request.rhs); });
    if (!name.has_value())
    {
        return Located{NibrcProblem{NibrcProblemKind::unknown_key, request.lhs}, whole(command)};
    }
    const auto known = known_key_names();
    const auto closest = closest_name(name.value(), known);
    return Located{NibrcProblem{NibrcProblemKind::unknown_key, std::string(name.value()),
                                closest.has_value() ? std::string(closest.value()) : ""},
                   found(command, name.value())};
}

[[nodiscard]] Located map_problem(std::string_view command, ExMapFailure failure,
                                  const ExMapRequest &request)
{
    switch (failure)
    {
    case ExMapFailure::unknown_key:
        return unknown_key_problem(command, request);
    case ExMapFailure::long_lhs:
        return Located{NibrcProblem{NibrcProblemKind::long_lhs, request.lhs, {}, key_map_lhs_limit},
                       found(command, request.lhs)};
    case ExMapFailure::bad_leader:
        return Located{NibrcProblem{NibrcProblemKind::bad_leader}, whole(command)};
    case ExMapFailure::empty_keys:
        return Located{NibrcProblem{NibrcProblemKind::empty_keys}, whole(command)};
    case ExMapFailure::unwritable:
        return Located{NibrcProblem{NibrcProblemKind::unwritable_mapping}, whole(command)};
    case ExMapFailure::no_such_mapping:
        return Located{NibrcProblem{NibrcProblemKind::no_such_mapping, request.lhs},
                       found(command, request.lhs)};
    }
    std::unreachable();
}

// 文書ごとの値の option の名前（Vim の長い名前）。
[[nodiscard]] std::string document_option_name(const ExResult &result)
{
    if (result.format.has_value())
    {
        switch (result.format.value().kind)
        {
        case DocumentFormatKind::encoding:
            return "fileencoding";
        case DocumentFormatKind::line_ending:
            return "fileformat";
        }
    }
    return result.language.has_value() ? "filetype" : "display";
}

// 評価の通った行の、許しの表の断り（無ければ値なし）。
[[nodiscard]] std::optional<Located> refused(std::string_view command, const ExResult &result)
{
    const auto refusal = nibrc_refusal(ex_answer_kind(result));
    if (!refusal.has_value())
    {
        return std::nullopt;
    }
    const bool named = refusal.value() == NibrcProblemKind::document_value;
    return Located{NibrcProblem{refusal.value(), named ? document_option_name(result) : ""},
                   whole(command)};
}

// 1 行を重ねる。問題があれば返して重ねない（誤りの行は飛ばす・決定 6）。
[[nodiscard]] std::optional<Located> layered(std::string_view command, Layer &layer,
                                             const ThemeCatalog &themes)
{
    const auto answer = evaluate_ex(command, layer.first, layer.second, themes);
    if (!answer)
    {
        return failure_problem(command, answer.error(), layer, themes);
    }
    const ExResult &result = answer.value();
    if (auto problem = refused(command, result))
    {
        return problem;
    }
    if (result.stopped.has_value())
    {
        return failure_problem(command, result.stopped.value(), layer, themes);
    }
    if (result.map.has_value())
    {
        auto edited = map_edited(layer.first, result.map.value());
        if (!edited)
        {
            return map_problem(command, edited.error(), result.map.value());
        }
        layer.first = std::move(edited).value();
        return std::nullopt;
    }
    layer.first = ex_settings_of(result, layer.first).value_or(layer.first);
    layer.second = ex_window_of(result, layer.second);
    return std::nullopt;
}

[[nodiscard]] NibrcIssue issue_of(const NibrcLine &line, Located located)
{
    const OffsetRange range{Offset{line.command + located.second.begin.value},
                            Offset{line.command + located.second.end.value}};
    const DiagnosticSeverity severity = nibrc_problem_severity(located.first.kind);
    return NibrcIssue{line.number, range, severity, std::move(located.first)};
}

// 鍵の値を決めた行を覚え、前の行でも決めていれば警告を足す。
void decide(const NibrcLine &line, std::string_view key, OffsetRange range, Notes &notes)
{
    auto &[decided, issues] = notes;
    const auto earlier = decided.find(key);
    if (earlier != decided.end() && earlier->second != line.number)
    {
        issues.push_back(issue_of(
            line, Located{NibrcProblem{NibrcProblemKind::overridden, std::string(key), {}, 0,
                                       earlier->second},
                          range}));
    }
    decided.insert_or_assign(std::string(key), line.number);
}

[[nodiscard]] NibrcIssue too_large_issue()
{
    return NibrcIssue{0, OffsetRange{Offset{0}, Offset{0}}, DiagnosticSeverity::error,
                      NibrcProblem{NibrcProblemKind::too_large, {}, {}, nibrc_byte_limit / 1024U}};
}
} // namespace

std::optional<NibrcProblemKind> nibrc_refusal(ExAnswerKind kind) noexcept
{
    switch (kind)
    {
    case ExAnswerKind::placed:
    case ExAnswerKind::answered:
    case ExAnswerKind::mapped:
        return std::nullopt;
    case ExAnswerKind::asked:
        return NibrcProblemKind::question;
    case ExAnswerKind::document_value:
        return NibrcProblemKind::document_value;
    case ExAnswerKind::syntax:
        return NibrcProblemKind::syntax_command;
    case ExAnswerKind::command:
        return NibrcProblemKind::command;
    }
    std::unreachable();
}

NibrcOverlay nibrc_overlay(std::string_view bytes, const EditorSettings &settings,
                           const ExWindowState &window, const ThemeCatalog &themes)
{
    Layer layer{settings, detail::nibrc_window_of(settings, window)};
    std::vector<NibrcIssue> issues;
    if (bytes.size() > nibrc_byte_limit)
    {
        issues.push_back(too_large_issue());
        return NibrcOverlay{std::move(layer.first), std::move(layer.second), std::move(issues)};
    }
    Notes notes{Decided{}, std::move(issues)};
    for (const NibrcLine &line : nibrc_lines(bytes).lines)
    {
        const std::string_view command = nibrc_command(bytes, line);
        switch (line.kind)
        {
        case NibrcLineKind::blank:
        case NibrcLineKind::comment:
            continue;
        case NibrcLineKind::hash_comment:
            notes.second.push_back(
                issue_of(line, Located{NibrcProblem{NibrcProblemKind::hash_comment}, whole(command)}));
            continue;
        case NibrcLineKind::command:
            break;
        }
        if (auto problem = layered(command, layer, themes))
        {
            notes.second.push_back(issue_of(line, std::move(problem).value()));
            continue;
        }
        for (const auto &[key, typed, range] :
             detail::nibrc_decided(command, layer.first, layer.second, themes))
        {
            decide(line, key, range, notes);
        }
    }
    return NibrcOverlay{std::move(layer.first), std::move(layer.second), std::move(notes.second)};
}
} // namespace nenenib::core
