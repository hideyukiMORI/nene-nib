// scope `--ex-lines`（ADR 0168 の段 3a・Issue #1654）。`:d` `:y` と `:g` `:v` の字面（lines_command
// と global_command・evaluate_ex）と、oracle の fixture にできない形（報せの文言・段 3a が断る形・
// `.` に積まないこと・undo 1 単位・CRLF の文書・変更の印・クリップボードの替え玉）を controller と
// engine の道で確かめる。本文とキャレットとレジスタの答えの正本は fixture（`ex-delete-` `ex-yank-`
// `ex-global-`・Vim 9.1 の実測）。
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExFailure.hpp"
#include "ExGlobalRequest.hpp"
#include "ExLineCommand.hpp"
#include "ExLineVerb.hpp"
#include "ExLinesRequest.hpp"
#include "ExRange.hpp"
#include "ExResult.hpp"
#include "ExSubstituteRequest.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "Offset.hpp"
#include "SaveDocument.hpp"
#include "Scopes.hpp"
#include "Selection.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "VimChange.hpp"
#include "VimEditorView.hpp"
#include "VimNoEffect.hpp"
#include "VimRepeatFailure.hpp"
#include "VimStep.hpp"
#include "VimTestSupport.hpp"

#include <cstddef>
#include <limits>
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
using nenenib::core::ExLineVerb;

constexpr std::string_view seven_lines = "l1 a\n  l2 b\nl3 a\n\tl4 b\nl5 a\n  l6 b\nl7 a";

[[nodiscard]] core::ExLinesRequest unread_lines()
{
    return core::ExLinesRequest{std::nullopt, ExLineVerb::yank_lines, '?', std::size_t{999}};
}

[[nodiscard]] core::ExLinesRequest lines_of(std::string_view text)
{
    const auto parsed = core::lines_command(text);
    return parsed.has_value() && parsed.value().has_value() ? parsed.value().value()
                                                            : unread_lines();
}

[[nodiscard]] bool lines_fail(std::string_view text, ExFailure failure)
{
    const auto parsed = core::lines_command(text);
    return parsed.has_value() && !parsed.value().has_value() && parsed.value().error() == failure;
}

[[nodiscard]] bool global_fails(std::string_view text, ExFailure failure)
{
    const auto parsed = core::global_command(text);
    return parsed.has_value() && !parsed.value().has_value() && parsed.value().error() == failure;
}

void verify_lines_command_text()
{
    const auto plain = lines_of("d");
    expect(plain.verb == ExLineVerb::delete_lines && !plain.register_name.has_value() &&
               !plain.count.has_value(),
           ":d reads with no register and no count");
    const auto full = lines_of("delete a 3");
    expect(full.register_name == std::optional<char>{'a'} &&
               full.count == std::optional<std::size_t>{3},
           ":delete a 3 reads the register and the count");
    expect(lines_of("d a2").count == std::optional<std::size_t>{2} &&
               lines_of("d3").count == std::optional<std::size_t>{3} &&
               !lines_of("d 1").register_name.has_value(),
           "a digit is the count, never a register (Vim's EX_COUNT)");
    expect(lines_of("y A").verb == ExLineVerb::yank_lines &&
               lines_of("y A").register_name == std::optional<char>{'A'} &&
               lines_of("ya").verb == ExLineVerb::yank_lines &&
               lines_of("yank _").register_name == std::optional<char>{'_'},
           ":y :ya :yank read like :d");
    expect(lines_of("d \"note").verb == ExLineVerb::delete_lines &&
               !lines_of("d \"note").register_name.has_value(),
           "a double quote starts a comment, not the unnamed register");
    expect(lines_of("d 99999999999999999999999").count ==
               std::optional<std::size_t>{std::numeric_limits<std::size_t>::max()},
           "a huge count saturates (Vim clamps it to the last line)");
    expect(lines_fail("d!", ExFailure::no_bang_allowed) &&
               lines_fail("y!", ExFailure::no_bang_allowed),
           ":d! and :y! are E477");
    expect(lines_fail("d a b", ExFailure::trailing_characters) &&
               lines_fail("d 2x", ExFailure::trailing_characters) &&
               lines_fail("d .", ExFailure::trailing_characters) &&
               lines_fail("d 2 l", ExFailure::trailing_characters),
           "trailing characters after the register and the count are E488");
    for (const std::string_view text : {"dl", "dp", "dell", "deletep", "d #", "d|1d", "d 2|y"})
    {
        expect(lines_fail(text, ExFailure::unsupported_argument),
               "the print flags, the # register and a following | command are refused");
    }
    for (const std::string_view text : {"da", "display", "dig", "yy", "s/a/b/", "g/a/d"})
    {
        expect(!core::lines_command(text).has_value(), "other commands are not :d or :y");
    }
}

