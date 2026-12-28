// scope `--ex-lines` の続き（#2320・#2193 の段 3）。`:k` `:ma` `:go` `:ce` `:le` `:ri` の字面と、
// oracle の fixture にできない形（Vim の報せ・断る形・文書の上限）と、`:r {file}` を替え玉の port
// の 上で確かめる。`:r` は -es の oracle が Ex モードの位置（最後の行）にキャレットを置くので
// fixture に せず、窓の Vim 9.1 で測った答え（キャレットは入れた最初の行の最初の非空白・u
// の戻り先は `:t` と 同じ）をここに書く。ほかの本文とキャレットの正本は fixture（`ex-mark-`
// `ex-goto-` `ex-align-`）。
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExFailure.hpp"
#include "ExLineCommand.hpp"
#include "ExLineVerb.hpp"
#include "ExLinesRequest.hpp"
#include "ExReadRequest.hpp"
#include "ExResult.hpp"
#include "FileFailure.hpp"
#include "Offset.hpp"
#include "SaveDocument.hpp"
#include "Scopes.hpp"
#include "Selection.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "VimEditorView.hpp"
#include "VimNoEffect.hpp"
#include "VimRepeatFailure.hpp"
#include "VimStep.hpp"
#include "VimTestSupport.hpp"
#include <array>
#include <string>

#include <cstddef>
#include <expected>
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

[[nodiscard]] core::ExLinesRequest placed_of(std::string_view text)
{
    const auto parsed = core::lines_command(text);
    return parsed.has_value() && parsed.value().has_value()
               ? parsed.value().value()
               : core::ExLinesRequest{std::nullopt, ExLineVerb::yank_lines, '?', std::size_t{999}};
}

[[nodiscard]] bool placed_fails(std::string_view text, ExFailure failure)
{
    const auto parsed = core::lines_command(text);
    return parsed.has_value() && !parsed.value().has_value() && parsed.value().error() == failure;
}

[[nodiscard]] bool read_fails(std::string_view text, ExFailure failure)
{
    const auto parsed = core::read_command(text);
    return parsed.has_value() && !parsed.value().has_value() && parsed.value().error() == failure;
}

void verify_mark_text()
{
    expect(placed_of("ka").verb == ExLineVerb::mark_line &&
               placed_of("ka").mark == std::optional<char>{'a'} &&
               placed_of("k b").mark == std::optional<char>{'b'} &&
               placed_of("ma c").mark == std::optional<char>{'c'} &&
               placed_of("mark '").mark == std::optional<char>{'\''} &&
               placed_of("mar A \"x").mark == std::optional<char>{'A'},
           ":k needs no space, :ma :mar :mark read one name and a comment");
    expect(placed_fails("ma", ExFailure::argument_required) &&
               placed_fails("k", ExFailure::argument_required) &&
               placed_fails("ma \"x", ExFailure::argument_required),
           "no name is E471");
    expect(placed_fails("ma ab", ExFailure::trailing_characters) &&
               placed_fails("kab", ExFailure::trailing_characters),
           "two characters are E488");
    expect(placed_fails("ma ;", ExFailure::mark_name_invalid) &&
               placed_fails("k.", ExFailure::mark_name_invalid),
           "a character that is not a mark name is E191");
    expect(placed_fails("mark! a", ExFailure::no_bang_allowed), ":mark! is E477");
    expect(placed_of("m 3").verb == ExLineVerb::move_lines &&
               placed_of("ke").mark == std::optional<char>{'e'} &&
               !core::lines_command("keepmarks").has_value(),
           ":m stays :move, :ke marks e and only :kee... is another command (:keepmarks)");
}

void verify_goto_and_align_text()
{
    expect(placed_of("go").verb == ExLineVerb::goto_byte && !placed_of("go").count.has_value() &&
               placed_of("goto 5").count == std::optional<std::size_t>{5} &&
               placed_of("got 3 \"c").count == std::optional<std::size_t>{3},
           ":go reads its count");
    expect(placed_fails("go 3x", ExFailure::trailing_characters) &&
               placed_fails("go!", ExFailure::no_bang_allowed),
           ":go 3x is E488 and :go! is E477");
    expect(placed_of("ce").verb == ExLineVerb::center_lines && placed_of("ce").columns == 80 &&
               placed_of("center 20").columns == 20 && placed_of("ce -3").columns == 80 &&
               placed_of("ce 10x").columns == 10 && placed_of("ri 0").columns == 80 &&
               placed_of("ri").verb == ExLineVerb::right_lines,
           ":ce :ri read the width like atoi, with 80 for none and for zero or less");
    expect(placed_of("le").verb == ExLineVerb::left_lines && placed_of("le").columns == 0 &&
               placed_of("left 4").columns == 4 && placed_of("le -2").columns == 0,
           ":le reads the indent, a negative one is 0");
    expect(placed_fails("ce! 3", ExFailure::no_bang_allowed) &&
               placed_fails("le! 3", ExFailure::no_bang_allowed),
           ":ce! and :le! are E477");
}

