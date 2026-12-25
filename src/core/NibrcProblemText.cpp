#include "Nibrc.hpp"

#include "Diagnostic.hpp"
#include "NibrcIssue.hpp"
#include "TextEncoding.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
// 名前だけを差し込む文。候補があれば「〜ですか」の文。
[[nodiscard]] std::string named(const NibrcProblem &problem, DisplayLanguage language,
                                UiMessage plain, UiMessage suggested)
{
    if (problem.candidate.empty())
    {
        return ui_text_filled(plain, language, {problem.name});
    }
    return ui_text_filled(suggested, language, {problem.name, problem.candidate});
}

// 名前も数も差し込まない文の行（どれでもなければ値なし）。
[[nodiscard]] std::optional<UiMessage> plain_message(NibrcProblemKind kind) noexcept
{
    switch (kind)
    {
    case NibrcProblemKind::hash_comment:
        return UiMessage::nibrc_hash_comment;
    case NibrcProblemKind::invalid_text:
        return UiMessage::nibrc_invalid_text;
    case NibrcProblemKind::bad_leader:
        return UiMessage::nibrc_bad_leader;
    case NibrcProblemKind::empty_keys:
        return UiMessage::nibrc_empty_keys;
    case NibrcProblemKind::unwritable_mapping:
        return UiMessage::nibrc_unwritable_mapping;
    case NibrcProblemKind::question:
        return UiMessage::nibrc_question;
    case NibrcProblemKind::syntax_command:
        return UiMessage::nibrc_syntax_command;
    case NibrcProblemKind::command:
        return UiMessage::nibrc_command;
    case NibrcProblemKind::range:
        return UiMessage::nibrc_range;
    case NibrcProblemKind::too_large:
    case NibrcProblemKind::line_too_long:
    case NibrcProblemKind::unknown_option:
    case NibrcProblemKind::invalid_value:
    case NibrcProblemKind::unknown_theme:
    case NibrcProblemKind::unknown_key:
    case NibrcProblemKind::long_lhs:
    case NibrcProblemKind::no_such_mapping:
    case NibrcProblemKind::document_value:
    case NibrcProblemKind::moving_value:
    case NibrcProblemKind::ex_failure:
    case NibrcProblemKind::overridden:
    case NibrcProblemKind::inert_option:
    case NibrcProblemKind::reserved_option:
    case NibrcProblemKind::refused_option:
    case NibrcProblemKind::fixed_option:
    case NibrcProblemKind::window_value:
        return std::nullopt;
    }
    std::unreachable();
}