void verify_global_command_text()
{
    const auto parsed = core::global_command("g/a\\/b/d a 2");
    const bool read = parsed.has_value() && parsed.value().has_value();
    const auto *const removal =
        read ? std::get_if<core::ExLinesRequest>(&parsed.value().value().command) : nullptr;
    expect(read && !parsed.value().value().inverted && parsed.value().value().pattern == "a\\/b" &&
               removal != nullptr && removal->register_name == std::optional<char>{'a'} &&
               removal->count == std::optional<std::size_t>{2},
           ":g reads the pattern as typed and the :d command with its register and count");
    for (const std::string_view text : {"g!/a/d", "v/a/d", "vglobal/a/d", "g! /a/d"})
    {
        const auto inverted = core::global_command(text);
        expect(inverted.has_value() && inverted.value().has_value() &&
                   inverted.value().value().inverted,
               ":g! and :v keep the lines that do not match");
    }
    const auto substitute = core::global_command("global#a#s/l/X/g");
    expect(
        substitute.has_value() && substitute.value().has_value() &&
            substitute.value().value().delimiter == '#' &&
            std::holds_alternative<core::ExSubstituteRequest>(substitute.value().value().command),
        ":g carries the :s family as its command");
    const auto bar = core::global_command("g/a|b/:d");
    expect(bar.has_value() && bar.value().has_value() && bar.value().value().pattern == "a|b",
           "a bar inside the :g pattern is a character and a leading colon is skipped");
}

void verify_global_command_failures()
{
    expect(global_fails("g", ExFailure::global_pattern_missing) &&
               global_fails("g!", ExFailure::global_pattern_missing),
           "a :g without a pattern is E148");
    expect(global_fails("g xaxd", ExFailure::letter_delimiter), "a letter delimiter is E146");
    expect(global_fails("v!/a/d", ExFailure::no_bang_allowed), ":v! is E477");
    for (const std::string_view text :
         {"g/a/", "g/a", "g/a/p", "g/a/normal Ax", "g/a/m5", "g/a/t+1", "g/a/m'a", "g/a/pu",
          "g/a/y", "g/a/.,+1d", "g/a/.s/l/X/", "g/a/g/l/d", "g/a/v/l/d", "g/a/s/l/X/n",
          "g/a/s/l/X/ 2", "g/a/d|1d", "g/a/dl", "g\\/d", "g\\&d"})
    {
        expect(global_fails(text, ExFailure::unsupported_argument),
               "commands :g does not run yet are a closed failure");
    }
    for (const std::string_view text : {"gu", "goto", "vsplit", "vs", "d", "s/a/b/"})
    {
        expect(!core::global_command(text).has_value(), "other commands are not :g");
    }
}

void verify_global_through_evaluate()
{
    const auto ranged =
        core::evaluate_ex("2,5g/a|b/d", core::default_editor_settings(), core::Appearance::dark);
    const bool global = ranged.has_value() && ranged.value().global.has_value();
    expect(global && ranged.value()
                         .global
                         .value_or(core::ExGlobalRequest{std::nullopt, false, '/', std::string{},
                                                         core::ExLinesRequest{}})
                         .range.has_value(),
           "evaluate_ex keeps the range and lets a bar in the :g pattern through");
    const auto yanked =
        core::evaluate_ex("%y a", core::default_editor_settings(), core::Appearance::dark);
    expect(yanked.has_value() && yanked.value().lines.has_value(), "evaluate_ex reads :%y a");
}

