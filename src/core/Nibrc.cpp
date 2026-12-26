#include "Nibrc.hpp"

#include "ClosestName.hpp"
#include "DocumentFormatKind.hpp"
#include "ExArgumentRanges.hpp"
#include "ExMapCommand.hpp"
#include "ExResult.hpp"
#include "ExSettingsOf.hpp"
#include "IndentOverride.hpp"
#include "KeyMap.hpp"
#include "NibrcLimits.hpp"
#include "NibrcLines.hpp"
#include "NibrcOptions.hpp"
#include "TextEncoding.hpp"
#include "VimOptions.hpp"

#include <algorithm>
#include <array>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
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
// 積んでいる問題と、上限 nibrc_issue_limit を超えて数だけ数えた問題と、そのうちの誤り（#2373）。
using Issues = std::tuple<std::vector<NibrcIssue>, std::size_t, std::size_t>;
using Notes = std::pair<Decided, Issues>;
using Names = std::vector<std::string>;
// 出した「効かない」警告（種類と名前）。同じ名前の同じ種類は最初の 1 つだけ出す（#2336 のレビュー
// 3）。
using Warned = std::set<std::pair<NibrcProblemKind, std::string>, std::less<>>;

[[nodiscard]] OffsetRange whole(std::string_view command) noexcept
{
    return OffsetRange{Offset{0}, Offset{command.size()}};
}

[[nodiscard]] std::string_view part(std::string_view command, OffsetRange range) noexcept
{
    return command.substr(range.begin.value, range.end.value - range.begin.value);
}