// 名前か数を差し込む文。
[[nodiscard]] std::string filled_text(const NibrcProblem &problem, DisplayLanguage language)
{
    const std::string limit = std::to_string(problem.limit);
    switch (problem.kind)
    {
    case NibrcProblemKind::too_large:
        return ui_text_filled(UiMessage::nibrc_too_large, language, {limit});
    case NibrcProblemKind::line_too_long:
        return ui_text_filled(UiMessage::nibrc_line_too_long, language, {limit});
    case NibrcProblemKind::long_lhs:
        return ui_text_filled(UiMessage::nibrc_long_lhs, language, {limit});
    case NibrcProblemKind::unknown_option:
        return named(problem, language, UiMessage::nibrc_unknown_option,
                     UiMessage::nibrc_unknown_option_candidate);
    case NibrcProblemKind::unknown_theme:
        return named(problem, language, UiMessage::nibrc_unknown_theme,
                     UiMessage::nibrc_unknown_theme_candidate);
    case NibrcProblemKind::unknown_key:
        return named(problem, language, UiMessage::nibrc_unknown_key,
                     UiMessage::nibrc_unknown_key_candidate);
    case NibrcProblemKind::invalid_value:
        return ui_text_filled(UiMessage::nibrc_invalid_value, language, {problem.name});
    case NibrcProblemKind::no_such_mapping:
        return ui_text_filled(UiMessage::nibrc_no_such_mapping, language, {problem.name});
    case NibrcProblemKind::document_value:
        return ui_text_filled(UiMessage::nibrc_document_value, language, {problem.name});
    case NibrcProblemKind::moving_value:
        return ui_text_filled(UiMessage::nibrc_moving_value, language, {problem.name});
    case NibrcProblemKind::ex_failure:
        return ui_text_filled(UiMessage::nibrc_ex_failure, language, {problem.name});
    case NibrcProblemKind::overridden:
        return ui_text_filled(UiMessage::nibrc_overridden, language,
                              {problem.name, std::to_string(problem.line)});
    case NibrcProblemKind::inert_option:
        return ui_text_filled(UiMessage::nibrc_inert_option, language, {problem.name});
    case NibrcProblemKind::reserved_option:
        return ui_text_filled(UiMessage::nibrc_reserved_option, language, {problem.name});
    case NibrcProblemKind::refused_option:
        return ui_text_filled(UiMessage::nibrc_refused_option, language, {problem.name});
    case NibrcProblemKind::fixed_option:
        return ui_text_filled(UiMessage::nibrc_fixed_option, language,
                              {problem.name, problem.value});
    case NibrcProblemKind::window_value:
        return ui_text_filled(UiMessage::nibrc_window_value, language, {problem.name});
    case NibrcProblemKind::hash_comment:
    case NibrcProblemKind::invalid_text:
    case NibrcProblemKind::bad_leader:
    case NibrcProblemKind::empty_keys:
    case NibrcProblemKind::unwritable_mapping:
    case NibrcProblemKind::question:
    case NibrcProblemKind::syntax_command:
    case NibrcProblemKind::command:
    case NibrcProblemKind::range:
        return std::string(
            ui_text(plain_message(problem.kind).value_or(UiMessage::nibrc_command), language));
    }
    std::unreachable();
}

// 断りの文の行の番号の並び（先頭の 3 つ・残りがあれば `…`）。
[[nodiscard]] std::string listed_lines(const std::vector<NibrcIssue> &errors, std::size_t total)
{
    constexpr std::size_t shown = 3;
    std::string lines = std::to_string(errors.front().line);
    for (std::size_t index = 1; index < std::min(errors.size(), shown); ++index)
    {
        lines += ", " + std::to_string(errors.at(index).line);
    }
    return total > shown ? lines + ", …" : lines;
}
} // namespace

DiagnosticSeverity nibrc_problem_severity(NibrcProblemKind kind) noexcept
{
    switch (kind)
    {
    case NibrcProblemKind::too_large:
    case NibrcProblemKind::hash_comment:
    case NibrcProblemKind::line_too_long:
    case NibrcProblemKind::invalid_text:
    case NibrcProblemKind::unknown_option:
    case NibrcProblemKind::invalid_value:
    case NibrcProblemKind::unknown_theme:
    case NibrcProblemKind::unknown_key:
    case NibrcProblemKind::long_lhs:
    case NibrcProblemKind::bad_leader:
    case NibrcProblemKind::empty_keys:
    case NibrcProblemKind::unwritable_mapping:
    case NibrcProblemKind::no_such_mapping:
    case NibrcProblemKind::document_value:
    case NibrcProblemKind::moving_value:
    case NibrcProblemKind::question:
    case NibrcProblemKind::syntax_command:
    case NibrcProblemKind::command:
    case NibrcProblemKind::range:
    case NibrcProblemKind::ex_failure:
    case NibrcProblemKind::refused_option:
    case NibrcProblemKind::window_value:
        return DiagnosticSeverity::error;
    case NibrcProblemKind::overridden:
    case NibrcProblemKind::inert_option:
    case NibrcProblemKind::reserved_option:
    case NibrcProblemKind::fixed_option:
        return DiagnosticSeverity::warning;
    }
    std::unreachable();
}

std::string nibrc_problem_text(const NibrcProblem &problem, DisplayLanguage language)
{
    return filled_text(problem, language);
}