[[nodiscard]] std::string message_of(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string{};
}

[[nodiscard]] std::string ran(app::EditorController &controller, std::string_view keys)
{
    vim_normal(controller, keys);
    return message_of(controller.frame());
}

void verify_line_notices()
{
    Editing editing;
    open_vim_document(editing, std::string(seven_lines));
    auto &controller = editing.controller();
    expect(ran(controller, ":2,4d<CR>") == "3 fewer lines", "more than 'report' lines are counted");
    static_cast<void>(controller.apply_frame(app::HistoryAction{core::HistoryDirection::undo}));
    expect(whole_vim_body(controller) == seven_lines, "one u undoes the whole :d");
    expect(ran(controller, ":2,3d<CR>u").empty(), "two lines are not reported");
    expect(ran(controller, ":g/a/d<CR>") == "4 fewer lines", ":g reports the lines it deleted");
    static_cast<void>(controller.apply_frame(app::HistoryAction{core::HistoryDirection::undo}));
    expect(whole_vim_body(controller) == seven_lines, "one u undoes the whole :g (one Edit)");
    expect(ran(controller, ":2,4y<CR>") == "3 lines yanked" &&
               ran(controller, ":2,4y a<CR>") == "3 lines yanked into \"a" &&
               ran(controller, ":2,4y A<CR>") == "3 lines yanked into \"A" &&
               ran(controller, ":2,4y _<CR>").empty(),
           ":y reports the lines and the register it wrote");
    expect(ran(controller, ":g/zzz/d<CR>") == "Pattern not found: zzz" &&
               ran(controller, ":v/l/d<CR>") == "Pattern found in every line: l",
           ":g with no line to run on is a message, not an error");
    expect(ran(controller, ":d!<CR>") == "E477: No ! allowed" &&
               ran(controller, ":g<CR>") == "E148: Regular expression missing from :global" &&
               ran(controller, ":d 0<CR>") == "E939: Positive count required" &&
               ran(controller, ":d a b<CR>") == "E488: Trailing characters" &&
               ran(controller, ":9d<CR>") == "E16: Invalid range",
           "the failures keep Vim's words");
    expect(ran(controller, ":g/a/p<CR>") == "Not supported: g/a/p" &&
               whole_vim_body(controller) == seven_lines,
           "a :g command stage 3a does not run is refused before anything changes");
    expect(ran(controller, ":s/l/Q/<CR>u:g/b/s/b/~~/<CR>") == "Not supported" &&
               whole_vim_body(controller) == seven_lines,
           "a ~ that grows line by line inside :g is refused, nothing is replaced");
    expect(ran(controller, ":%d<CR>") == "--No lines in buffer--" &&
               whole_vim_body(controller).empty(),
           "deleting every line says the buffer is empty");
}

// `:g` の中の `c`（打った `c` と `&&` が引き継いだ `c`）は問いを開かず、本文・履歴・
// レジスタを変えずに断る（#1743・問う形は #1744）。`c` の無い `:g/a/s//X/` は置き換える。
void verify_global_confirm_refused()
{
    constexpr std::string_view refused = "Not supported: the c flag of :s in :g";
    Editing typed;
    open_vim_document(typed, std::string(seven_lines));
    auto &controller = typed.controller();
    vim_normal(controller, "$x");
    const std::string before = whole_vim_body(controller);
    expect(ran(controller, ":g/a/s//X/c<CR>") == refused && whole_vim_body(controller) == before &&
               controller.vim_state().unnamed_register.value().text == "a",
           ":g/a/s//X/c is refused before anything changes");
    vim_normal(controller, "u");
    expect(whole_vim_body(controller) == seven_lines,
           "the refused :g leaves no undo unit (one u undoes the x before it)");
    Editing kept;
    open_vim_document(kept, std::string(seven_lines));
    auto &again = kept.controller();
    vim_normal(again, ":s/a/b/c<CR>q");
    expect(whole_vim_body(again) == seven_lines, "q answers the question without replacing");
    expect(ran(again, ":g/a/&&<CR>") == refused && whole_vim_body(again) == seven_lines,
           "the c that :g/a/&& keeps from the last :s is refused the same way");
    Editing plain;
    open_vim_document(plain, std::string(seven_lines));
    vim_normal(plain.controller(), ":g/a/s//X/<CR>");
    expect(whole_vim_body(plain.controller()) == "l1 X\n  l2 b\nl3 X\n\tl4 b\nl5 X\n  l6 b\nl7 X",
           ":g/a/s//X/ without c still replaces on the marked lines");
}

