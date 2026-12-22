// scope `--ex-lines` の続き（#2435）。`:sort` の字面と、oracle の fixture にできない形（Nib が断る
// 形・Vim の報せ・`:g` の中・16 MiB の本文）を確かめる。本文とキャレットと undo とマークの正本は
// fixture（`ex-sort-`）。
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExFailure.hpp"
#include "ExLineCommand.hpp"
#include "ExLineVerb.hpp"
#include "ExLinesRequest.hpp"
#include "ExResult.hpp"
#include "ExSortCommand.hpp"
#include "ExSortKey.hpp"
#include "ExSortOptions.hpp"
#include "Offset.hpp"
#include "Scopes.hpp"
#include "Selection.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "VimEditorView.hpp"
#include "VimReplaceRange.hpp"
#include "VimStep.hpp"
#include "VimTestSupport.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
using nenenib::core::ExFailure;
using nenenib::core::ExSortKey;

[[nodiscard]] core::ExLinesRequest sort_of(std::string_view text)
{
    const auto parsed = core::lines_command(text);
    return parsed.has_value() && parsed.value().has_value()
               ? parsed.value().value()
               : core::ExLinesRequest{std::nullopt, core::ExLineVerb::yank_lines, '?', 999};
}

[[nodiscard]] core::ExSortOptions options_of(std::string_view text)
{
    return sort_of(text).sort.value_or(
        core::ExSortOptions{ExSortKey::text, true, true, true, std::string{"?"}, '?'});
}

[[nodiscard]] bool sort_fails(std::string_view text, ExFailure failure)
{
    const auto parsed = core::lines_command(text);
    return parsed.has_value() && !parsed.value().has_value() && parsed.value().error() == failure;
}

void verify_sort_names()
{
    expect(core::is_sort_command("sor") && core::is_sort_command("sort") &&
               core::is_sort_command("sort!") && core::is_sort_command("sor n") &&
               !core::is_sort_command("so") && !core::is_sort_command("s") &&
               !core::is_sort_command("sorts") && !core::is_sort_command("source"),
           ":sor and :sort are sort, :so :s :sorts :source are not");
    expect(sort_of("sor").verb == core::ExLineVerb::sort_lines && !sort_of("sort").bang &&
               sort_of("sort!").bang && sort_of("sort! n").bang,
           ":sort reads its bang");
}

void verify_sort_flags()
{
    const core::ExSortOptions plain = options_of("sort");
    expect(plain.key == ExSortKey::text && !plain.ignore_case && !plain.unique && !plain.on_match &&
               !plain.pattern.has_value(),
           "a bare :sort compares the text");
    const core::ExSortOptions flags = options_of("sort i u  r\t");
    expect(flags.ignore_case && flags.unique && flags.on_match, ":sort reads i u r with blanks");
    expect(options_of("sort n").key == ExSortKey::decimal &&
               options_of("sort x").key == ExSortKey::hexadecimal &&
               options_of("sort o").key == ExSortKey::octal &&
               options_of("sort b").key == ExSortKey::binary &&
               options_of("sort f").key == ExSortKey::floating,
           "each number flag picks its key");
    expect(options_of("sort i \"u").ignore_case && !options_of("sort i \"u").unique,
           "a quote starts a comment");
}

void verify_sort_patterns()
{
    const core::ExSortOptions slashed = options_of("sort /a|b\"c/ x");
    expect(slashed.pattern == std::optional<std::string>{"a|b\"c"} && slashed.delimiter == '/' &&
               slashed.key == ExSortKey::hexadecimal,
           "a bar and a quote inside the pattern are letters");
    const core::ExSortOptions hashed = options_of("sort #\\#[#]# n");
    expect(hashed.pattern == std::optional<std::string>{"\\#[#]"} && hashed.delimiter == '#',
           "any non-letter delimits the pattern and a collection may hold it");
    expect(options_of("sort //").pattern == std::optional<std::string>{""},
           "an empty pattern is kept for the last search");
    const auto ranged = core::evaluate_ex("2,3sort /a|b/ r", core::default_editor_settings(),
                                          core::Appearance::dark);
    const auto lines = ranged.has_value() ? ranged.value().lines : std::nullopt;
    expect(lines.has_value() && lines.value().range.has_value() && lines.value().sort.has_value() &&
               lines.value().sort.value().pattern == std::optional<std::string>{"a|b"},
           "evaluate_ex lets :sort read the bar in its pattern and keeps the range");
}