void verify_read_text()
{
    const auto parsed = core::read_command("r other.txt");
    expect(parsed.has_value() && parsed.value().has_value() &&
               parsed.value().value().path.text() == "other.txt",
           ":r {file} reads the file name");
    expect(core::read_command("read a").has_value() && core::read_command("re a").has_value() &&
               !core::read_command("ret").has_value() && !core::read_command("red").has_value(),
           ":r :re :read are read, :ret :red are not");
    expect(read_fails("r", ExFailure::unsupported_argument) &&
               read_fails("r !ls", ExFailure::unsupported_argument) &&
               read_fails("r!ls", ExFailure::unsupported_argument),
           ":r without a name and :r !{cmd} are refused");
    const auto zero =
        core::evaluate_ex("0r other.txt", core::default_editor_settings(), core::Appearance::dark);
    const auto read = zero.has_value() ? zero.value().read : std::nullopt;
    expect(read.has_value() && read.value().range.has_value(),
           ":0r keeps its range for the engine");
    const auto global = core::global_command("g/a/k a");
    const auto refused = core::global_command("g/a/go 3");
    expect(global.has_value() && global.value().has_value() && refused.has_value() &&
               !refused.value().has_value(),
           ":g runs :k but not :go");
}

[[nodiscard]] std::string notice_of(app::EditorController &controller, std::string_view keys)
{
    vim_normal(controller, keys);
    const auto &message = controller.frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

void verify_place_notices()
{
    Editing editing;
    open_vim_document(editing, "a\n  bb\nccc");
    auto &controller = editing.controller();
    expect(notice_of(controller, ":ma<CR>") == "E471: Argument required" &&
               notice_of(controller, ":ma ;<CR>") ==
                   "E191: Argument must be a letter or forward/backward quote" &&
               notice_of(controller, ":9ma a<CR>") == "E16: Invalid range" &&
               notice_of(controller, ":go 0<CR>") == "E939: Positive count required" &&
               notice_of(controller, ":3,1go<CR>") == "E493: Backwards range given",
           "the failures keep Vim's words");
    expect(whole_vim_body(controller) == "a\n  bb\nccc", "nothing changed");
}

// 上限（view.document_limit）を超える `:le` `:ce` は書く前に too_large で断る（範囲は無いので
// キャレットの 1 行目・expandtab で字下げは空白・`le 9` は 9 バイト増える）。
[[nodiscard]] bool too_large_at(std::string_view command, std::size_t room)
{
    const auto text = core::TextBuffer::from_utf8("ab\n  cd").value();
    core::VimEditorView view{text, core::collapsed_at(core::Offset{0}), std::nullopt};
    view.document_limit = text.size_bytes() + room;
    view.indent.expand_tab = true;
    const core::VimStep step = core::vim_lines_edited(empty_vim_state(), view, placed_of(command));
    return std::holds_alternative<core::VimNoEffect>(step.effect) &&
           step.failure == std::optional{core::VimRepeatFailure::too_large};
}

void verify_align_limit()
{
    expect(too_large_at("le 9", 8) && !too_large_at("le 9", 9),
           ":le that would pass the document limit is refused, one that fits is written");
    expect(too_large_at("ce 1000000000000", 1000),
           "a huge width is refused by the limit, not built");
}

void verify_read_lines()
{
    Editing editing;
    open_vim_document(editing, "a\n  bb\nccc\nd");
    editing.files().hold_at("other.txt", Bytes{std::string{"r1\r\n  r2\r\nr3\r\n"}});
    auto &controller = editing.controller();
    expect(notice_of(controller, "jl:r other.txt<CR>").empty() &&
               whole_vim_body(controller) == "a\n  bb\nr1\n  r2\nr3\nccc\nd" &&
               caret_at(controller.frame(), 3, 1),
           ":r puts the lines of the file below the line, the caret on the first one");
    vim_normal(controller, "u");
    expect(whole_vim_body(controller) == "a\n  bb\nccc\nd" && caret_at(controller.frame(), 2, 2),
           "one u takes it back to the caret before");
    vim_normal(controller, "jj:0r other.txt<CR>");
    expect(whole_vim_body(controller) == "r1\n  r2\nr3\na\n  bb\nccc\nd" &&
               caret_at(controller.frame(), 1, 1),
           ":0r puts the lines above the first line");
    vim_normal(controller, "u");
    expect(caret_at(controller.frame(), 1, 1),
           "u after :0r from another line lands on the first line (Vim's u_undoredo)");
    vim_normal(controller, "G:2r other.txt<CR>");
    expect(caret_at(controller.frame(), 3, 1), "the caret goes to the first read line");
    vim_normal(controller, "u");
    expect(caret_at(controller.frame(), 3, 1),
           "u from below the block lands on the line under it (Vim's u_undoredo)");
}

void verify_read_forms()
{
    Editing crlf;
    open_vim_document(crlf, "a\r\nb");
    crlf.files().hold_at("lf.txt", Bytes{std::string{"x\ny"}});
    vim_normal(crlf.controller(), ":r lf.txt<CR>");
    static_cast<void>(
        crlf.controller().apply_frame(app::SaveDocument{sample_path(), core::TextEncoding::utf8}));
    expect(crlf.files().written() == "a\r\nx\r\ny\r\nb",
           "the read lines take the line breaks of the document they go into");
    Editing empty;
    open_vim_document(empty, "a\nb");
    empty.files().hold_at("empty.txt", Bytes{std::string{}});
    empty.files().hold_at("blank.txt", Bytes{std::string{"\n"}});
    vim_normal(empty.controller(), ":r empty.txt<CR>");
    expect(whole_vim_body(empty.controller()) == "a\nb", "an empty file adds no line");
    vim_normal(empty.controller(), "gg:r blank.txt<CR>");
    expect(whole_vim_body(empty.controller()) == "a\n\nb", "a file of one newline adds one line");
}

// `:r` の読み先の形（#2320 のレビュー）: Shift_JIS・改行の違う文書とファイル・フォルダ・日本語と
// 空白の名前。実ファイルの名前と読みは adapters の
// NibAdapterTests（verify_resolved_japanese_name）。
void verify_read_sources()
{
    Editing japanese;
    open_vim_document(japanese, "a\nb");
    japanese.files().hold_at("sjis.txt", Bytes{std::string("\x93\xFA\x96\x7B\r\n")});
    japanese.code_pages().decode_to(std::string("\u65e5\u672c\r\n"));
    vim_normal(japanese.controller(), ":r sjis.txt<CR>");
    expect(whole_vim_body(japanese.controller()) == "a\n\u65e5\u672c\nb",
           "a Shift_JIS file is read through the code page, the line break of the file dropped");
    Editing lf;
    open_vim_document(lf, "a\nb");
    lf.files().hold_at("crlf.txt", Bytes{std::string{"x\r\ny\r\n"}});
    vim_normal(lf.controller(), ":r crlf.txt<CR>");
    static_cast<void>(
        lf.controller().apply_frame(app::SaveDocument{sample_path(), core::TextEncoding::utf8}));
    expect(lf.files().written() == "a\nx\ny\nb",
           "a CRLF file read into an LF document keeps the document's LF");
    Editing folder;
    open_vim_document(folder, "a\nb");
    folder.files().hold_at("some-folder", Bytes{std::unexpected(app::FileFailure::unreadable)});
    expect(!notice_of(folder.controller(), ":2;+1r some-folder<CR>").empty() &&
               caret_at(folder.controller().frame(), 2U, 1U),
           ":2;+1r of an unreadable name leaves the caret on the line of the ; (#2343)");
    expect(!notice_of(folder.controller(), ":r some-folder<CR>").empty() &&
               whole_vim_body(folder.controller()) == "a\nb",
           "a folder is refused with one notice and the text stays");
    Editing named;
    open_vim_document(named, "a\nb");
    named.files().hold_at("\u8aad\u307f\u8fbc\u307f \u898b\u672c.txt", Bytes{std::string{"x\ny"}});
    expect(notice_of(named.controller(), ":r \u8aad\u307f\u8fbc\u307f\\ \u898b\u672c.txt<CR>")
                   .empty() &&
               whole_vim_body(named.controller()) == "a\nx\ny\nb",
           "a name with Japanese and an escaped space is read");
}

// `:r` の後の u と、空のファイルのキャレット（窓の Vim 9.1 で測った答え）。
void verify_read_undo_and_empty()
{
    const std::string text = "a\n  bb\nccc\nd";
    for (const char *keys :
         {"gg:$r other.txt<CR>u", "jj:$r other.txt<CR>u", "gg:2,3r other.txt<CR>u",
          "G:2,3r other.txt<CR>u", "jjj:2,3r other.txt<CR>u"})
    {
        Editing editing;
        open_vim_document(editing, text);
        editing.files().hold_at("other.txt", Bytes{std::string{"r1\r\n  r2\r\nr3\r\n"}});
        vim_normal(editing.controller(), keys);
        expect(whole_vim_body(editing.controller()) == text &&
                   caret_at(editing.controller().frame(), 4, 1),
               (std::string("u after ") + keys + " lands on the line under the block").c_str());
    }
    const std::string indented = "a\n  bb\nccc\n  d";
    const std::array<std::array<std::string_view, 3>, 4> moves{
        {{"j", ":r empty.txt<CR>", "3,1"},
         {"G", ":r empty.txt<CR>", "4,3"},
         {"gg", ":0r empty.txt<CR>", "1,1"},
         {"gg", ":1r empty.txt<CR>", "2,3"}}};
    for (const auto &move : moves)
    {
        Editing editing;
        open_vim_document(editing, indented);
        editing.files().hold_at("empty.txt", Bytes{std::string{}});
        vim_normal(editing.controller(), std::string(move.at(0)) + std::string(move.at(1)));
        const auto &caret = editing.controller().frame().caret.position;
        expect(whole_vim_body(editing.controller()) == indented &&
                   std::to_string(caret.line.value) + "," + std::to_string(caret.column.value) ==
                       move.at(2),
               (std::string("an empty file moves the caret like Vim: ") + std::string(move.at(1)))
                   .c_str());
    }
}

// マークの番地は `:go` で E16（ADR 0168 の ADDR_OTHER）。`:ke` の字面は verify_goto_and_align_text
// の隣。
void verify_goto_marks()
{
    Editing editing;
    open_vim_document(editing, "a\n  bb\n\tccc\nd");
    auto &controller = editing.controller();
    expect(notice_of(controller, "jmagg:'ago<CR>") == "E16: Invalid range" &&
               caret_at(controller.frame(), 1, 1),
           ":'ago is E16 and the caret stays");
    expect(notice_of(controller, "jVj<Esc>gg:'>go<CR>") == "E16: Invalid range" &&
               caret_at(controller.frame(), 1, 1),
           ":'>go is E16 and the caret stays");
}

void verify_read_failures()
{
    Editing editing;
    open_vim_document(editing, "a\nb");
    editing.files().hold_at("gone.txt", Bytes{std::unexpected(app::FileFailure::not_found)});
    auto &controller = editing.controller();
    const std::string gone = notice_of(controller, ":r gone.txt<CR>");
    expect(gone.find("gone.txt") != std::string::npos && whole_vim_body(controller) == "a\nb",
           "a file that cannot be read is one notice like opening from the list");
    editing.files().hold_at("big.txt", Bytes{std::string(64, 'x')});
    editing.reads().defer_above(32);
    const std::string big = notice_of(controller, ":r big.txt<CR>");
    expect(!big.empty() && big != gone && whole_vim_body(controller) == "a\nb",
           "a file the port reads in the background is refused like :e! (not yet read)");
    expect(!notice_of(controller, ":r<CR>").empty() && whole_vim_body(controller) == "a\nb",
           ":r without a name is refused with a message");
}
} // namespace