void verify_line_records()
{
    Editing editing;
    open_vim_document(editing, std::string(seven_lines));
    auto &controller = editing.controller();
    vim_normal(controller, "x:g/b/d<CR>:2y<CR>");
    expect(dot_record_is(controller.vim_state(), std::nullopt, "x"),
           ":d :y and :g are not the change . repeats");
    Editing crlf;
    open_vim_document(crlf, "a1\r\nb2\r\na3\r\nb4");
    vim_normal(crlf.controller(), ":g/b/d<CR>");
    static_cast<void>(
        crlf.controller().apply_frame(app::SaveDocument{sample_path(), core::TextEncoding::utf8}));
    expect(crlf.files().written() == "a1\r\na3", "the CRLF line breaks go with the lines");
    Editing clip;
    open_vim_document(clip, std::string(seven_lines));
    vim_normal(clip.controller(), ":2,3d +<CR>");
    expect(clip.clipboard().read().value_or(std::string{}) == "  l2 b\nl3 a\n" &&
               whole_vim_body(clip.controller()).starts_with("l1 a\n\tl4 b"),
           ":d + writes the deleted lines to the clipboard once (the scripted one)");
}

// `:m` `:t` `:co` `:j` `:>` `:<` `:pu` の字面（#2193 の段 1）。
void verify_moving_command_text()
{
    const auto moved = lines_of("m 0");
    expect(moved.verb == ExLineVerb::move_lines && moved.destination.has_value() &&
               lines_of("t$").verb == ExLineVerb::copy_lines &&
               lines_of("co.").verb == ExLineVerb::copy_lines &&
               lines_of("move+1").verb == ExLineVerb::move_lines,
           ":m :t :co read one destination address");
    expect(!lines_of("m").destination.has_value() && lines_of("m").verb == ExLineVerb::move_lines,
           ":m without an address reads (the engine answers E16)");
    expect(lines_fail("m!0", ExFailure::no_bang_allowed) &&
               lines_fail("m 1,2", ExFailure::unsupported_argument),
           ":m! is E477, a range is not a destination");
    const auto found = lines_of("m /a/").destination.value_or(core::ExRange{});
    expect(found.addresses.size() == 1 && found.addresses.front().searches.size() == 1 &&
               found.addresses.front().searches.front().pattern == "a",
           ":m /a/ reads a search as its destination");
    const auto joined = lines_of("j! 3");
    expect(joined.verb == ExLineVerb::join_lines && joined.bang &&
               joined.count == std::optional<std::size_t>{3} &&
               lines_fail("j x", ExFailure::trailing_characters) &&
               lines_fail("j l", ExFailure::unsupported_argument),
           ":j reads ! and a count, the print flags are not read yet");
    const auto shifted = lines_of(">> 2");
    expect(shifted.verb == ExLineVerb::shift_right && shifted.amount == 2 &&
               shifted.count == std::optional<std::size_t>{2} &&
               lines_of("<").verb == ExLineVerb::shift_left &&
               lines_fail(">!", ExFailure::no_bang_allowed) && lines_of("> >").amount == 2 &&
               lines_fail("> x", ExFailure::trailing_characters),
           ":> :< count the repeated letters and read a count");
    // Vim は名前の後ろの空白を 1 回だけ飛ばしてから続きの同じ字を数える（#2193 のレビュー m1）。
    expect(lines_of("> >>").amount == 3 && lines_of(">  >").amount == 2 &&
               lines_of("> >2").count == std::optional<std::size_t>{2} &&
               lines_fail("> > >", ExFailure::trailing_characters) &&
               lines_fail(">> >", ExFailure::trailing_characters) &&
               lines_fail("< < <", ExFailure::trailing_characters),
           "a blank after the run of letters ends the shift amount (E488)");
    const auto put = lines_of("pu! a");
    expect(put.verb == ExLineVerb::put_lines && put.bang &&
               put.register_name == std::optional<char>{'a'} &&
               lines_of("put 3").register_name == std::optional<char>{'3'} &&
               !lines_of("pu \"x").register_name.has_value() &&
               lines_of("pu %").register_name == std::optional<char>{'%'} &&
               lines_of("pu /").register_name == std::optional<char>{'/'} &&
               lines_fail("pu .", ExFailure::unsupported_argument) &&
               lines_fail("pu a b", ExFailure::trailing_characters),
           ":pu reads ! and a register name (a digit is a register)");
    expect(lines_fail("ma", ExFailure::argument_required) && !core::lines_command("p").has_value(),
           ":ma is :mark (#2320) and :p is :print, not :move and :put");
}