void verify_sort_failures()
{
    expect(sort_fails("sort z", ExFailure::invalid_argument) &&
               sort_fails("sort nx", ExFailure::invalid_argument) &&
               sort_fails("sort n f", ExFailure::invalid_argument) &&
               sort_fails("sort nn", ExFailure::invalid_argument) &&
               sort_fails("sort /a/ /b/", ExFailure::invalid_argument) &&
               sort_fails("sort /a", ExFailure::invalid_argument) &&
               sort_fails("sort 1", ExFailure::invalid_argument),
           "Vim's E475 E474 E654 are E474 in Nib");
    expect(sort_fails("sort l", ExFailure::unsupported_argument) &&
               sort_fails("sort i | p", ExFailure::unsupported_argument) &&
               sort_fails("sort \\a\\", ExFailure::unsupported_argument) &&
               sort_fails("sort \xC3\xA9"
                          "a\xC3\xA9",
                          ExFailure::unsupported_argument),
           "the locale flag, a following command and unread delimiters are refused");
    const auto global = core::global_command("g/a/sort");
    expect(global.has_value() && !global.value().has_value() &&
               global.value().error() == ExFailure::unsupported_argument,
           ":sort is not run inside :g yet");
}

[[nodiscard]] std::string notice_of(app::EditorController &controller, std::string_view keys)
{
    vim_normal(controller, keys);
    const auto &message = controller.frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

void verify_sort_notices()
{
    Editing editing;
    open_vim_document(editing, "c\nc\nc\nc\nb");
    auto &controller = editing.controller();
    expect(notice_of(controller, ":sort //<CR>") == "E35: No previous regular expression" &&
               notice_of(controller, ":sort l<CR>") == "Not supported: sort l" &&
               notice_of(controller, ":sort nx<CR>") == "E474: Invalid argument" &&
               whole_vim_body(controller) == "c\nc\nc\nc\nb",
           "the refused forms keep the text");
    expect(notice_of(controller, ":sort u<CR>") == "3 fewer lines" &&
               whole_vim_body(controller) == "b\nc",
           "dropping more than 'report' lines says so");
    vim_normal(controller, "u");
    expect(whole_vim_body(controller) == "c\nc\nc\nc\nb", "one u brings the lines back");
}

// 番号 n の行（`row 0000123` の後ろを x で埋めた 31 バイト）。
[[nodiscard]] std::string numbered_row(std::size_t number)
{
    constexpr std::size_t digits = 7;
    constexpr std::size_t width = 31;
    const std::string written = std::to_string(number);
    std::string row = "row " + std::string(digits - written.size(), '0') + written;
    row.resize(width, 'x');
    return row;
}

// 16 MiB・54 万行の本文（下から上へ並んだ番号）を `:sort n` で 1 回で並べる。行を 1 回だけ組み直す
// 1 つの置き換えになる（engine の答え）。
void verify_large_sort()
{
    constexpr std::size_t count = 540'000;
    std::string body;
    body.reserve(count * (numbered_row(1).size() + 1));
    for (std::size_t at = 0; at < count; ++at)
    {
        body += numbered_row(count - at);
        body.push_back('\n');
    }
    body.pop_back();
    const auto text = core::TextBuffer::from_utf8(body).value();
    const core::VimEditorView view{text, core::collapsed_at(core::Offset{0}), std::nullopt};
    const core::VimStep step = core::vim_lines_edited(empty_vim_state(), view, sort_of("sort n"));
    const auto *replaced = std::get_if<core::VimReplaceRange>(&step.effect);
    expect(text.size_bytes() >= std::size_t{16} * 1024 * 1024 && replaced != nullptr &&
               replaced->range.begin == core::Offset{0} &&
               replaced->range.end == core::Offset{text.size_bytes()} &&
               replaced->utf8.size() == text.size_bytes() &&
               replaced->utf8.starts_with(numbered_row(1) + "\n" + numbered_row(2)) &&
               replaced->utf8.ends_with(numbered_row(count)),
           "a 16 MiB :sort n is one replacement of the whole range");
}
} // namespace

void verify_ex_sort()
{
    verify_sort_names();
    verify_sort_flags();
    verify_sort_patterns();
    verify_sort_failures();
    verify_sort_notices();
    verify_large_sort();
}
} // namespace nenenib::tests