namespace
{
void verify_goto_bytes()
{
    // 「a\n  bb\nあいう\nd」の n 番目のバイト（Vim の goto）。文字の頭のバイトはその文字、途中は
    // 頭、改行の上は行の最後の文字（桁は文字の数・1 始まり）。
    constexpr std::array<std::array<std::size_t, 2>, 20> expected{
        {{1, 1}, {1, 1}, {2, 1}, {2, 2}, {2, 3}, {2, 4}, {2, 4}, {3, 1}, {3, 1}, {3, 1},
         {3, 2}, {3, 2}, {3, 2}, {3, 3}, {3, 3}, {3, 3}, {3, 3}, {4, 1}, {4, 1}, {4, 1}}};
    bool all = true;
    for (std::size_t n = 1; n <= expected.size(); ++n)
    {
        Editing editing;
        open_vim_document(editing, "a\n  bb\n\u3042\u3044\u3046\nd");
        vim_normal(editing.controller(), ":go " + std::to_string(n) + "<CR>");
        all = all && caret_at(editing.controller().frame(), expected.at(n - 1).at(0),
                              expected.at(n - 1).at(1));
    }
    expect(
        all,
        ":go n lands on the n-th byte (a character's head, a line's last character on a newline)");
}

} // namespace

void verify_ex_line_places()
{
    verify_goto_bytes();
    verify_mark_text();
    verify_goto_and_align_text();
    verify_read_text();
    verify_place_notices();
    verify_align_limit();
    verify_read_lines();
    verify_read_forms();
    verify_read_sources();
    verify_read_undo_and_empty();
    verify_goto_marks();
    verify_read_failures();
}
} // namespace nenenib::tests