void verify_moving_notices()
{
    Editing editing;
    open_vim_document(editing, std::string(seven_lines));
    auto &controller = editing.controller();
    expect(ran(controller, ":1,3m$<CR>") == "3 lines moved", ":m reports more than 2 lines");
    static_cast<void>(controller.apply_frame(app::HistoryAction{core::HistoryDirection::undo}));
    expect(whole_vim_body(controller) == seven_lines, "one u undoes the whole :m");
    expect(ran(controller, ":1,3t0<CR>") == "3 more lines" &&
               ran(controller, "u:1,3>><CR>") == "3 lines >ed 2 times" &&
               ran(controller, "u:pu x<CR>") == "E353: Nothing in register x" &&
               ran(controller, ":2,4m3<CR>") == "E134: Cannot move a range of lines into itself" &&
               ran(controller, ":m<CR>") == "E16: Invalid range" &&
               ran(controller, ":j 0<CR>") == "E939: Positive count required",
           "the :m :t :> :pu :j messages keep Vim's words");
    expect(whole_vim_body(controller) == seven_lines, "the refused commands change nothing");
    vim_normal(controller, "x:2,3m0<CR>:j<CR>:><CR>");
    expect(dot_record_is(controller.vim_state(), std::nullopt, "x"),
           ":m :j :> are not the change . repeats");
    Editing crlf;
    open_vim_document(crlf, "a1\r\nb2\r\na3");
    vim_normal(crlf.controller(), ":1m$<CR>:1t0<CR>");
    static_cast<void>(
        crlf.controller().apply_frame(app::SaveDocument{sample_path(), core::TextEncoding::utf8}));
    expect(crlf.files().written() == "b2\r\nb2\r\na3\r\na1",
           "the moved and copied lines keep CRLF");
    Editing clip;
    open_vim_document(clip, "one");
    static_cast<void>(clip.clipboard().write("two\n"));
    vim_normal(clip.controller(), ":pu +<CR>");
    expect(whole_vim_body(clip.controller()) == "one\ntwo",
           ":pu + reads the clipboard right before it puts (the scripted one)");
}