std::optional<std::string> nibrc_skipped_text(const NibrcOverlay &overlay, DisplayLanguage language)
{
    const auto is_error = [](const NibrcIssue &issue)
    { return issue.severity == DiagnosticSeverity::error; };
    const auto first = std::ranges::find_if(overlay.issues, is_error);
    if (first == overlay.issues.end())
    {
        // 上限の 100 件が警告で埋まり、誤りが数だけ数えた側にしか無いときも黙らない（行の番号は
        // 持っていないので数だけ）。
        if (overlay.dropped_errors == 0)
        {
            return std::nullopt;
        }
        return ui_text_filled(UiMessage::nibrc_skipped_count, language,
                              {std::to_string(overlay.dropped_errors)});
    }
    const std::string line = std::to_string(first->line);
    const std::string text = nibrc_problem_text(first->problem, language);
    const auto others = static_cast<std::size_t>(std::ranges::count_if(overlay.issues, is_error)) -
                        1U + overlay.dropped_errors;
    if (others == 0)
    {
        return ui_text_filled(UiMessage::nibrc_skipped, language, {line, text});
    }
    return ui_text_filled(UiMessage::nibrc_skipped_more, language,
                          {line, std::to_string(others), text});
}

std::optional<std::string> nibrc_refused_text(const NibrcOverlay &overlay, DisplayLanguage language)
{
    std::vector<NibrcIssue> errors;
    std::ranges::copy_if(overlay.issues, std::back_inserter(errors), [](const NibrcIssue &issue)
                         { return issue.severity == DiagnosticSeverity::error; });
    const std::size_t total = errors.size() + overlay.dropped_errors;
    if (total == 0)
    {
        return std::nullopt;
    }
    const std::string count = std::to_string(total);
    if (errors.empty())
    {
        // 上限の 100 件が警告で埋まり、誤りが数だけ数えた側にしか無いとき。
        return ui_text_filled(UiMessage::nibrc_refused_count, language, {count});
    }
    const NibrcIssue &first = errors.front();
    const std::string text = nibrc_problem_text(first.problem, language);
    if (first.line == 0)
    {
        return ui_text_filled(UiMessage::nibrc_refused_file, language, {text});
    }
    return ui_text_filled(UiMessage::nibrc_refused, language,
                          {count, listed_lines(errors, total), text});
}

std::pair<std::size_t, std::size_t> nibrc_first_error(std::string_view bytes,
                                                      const NibrcOverlay &overlay) noexcept
{
    const auto first =
        std::ranges::find(overlay.issues, DiagnosticSeverity::error, &NibrcIssue::severity);
    if (first == overlay.issues.end() || first->line == 0)
    {
        return {0, 0};
    }
    const std::size_t begin = first->range.begin.value;
    const std::size_t mark = bytes.starts_with(byte_order_mark()) ? byte_order_mark().size() : 0U;
    // 誤りの前の最後の改行の次が行の頭（1 行目なら BOM の次）。
    const std::size_t feed = bytes.substr(0, begin).rfind('\n');
    const std::size_t line = feed == std::string_view::npos ? mark : feed + 1U;
    return {first->line, begin - std::min(begin, line)};
}

std::vector<Diagnostic> nibrc_diagnostics(const NibrcOverlay &overlay, DisplayLanguage language)
{
    std::vector<Diagnostic> diagnostics;
    diagnostics.reserve(overlay.issues.size());
    for (const NibrcIssue &issue : overlay.issues)
    {
        diagnostics.push_back(
            Diagnostic{issue.range, issue.severity, nibrc_problem_text(issue.problem, language)});
    }
    return diagnostics;
}

std::string nibrc_template(DisplayLanguage language)
{
    constexpr std::string_view comment = "\" ";
    constexpr std::string_view line_end = "\r\n";
    std::string text;
    for (const UiMessage message :
         {UiMessage::nibrc_template_intro, UiMessage::nibrc_template_comment})
    {
        text += comment;
        text += ui_text(message, language);
        text += line_end;
    }
    // 例の行は `:` の行に打つ字そのもの（訳さない）。
    for (const std::string_view example :
         {std::string_view{"set scrolloff=5"}, std::string_view{"nnoremap <leader>w :w<CR>"}})
    {
        text += comment;
        text += example;
        text += line_end;
    }
    return text;
}
} // namespace nenenib::core