// 引数の中の最初の name の範囲（無ければ行全体）。命令の名前の字には当てない（`nunmap n`）。
[[nodiscard]] OffsetRange found(std::string_view command, std::string_view name) noexcept
{
    const std::size_t blank = command.find_first_of(" \t");
    const std::size_t start = blank == std::string_view::npos ? command.size() : blank;
    const std::size_t at = name.empty() ? std::string_view::npos : command.find(name, start);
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

// `:set` の引数の失敗。名前が名前の表に無ければ知らない名前、Nib が断る option なら断り（#2336）、
// ほかは値か書き方の誤り。知らない名前の近い候補は重ねの終わりに 1 回だけ作る名前の一覧から引く
// （with_candidates）。
// 今までの道が値を変えられないとして断る効く物（`magic`・#1561）。vimrc の行で保存を止めないよう
// 警告にする（D143・#2336 の追補）。Nib の値は評価の問い（`set magic?`）から引き、別に持たない。
// `tabstop` は #2463 から値を変えられるので載せない。
constexpr std::array<std::string_view, 1> unchangeable_options{"magic"};

[[nodiscard]] std::optional<NibrcProblem> unchangeable_problem(std::string_view argument,
                                                               ExFailure failure,
                                                               const Layer &layer,
                                                               const ThemeCatalog &themes)
{
    const auto spelling = detail::nibrc_spelling(argument);
    if (failure != ExFailure::unsupported_argument || !spelling.has_value() ||
        !std::ranges::contains(unchangeable_options, spelling.value().second))
    {
        return std::nullopt;
    }
    const std::string &key = spelling.value().second;
    const auto asked = detail::nibrc_asked_value(key, layer.first, layer.second, themes);
    const std::string text = asked.value_or(std::string{});
    const std::size_t equals = text.find('=');
    return NibrcProblem{.kind = NibrcProblemKind::fixed_option,
                        .name = key,
                        .value = equals == std::string::npos ? text : text.substr(equals + 1)};
}

[[nodiscard]] Located set_problem(std::string_view command, ExFailure failure, const Layer &layer,
                                  const ThemeCatalog &themes)
{
    const OffsetRange range = stopped_argument(command, layer, themes).value_or(whole(command));
    const std::string_view argument = part(command, range);
    const std::string_view name = detail::nibrc_option_name(argument);
    if (failure == ExFailure::refused_option)
    {
        return Located{NibrcProblem{NibrcProblemKind::refused_option, std::string(argument)},
                       range};
    }
    if (auto fixed = unchangeable_problem(argument, failure, layer, themes); fixed.has_value())
    {
        return Located{std::move(fixed).value(), range};
    }
    if (!name.empty() && !detail::nibrc_spelling(argument).has_value())
    {
        // 範囲は引数の全体のまま。名前の一覧と照らすのは重ねの終わり（with_candidates）。
        return Located{NibrcProblem{NibrcProblemKind::unknown_option, std::string(name)}, range};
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
    case ExFailure::refused_option:
    case ExFailure::not_positive:
    case ExFailure::mark_name_invalid:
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
        return Located{
            NibrcProblem{NibrcProblemKind::unknown_theme, name, candidate_of(name, themes.names())},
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
        return set_problem(command, ex == nullptr ? ExFailure::unknown_option : *ex, layer, themes);
    }
    return Located{NibrcProblem{NibrcProblemKind::ex_failure,
                                std::string(ex_failure_message(failure, command).text())},
                   whole(command)};
}

// map の知らない鍵（左辺か右辺の最初の知らない `<名前>` と、近い鍵の名前）。
[[nodiscard]] Located unknown_key_problem(std::string_view command, const ExMapRequest &request)
{
    const auto name =
        unknown_key_name(request.lhs).or_else([&request] { return unknown_key_name(request.rhs); });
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
        // 外す行は「この鍵に割り当てが無い」の宣言で、無くても誤りにしない（決定 C・layered）。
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

// `:set` の引数のうち、問いか今の値から動かす書き方の最初のもの（決定 A・B）。
[[nodiscard]] std::optional<Located> argument_problem(std::string_view command, const Layer &layer,
                                                      const ThemeCatalog &themes)
{
    for (const OffsetRange &range : ex_set_argument_ranges(command).value_or({}))
    {
        const std::string_view argument = part(command, range);
        if (detail::nibrc_moves_value(argument))
        {
            return Located{NibrcProblem{NibrcProblemKind::moving_value, std::string(argument)},
                           range};
        }
        if (detail::nibrc_asks(argument, layer.first, layer.second, themes))
        {
            return Located{NibrcProblem{NibrcProblemKind::question}, range};
        }
    }
    return std::nullopt;
}

// 変えられない option に今の値を置く `:set` の行（`set magic` `set ts=8`）。何も置かずに通す（決定
// B）。
[[nodiscard]] bool fixed_values(std::string_view command, const ExResult &result)
{
    const auto ranges = ex_set_argument_ranges(command);
    return ranges.has_value() && !ranges.value().empty() &&
           ex_answer_kind(result) == ExAnswerKind::asked;
}

// vimrc の `set fileencoding=utf-8` は「新しい文書の既定」の意味で、Nib の新しい文書はいつも
// UTF-8 なので黙って受ける（Vim の別名 `utf8` も・#2336）。ほかの値は今までどおり文書ごとの値として
// 断る（`:` の行の `set fileencoding=` は変えない）。`fenc=utf-8` と `fenc:utf-8` だけで、`+=`
// などの 動かす形は今までどおり。
[[nodiscard]] bool new_document_default(std::string_view argument)
{
    const auto spelling = detail::nibrc_spelling(argument);
    const std::size_t equals = detail::nibrc_option_name(argument).size();
    const bool assigned =
        equals < argument.size() && (argument[equals] == '=' || argument[equals] == ':');
    const std::string_view value = assigned ? argument.substr(equals + 1) : std::string_view{};
    return spelling.has_value() && spelling.value().second == "fileencoding" &&
           (value == "utf-8" || value == "utf8");
}

// 行の `:set` の引数のうち新しい文書の既定（上）を空白で消した行（位置は変えないので、ほかの引数の
// 印はそのまま）。ほかの引数は普通に効かせる（vimrc は 1 行に並べる人が多い・#2336）。引数が
// どれも既定なら値なし（行は何もしない）。
[[nodiscard]] std::optional<std::string> without_new_document_default(std::string_view command)
{
    std::string kept(command);
    const auto ranges = ex_set_argument_ranges(command);
    if (!ranges.has_value())
    {
        return kept;
    }
    std::size_t blanked = 0;
    for (const OffsetRange &range : ranges.value())
    {
        if (new_document_default(part(command, range)))
        {
            kept.replace(range.begin.value, range.end.value - range.begin.value,
                         range.end.value - range.begin.value, ' ');
            ++blanked;
        }
    }
    return !ranges.value().empty() && blanked == ranges.value().size() ? std::nullopt
                                                                       : std::optional{kept};
}

// 評価の通った行の、許しの表の断り（無ければ値なし）。'restorewindow' は window.v1 の値で、
// 起動では書かないので写さず誤りとして断る（ADR 0206 の 2026-12-18 の追補 4・#2373）。
[[nodiscard]] std::optional<Located> refused(std::string_view command, const ExResult &result)
{
    if (result.restore_window.has_value())
    {
        return Located{NibrcProblem{NibrcProblemKind::window_value, "restorewindow"},
                       whole(command)};
    }
    const auto refusal = nibrc_refusal(ex_answer_kind(result));
    if (!refusal.has_value() || fixed_values(command, result))
    {
        return std::nullopt;
    }
    const bool named = refusal.value() == NibrcProblemKind::document_value;
    return Located{NibrcProblem{refusal.value(), named ? document_option_name(result) : ""},
                   whole(command)};
}

// 評価の失敗か、途中で止まった `:set` の失敗（無ければ値なし）。
[[nodiscard]] std::optional<ExEvaluationFailure>
failure_of(const std::expected<ExResult, ExEvaluationFailure> &answer)
{
    if (!answer)
    {
        return answer.error();
    }
    return answer.value().stopped;
}

// map の行を重ねる。割り当ての無い鍵を外す行は何もせずに通す（決定 C）。
[[nodiscard]] std::optional<Located> mapped(std::string_view command, const ExMapRequest &request,
                                            EditorSettings &settings)
{
    auto edited = map_edited(settings, request);
    if (!edited && edited.error() == ExMapFailure::no_such_mapping)
    {
        return std::nullopt;
    }
    if (!edited)
    {
        return map_problem(command, edited.error(), request);
    }
    settings = std::move(edited).value();
    return std::nullopt;
}

// 受けたが効かない `:set` の引数の警告（Inert と Reserved・行は通す・#2336・ADR 0207 の決定 5）。
// 受けたが効かない引数の警告（#2336）。fixed は表の Nib の値（`|` の前の書き方）を添える。
[[nodiscard]] NibrcProblem unapplied_problem(const ExUnapplied &entry)
{
    switch (entry.treatment)
    {
    case VimOptionTreatment::reserved:
        return NibrcProblem{NibrcProblemKind::reserved_option, entry.name};
    case VimOptionTreatment::fixed:
    {
        const auto row = vim_option_named(entry.name);
        const std::string_view value = row.has_value() ? row.value().nib_value : std::string_view{};
        return NibrcProblem{.kind = NibrcProblemKind::fixed_option,
                            .name = entry.name,
                            .value = std::string(value.substr(0, value.find('|')))};
    }
    case VimOptionTreatment::active:
    case VimOptionTreatment::inert:
    case VimOptionTreatment::refused:
        return NibrcProblem{NibrcProblemKind::inert_option, entry.name};
    }
    std::unreachable();
}

[[nodiscard]] std::vector<Located> unapplied_warnings(std::string_view command,
                                                      const ExResult &result)
{
    const auto ranges = ex_set_argument_ranges(command).value_or(std::vector<OffsetRange>{});
    std::vector<Located> warnings;
    for (const ExUnapplied &entry : result.unapplied)
    {
        warnings.emplace_back(unapplied_problem(entry), entry.argument < ranges.size()
                                                            ? ranges[entry.argument]
                                                            : whole(command));
    }
    return warnings;
}

// `.nibrc` には文書が無いので、`setlocal` が置いた字下げの上書きも設定の既定に畳む（#1561 からの
// `setlocal` を `set` と同じに読む形のまま・#2463）。
[[nodiscard]] ExResult without_document(ExResult result, const VimIndent &standard)
{
    if (result.local_indent.has_value())
    {
        result.indent = indent_for(result.indent.value_or(standard), result.local_indent.value());
        result.local_indent = std::nullopt;
    }
    return result;
}

// 1 行を重ねる。問題があれば返して重ねない（誤りの行は飛ばす・決定 6）。重ねた行は、受けたが
// 効かない引数の警告を返す（#2336・ADR 0207 の決定 6）。detailed が偽（問題が上限に達した後）は、
// 評価の失敗の中身を調べ直さない（数えるだけで持たないので）。
[[nodiscard]] std::expected<std::vector<Located>, Located>
layered(std::string_view line, Layer &layer, const ThemeCatalog &themes, bool detailed)
{
    const auto kept = without_new_document_default(line);
    if (!kept.has_value())
    {
        return std::vector<Located>{};
    }
    const std::string_view command = kept.value();
    const auto answer = evaluate_ex(command, layer.first, layer.second, themes);
    if (const auto failure = failure_of(answer))
    {
        return std::unexpected(
            detailed ? failure_problem(command, failure.value(), layer, themes)
                     : Located{NibrcProblem{NibrcProblemKind::ex_failure}, whole(command)});
    }
    const ExResult result = without_document(answer.value(), layer.first.indent);
    auto problem = argument_problem(command, layer, themes);
    if (!problem.has_value())
    {
        problem = refused(command, result);
    }
    if (!problem.has_value() && result.map.has_value())
    {
        problem = mapped(command, result.map.value(), layer.first);
    }
    if (problem.has_value())
    {
        return std::unexpected(std::move(problem).value());
    }
    if (result.map.has_value())
    {
        return std::vector<Located>{};
    }
    layer.first = ex_settings_of(result, layer.first).value_or(layer.first);
    layer.second = ex_window_of(result, layer.second);
    return unapplied_warnings(command, result);
}

[[nodiscard]] NibrcIssue issue_of(const NibrcLine &line, Located located)
{
    const OffsetRange range{Offset{line.command + located.second.begin.value},
                            Offset{line.command + located.second.end.value}};
    const DiagnosticSeverity severity = nibrc_problem_severity(located.first.kind);
    return NibrcIssue{line.number, range, severity, std::move(located.first)};
}

// 問題を積む。上限を超えた分は数だけ数える。
void note(Issues &issues, NibrcIssue issue)
{
    auto &[kept, dropped, dropped_errors] = issues;
    if (kept.size() < nibrc_issue_limit)
    {
        kept.push_back(std::move(issue));
        return;
    }
    ++dropped;
    if (issue.severity == DiagnosticSeverity::error)
    {
        ++dropped_errors;
    }
}

// 鍵の値を決めた行を覚え、前の行でも決めていれば警告を足す。
void decide(const NibrcLine &line, std::string_view key, OffsetRange range, Notes &notes)
{
    auto &[decided, issues] = notes;
    const auto earlier = decided.find(key);
    if (earlier != decided.end() && earlier->second != line.number)
    {
        note(issues, issue_of(line, Located{NibrcProblem{NibrcProblemKind::overridden,
                                                         std::string(key),
                                                         {},
                                                         0,
                                                         earlier->second},
                                            range}));
    }
    decided.insert_or_assign(std::string(key), line.number);
}

// 重ねた行の警告を積み、値を決めた鍵を覚える。効かない名前（警告の名前）は値を決めないので
// overridden の対象にしない。同じ名前の同じ種類の警告は最初の行だけ（#2336 のレビュー 3）。
void noted_line(const NibrcLine &line, std::string_view command, std::vector<Located> warnings,
                std::pair<Notes &, Warned &> places)
{
    auto &[notes, warned] = places;
    std::set<std::string, std::less<>> unapplied;
    for (Located &warning : warnings)
    {
        unapplied.insert(warning.first.name);
        if (warned.emplace(warning.first.kind, warning.first.name).second)
        {
            note(notes.second, issue_of(line, std::move(warning)));
        }
    }
    for (const auto &[key, typed, range] : detail::nibrc_decided(command))
    {
        if (!unapplied.contains(key))
        {
            decide(line, key, range, notes);
        }
    }
}

// 問いの答えを持たない名前（文書ごとの値の `display` など）は一覧にあれば値の誤りにし、引数の
// 全体に印を付ける。一覧に無ければ近い候補を足し、印を名前だけに縮める。
void resolve_name(NibrcIssue &issue, std::string_view bytes, const Names &names)
{
    const OffsetRange range = issue.range;
    if (std::ranges::find(names, issue.problem.name) != names.end())
    {
        issue.problem =
            NibrcProblem{NibrcProblemKind::invalid_value, std::string(part(bytes, range))};
        return;
    }
    issue.problem.candidate = candidate_of(issue.problem.name, names);
    issue.range.end = Offset{range.begin.value + issue.problem.name.size()};
}

// 知らない名前を名前の一覧と照らす。一覧は 1 回の重ねで 1 回だけ作る。
void with_candidates(std::vector<NibrcIssue> &issues, std::string_view bytes,
                     TypingSoundMaterial material)
{
    const bool unknown =
        std::ranges::any_of(issues, [](const NibrcIssue &issue)
                            { return issue.problem.kind == NibrcProblemKind::unknown_option; });
    if (!unknown)
    {
        return;
    }
    const Names names = vim_option_suggestions(material);
    for (NibrcIssue &issue : issues)
    {
        if (issue.problem.kind == NibrcProblemKind::unknown_option)
        {
            resolve_name(issue, bytes, names);
        }
    }
}

} // namespace

bool nibrc_wide_encoding(std::string_view bytes) noexcept
{
    return bytes.starts_with(utf16_le_byte_order_mark()) ||
           bytes.starts_with(utf16_be_byte_order_mark()) ||
           bytes.starts_with(utf32_be_byte_order_mark());
}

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
        issues.push_back(nibrc_too_large_issue());
        return NibrcOverlay{std::move(layer.first), std::move(layer.second), std::move(issues)};
    }
    Notes notes{Decided{}, Issues{std::move(issues), 0, 0}};
    Warned warned;
    for (const NibrcLine &line : nibrc_lines(bytes).lines)
    {
        const std::string_view command = nibrc_command(bytes, line);
        switch (line.kind)
        {
        case NibrcLineKind::blank:
        case NibrcLineKind::comment:
            continue;
        case NibrcLineKind::hash_comment:
            note(notes.second, issue_of(line, Located{NibrcProblem{NibrcProblemKind::hash_comment},
                                                      whole(command)}));
            continue;
        case NibrcLineKind::command:
            break;
        }
        const bool detailed = std::get<0>(notes.second).size() < nibrc_issue_limit;
        auto warnings = layered(command, layer, themes, detailed);
        if (!warnings.has_value())
        {
            note(notes.second, issue_of(line, std::move(warnings).error()));
            continue;
        }
        noted_line(line, command, std::move(warnings).value(), {notes, warned});
    }
    auto &[kept, dropped, dropped_errors] = notes.second;
    with_candidates(kept, bytes, window.typing_sounds);
    return NibrcOverlay{std::move(layer.first), std::move(layer.second), std::move(kept), dropped,
                        dropped_errors};
}

NibrcIssue nibrc_too_large_issue()
{
    return NibrcIssue{0, OffsetRange{Offset{0}, Offset{0}}, DiagnosticSeverity::error,
                      NibrcProblem{NibrcProblemKind::too_large, {}, {}, nibrc_byte_limit / 1024U}};
}
} // namespace nenenib::core
