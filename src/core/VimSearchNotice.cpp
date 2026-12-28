#include "VimSearchNotice.hpp"

#include "Offset.hpp"
#include "Utf8.hpp"

#include <string>
#include <string_view>
#include <utility>

namespace nenenib::core
{
namespace
{
constexpr std::string_view not_found_prefix = "E486: Pattern not found: ";
constexpr std::string_view not_found_alone = "E486: Pattern not found";

// 未対応の構文の文言（Vim には無い報せなので本実装のもの）。
[[nodiscard]] std::string_view unsupported_text(VimPatternFailure failure)
{
    switch (failure)
    {
    // 群の失敗は Vim 9.1 の文言（ADR 0184 の決定 3）。
    case VimPatternFailure::group:
        return "E54: Unmatched \\(";
    case VimPatternFailure::unclosed_plain_group:
        return "E53: Unmatched \\%(";
    case VimPatternFailure::unmatched_close:
        return "E55: Unmatched \\)";
    case VimPatternFailure::too_many_groups:
        return "E872: (NFA regexp) Too many '('";
    case VimPatternFailure::quantifier:
        return "Unsupported pattern item: \\}, or a multi on a group edge inside a character";
    // 量の失敗は Vim 9.1 の NFA の文言（ADR 0184 の決定 2）。E866 の文字は値に持たないので
    // 「multi」と書く（Vim は打った文字 `+` `{` を書く）。
    case VimPatternFailure::brace:
        return "E554: Syntax error in \\{...}";
    case VimPatternFailure::misplaced:
        return "E866: (NFA regexp) Misplaced multi";
    case VimPatternFailure::multi_after_multi:
        return "E871: (NFA regexp) Can't have a multi follow a multi";
    // Vim 9.1 の e_nfa_regexp_cannot_repeat_str（ADR 0184 の決定 5）。
    case VimPatternFailure::repeated_match_begin:
        return "E888: (NFA regexp) cannot repeat \\zs";
    case VimPatternFailure::repeated_match_end:
        return "E888: (NFA regexp) cannot repeat \\ze";
    case VimPatternFailure::too_complex:
        return "E363: pattern uses more memory than 'maxmempattern'";
    case VimPatternFailure::magic:
        return "Unsupported pattern item: \\v \\V \\m \\M";
    case VimPatternFailure::escape:
        return "Unsupported pattern escape";
    case VimPatternFailure::previous_substitute:
        return "Unsupported pattern item: ~";
    case VimPatternFailure::offset:
        return "Search offset is not supported";
    case VimPatternFailure::invalid_utf8:
        return "Unsupported pattern: invalid UTF-8";
    }
    std::unreachable();
}

// 'nowrapscan' の端の報せ（Vim 9.1 の e_search_hit_bottom_without_match_for_str ほか・#1561）。
constexpr std::string_view hit_bottom_prefix = "E385: Search hit BOTTOM without match for: ";
constexpr std::string_view hit_top_prefix = "E384: Search hit TOP without match for: ";
// `:g` の報せ（Vim 9.1 の ex_global の smsg・E 番号の無い文言・ADR 0168 の段 3a）。
constexpr std::string_view global_not_found_prefix = "Pattern not found: ";
constexpr std::string_view global_every_line_prefix = "Pattern found in every line: ";

// 表示できる長さに収める。切るのは入力の文を知らせに入れる所の 1 本 clipped_display_text（code
// point の境目で落として「…」・#1568 / #1616）。表示できない文字があれば E486 の文言だけを出す。
[[nodiscard]] DisplayText not_found_message(std::string_view pattern,
                                            std::string_view prefix = not_found_prefix)
{
    std::string text(prefix);
    text += pattern;
    return clipped_display_text(text).value_or(DisplayText::parse(not_found_alone).value());
}

[[nodiscard]] DisplayText message_of(std::string_view text)
{
    return DisplayText::parse(text).value_or(DisplayText::parse(not_found_alone).value());
}

// `:s` の数の報せ（Vim の do_sub_msg の文言）。count_only なら match、ほかは substitution。
[[nodiscard]] DisplayText counted_message(const VimSearchNotice &notice, bool count_only)
{
    std::string text = std::to_string(notice.count);
    const std::string_view noun = count_only ? " match" : " substitution";
    text += noun;
    if (notice.count != 1)
    {
        text += count_only ? "es" : "s";
    }
    text += " on " + std::to_string(notice.lines) + (notice.lines == 1 ? " line" : " lines");
    return message_of(text);
}
// `:y` の数の報せ（Vim の op_yank の文言）。名指しなら into "x を足す。
[[nodiscard]] DisplayText yanked_message(const VimSearchNotice &notice)
{
    std::string text = std::to_string(notice.count) + " lines yanked";
    if (!notice.pattern.empty())
    {
        text += " into \"" + notice.pattern;
    }
    return message_of(text);
}

// 検索が端で折り返した報せ。
[[nodiscard]] DisplayText wrapped_message(VimSearchNoticeKind kind)
{
    return message_of(kind == VimSearchNoticeKind::wrapped_to_top
                          ? "search hit BOTTOM, continuing at TOP"
                          : "search hit TOP, continuing at BOTTOM");
}

// 探すパターンが無いときの報せ（E35・E33・`;` の後ろに検索が無い E386）。
[[nodiscard]] DisplayText unsearchable_message(VimSearchNoticeKind kind)
{
    if (kind == VimSearchNoticeKind::no_previous_pattern)
    {
        return message_of("E35: No previous regular expression");
    }
    return message_of(kind == VimSearchNoticeKind::expected_chained_search
                          ? "E386: Expected '?' or '/' after ';'"
                          : "E33: No previous substitute regular expression");
}

// Ex の範囲と回数の誤り（E16・E481・E20・E493・E939）。
[[nodiscard]] DisplayText range_message(VimSearchNoticeKind kind)
{
    if (kind == VimSearchNoticeKind::invalid_range)
    {
        return message_of("E16: Invalid range");
    }
    if (kind == VimSearchNoticeKind::no_range_allowed)
    {
        return message_of("E481: No range allowed");
    }
    if (kind == VimSearchNoticeKind::mark_not_set)
    {
        return message_of("E20: Mark not set");
    }
    return message_of(kind == VimSearchNoticeKind::backwards_range
                          ? "E493: Backwards range given"
                          : "E939: Positive count required");
}

// 行を動かす・写す・ずらす・貼る Ex の報せ（#2193 の段 1）。`:>` `:<` は Vim の op_shift の文言で、
// 3 行以上のときだけ出すので行は複数形。
[[nodiscard]] DisplayText rearranged_message(const VimSearchNotice &notice)
{
    const std::string count = std::to_string(notice.count);
    if (notice.kind == VimSearchNoticeKind::move_into_itself)
    {
        return message_of("E134: Cannot move a range of lines into itself");
    }
    if (notice.kind == VimSearchNoticeKind::nothing_in_register)
    {
        return message_of("E353: Nothing in register " + notice.pattern);
    }
    if (notice.kind == VimSearchNoticeKind::lines_moved)
    {
        return message_of(count + " lines moved");
    }
    if (notice.kind == VimSearchNoticeKind::more_lines)
    {
        return message_of(count + " more lines");
    }
    return message_of(count + " lines " + notice.pattern + "ed " + std::to_string(notice.lines) +
                      (notice.lines == 1 ? " time" : " times"));
}
} // namespace

DisplayText vim_search_message(const VimSearchNotice &notice)
{
    switch (notice.kind)
    {
    case VimSearchNoticeKind::pattern_not_found:
        return not_found_message(notice.pattern);
    case VimSearchNoticeKind::no_previous_pattern:
    case VimSearchNoticeKind::no_previous_substitute:
    case VimSearchNoticeKind::expected_chained_search:
        return unsearchable_message(notice.kind);
    case VimSearchNoticeKind::no_word_under_cursor:
        return message_of("E348: No string under cursor");
    case VimSearchNoticeKind::wrapped_to_top:
    case VimSearchNoticeKind::wrapped_to_bottom:
        return wrapped_message(notice.kind);
    case VimSearchNoticeKind::hit_bottom_without_match:
        return not_found_message(notice.pattern, hit_bottom_prefix);
    case VimSearchNoticeKind::hit_top_without_match:
        return not_found_message(notice.pattern, hit_top_prefix);
    case VimSearchNoticeKind::unsupported_pattern:
        return message_of(unsupported_text(notice.failure.value_or(VimPatternFailure::escape)));
    case VimSearchNoticeKind::substitutions:
        return counted_message(notice, false);
    case VimSearchNoticeKind::matches:
        return counted_message(notice, true);
    case VimSearchNoticeKind::invalid_range:
    case VimSearchNoticeKind::no_range_allowed:
    case VimSearchNoticeKind::mark_not_set:
    case VimSearchNoticeKind::backwards_range:
    case VimSearchNoticeKind::positive_count:
        return range_message(notice.kind);
    case VimSearchNoticeKind::pattern_too_complex:
        return message_of("E363: pattern uses more memory than 'maxmempattern'");
    case VimSearchNoticeKind::confirm_in_replay:
        return message_of("Not supported: the c flag of :s in a replay");
    case VimSearchNoticeKind::confirm_with_operator:
        return message_of("Not supported: the c flag of :s with an operator");
    case VimSearchNoticeKind::confirm_in_global:
        return message_of("Not supported: the c flag of :s in :g");
    case VimSearchNoticeKind::fewer_lines:
        return message_of(std::to_string(notice.count) + " fewer lines");
    case VimSearchNoticeKind::lines_yanked:
        return yanked_message(notice);
    case VimSearchNoticeKind::no_lines_in_buffer:
        return message_of("--No lines in buffer--");
    case VimSearchNoticeKind::global_not_found:
        return not_found_message(notice.pattern, global_not_found_prefix);
    case VimSearchNoticeKind::global_every_line:
        return not_found_message(notice.pattern, global_every_line_prefix);
    case VimSearchNoticeKind::not_supported:
        return message_of("Not supported");
    case VimSearchNoticeKind::invalid_argument:
        return message_of("E474: Invalid argument");
    case VimSearchNoticeKind::move_into_itself:
    case VimSearchNoticeKind::nothing_in_register:
    case VimSearchNoticeKind::lines_moved:
    case VimSearchNoticeKind::more_lines:
    case VimSearchNoticeKind::lines_shifted:
        return rearranged_message(notice);
    }
    std::unreachable();
}
} // namespace nenenib::core