// `:g` の中の `:t` の報せ（Vim の global_exe の msgmore・#2193 のレビュー m6）と、
// `clipboard=unnamed` の `:pu`（`p` と同じく無名の写しを読む・m5）と、CRLF で最後に改行のある本文
// （ADR 0188 の eol・m8）。
void verify_moving_review_fixes()
{
    Editing editing;
    open_vim_document(editing, "b1\nb2\nx\nb3\nb4");
    auto &controller = editing.controller();
    expect(ran(controller, ":g/b/t.<CR>") == "4 more lines" &&
               ran(controller, "u:g/b/t0<CR>") == "4 more lines" &&
               ran(controller, "u:g/b/t$<CR>") == "4 more lines",
           ":g/{pat}/t reports the lines it added when more than 2");
    Editing few;
    open_vim_document(few, "b1\nb2\nx");
    expect(ran(few.controller(), ":g/b/t.<CR>").empty(), ":g/{pat}/t of 2 lines says nothing");
    Editing clip;
    open_vim_document(clip, "one");
    vim_normal(clip.controller(), ":set clipboard=unnamed<CR>");
    static_cast<void>(clip.clipboard().write("two\n"));
    vim_normal(clip.controller(), ":pu<CR>");
    static_cast<void>(clip.clipboard().write("three\n"));
    vim_normal(clip.controller(), "p");
    expect(whole_vim_body(clip.controller()) == "one\ntwo\nthree",
           ":pu under clipboard=unnamed reads the clipboard like p (the scripted one)");
    Editing crlf;
    open_vim_document(crlf, "a1\r\nb2\r\na3\r\n");
    vim_normal(crlf.controller(), ":1m$<CR>:1t0<CR>yy:$pu<CR>");
    static_cast<void>(
        crlf.controller().apply_frame(app::SaveDocument{sample_path(), core::TextEncoding::utf8}));
    expect(crlf.files().written() == "b2\r\nb2\r\na3\r\na1\r\nb2\r\n",
           "the moved, copied and put lines keep CRLF and the last newline");
}

[[nodiscard]] core::VimStep lines_step(const core::TextBuffer &text, core::ExLinesRequest request)
{
    const core::Selection selection = core::collapsed_at(core::Offset{0});
    const core::VimEditorView view{text, selection, std::nullopt};
    return core::vim_lines_edited(empty_vim_state(), view, request);
}

void verify_change_marks()
{
    const auto text = core::TextBuffer::from_utf8(std::string(seven_lines)).value();
    const auto removed = lines_step(
        text, core::ExLinesRequest{std::nullopt, ExLineVerb::delete_lines, std::nullopt, 2});
    expect(removed.change.has_value() && removed.change.value().kind == core::VimChange::changed,
           ":d marks a change (ADR 0181)");
    const auto yanked = lines_step(
        text, core::ExLinesRequest{std::nullopt, ExLineVerb::yank_lines, std::nullopt, 2});
    expect(!yanked.change.has_value() &&
               yanked.next.unnamed_register.value().text == "l1 a\n  l2 b\n",
           ":y writes the lines and marks no change");
    const auto empty = core::TextBuffer::empty();
    const auto nothing =
        lines_step(empty, core::ExLinesRequest{std::nullopt, ExLineVerb::delete_lines, std::nullopt,
                                               std::nullopt});
    expect(!nothing.change.has_value() && nothing.next.unnamed_register.value().text.empty(),
           ":d on an empty buffer deletes nothing and writes no register (Vim's ML_EMPTY)");
}
// `:g` の中の端と `:j` の undo の戻り先（Vim 9.1 の実測）: 最後の行だけの `:j` は鳴らすだけで最後の
// 行の頭へ、1 行目だけの `:m0` は動かずに 1 行目の最初の非空白へ、`:g/x/> 3` は覆った 3 行を
// 報せて最後の行の最初の非空白へ。`:2,3j` の u は 2 行目の、前のキャレットの桁を行の最後の文字へ
// 寄せた所。
void verify_global_moving_edges()
{
    Editing joined;
    open_vim_document(joined, "a\nb\nc");
    vim_normal(joined.controller(), "j:g/c/j<CR>");
    expect(whole_vim_body(joined.controller()) == "a\nb\nc" &&
               caret_at(joined.controller().frame(), 3, 1),
           ":g/c/j on the last line only joins nothing and rests on the last line");
    Editing still;
    open_vim_document(still, "  abc\n  x\nb");
    vim_normal(still.controller(), "G:g/abc/m0<CR>");
    expect(whole_vim_body(still.controller()) == "  abc\n  x\nb" &&
               caret_at(still.controller().frame(), 1, 3),
           ":g/abc/m0 of the first line only moves nothing and lands on its first non-blank");
    Editing shifted;
    open_vim_document(shifted, "x\na\nb\nc");
    expect(ran(shifted.controller(), ":g/x/> 3<CR>") == "3 lines >ed 1 time" &&
               whole_vim_body(shifted.controller()) == "\tx\n\ta\n\tb\nc" &&
               caret_at(shifted.controller().frame(), 3, 2),
           ":g/x/> 3 reports the three shifted lines");
    expect(ran(shifted.controller(), ":> 0<CR>") == "E939: Positive count required",
           ":> 0 is E939");
    Editing kept;
    open_vim_document(kept, "abcdef\nab\ncd");
    vim_normal(kept.controller(), "$:2,3j<CR>u");
    expect(whole_vim_body(kept.controller()) == "abcdef\nab\ncd" &&
               caret_at(kept.controller().frame(), 2, 2),
           "u after :2,3j keeps the column of the caret, pulled back to the line's last character");
}

// 文書の上限（view.document_limit）を超える `:t` `:pu` `:>` と `:g` の中の `:t` `:>` は、書く前に
// too_large で断って本文に触れない（#1341 と同じ断り方）。上限ちょうどは書く。
[[nodiscard]] core::VimStep limited(const core::TextBuffer &text, std::string_view command,
                                    std::size_t room, bool expand_tab = false)
{
    const core::Selection selection = core::collapsed_at(core::Offset{0});
    core::VimEditorView view{text, selection, std::nullopt};
    view.document_limit = text.size_bytes() + room;
    view.indent.expand_tab = expand_tab;
    const auto global = core::global_command(command);
    if (global.has_value() && global.value().has_value())
    {
        return core::vim_global(empty_vim_state(), view, global.value().value());
    }
    return core::vim_lines_edited(empty_vim_state(), view, lines_of(command));
}

[[nodiscard]] bool too_large(const core::VimStep &step)
{
    return std::holds_alternative<core::VimNoEffect>(step.effect) &&
           step.failure == std::optional{core::VimRepeatFailure::too_large};
}

void verify_document_limit()
{
    const auto text = core::TextBuffer::from_utf8("ab\ncd\nab").value();
    expect(too_large(limited(text, "t$", 2)) && !too_large(limited(text, "t$", 3)),
           ":t that would pass the document limit is refused, one that fits is written");
    expect(too_large(limited(text, "pu _", 0)) && !too_large(limited(text, "pu _", 1)),
           ":pu of even an empty line needs room for its newline");
    expect(too_large(limited(text, "g/a/t.", 2)) && too_large(limited(text, "g/a/t0", 5)) &&
               !too_large(limited(text, "g/a/t0", 6)),
           ":g/{pat}/t refuses before it grows past the limit");
    expect(too_large(limited(text, ">", 5)) && too_large(limited(text, "g/a/>", 5)),
           "a shift whose bound does not fit is refused before it is built");
    const auto tabbed = core::TextBuffer::from_utf8("\tx\ny").value();
    expect(too_large(limited(tabbed, ">", 10, true)) &&
               too_large(limited(tabbed, "g/x/>", 10, true)),
           "expandtab opening an indent tab into spaces is counted as the line is built");
    expect(!too_large(limited(tabbed, ">", 15, true)),
           "the same shift is written when the opened tab fits");
}
} // namespace

void verify_ex_lines_scope()
{
    verify_lines_command_text();
    verify_global_command_text();
    verify_global_command_failures();
    verify_global_through_evaluate();
    verify_line_notices();
    verify_global_confirm_refused();
    verify_line_records();
    verify_change_marks();
    verify_moving_command_text();
    verify_moving_notices();
    verify_moving_review_fixes();
    verify_global_moving_edges();
    verify_document_limit();
    verify_ex_line_places();
    verify_ex_sort();
    verify_ex_address_search();
}
} // namespace nenenib::tests
