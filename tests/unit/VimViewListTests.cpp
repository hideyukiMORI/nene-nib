// scope `--vim-marks` の契約のうち、状態を見るだけの Vim の命令（#2193 の段 2・ADR 0197 の
// 2026-12-16 の追補）。`:reg` `:ju` `:changes` `:f` `Ctrl-G` `:as` `ga` の出力は画面の文字で oracle
// の fixture が測れないので、Vim 9.1 を oracle と同じ起動（-u NONE -es・'columns' 80・`:redir`）で
// 測った字面（D:/NeNeNib/temp/2193-stage2/results.txt・道具
// D:/NeNeNib/scripts/20261216/2193-stage2/measure.py）をここに写す。`:reg` は oracle でも必ず名前を
// 並べて測った（引数なしは実機のクリップボードを読む）。`"+` `"*` の試験は替え玉 ScriptedClipboard
// だけ。`Ctrl-G` `ga` が本文・キャレット・undo の単位を動かさないことは oracle の fixture
// （`view-`）が縛る。
#include "ActivateCommandChoice.hpp"
#include "Appearance.hpp"
#include "CancelCommand.hpp"
#include "CommandChoice.hpp"
#include "CommandPaletteView.hpp"
#include "CommandText.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExFailure.hpp"
#include "ExResult.hpp"
#include "ExViewRequest.hpp"
#include "ExViewVerb.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OpenCommandPalette.hpp"
#include "PaletteMarks.hpp"
#include "PaletteOrigin.hpp"
#include "PaletteQuery.hpp"
#include "PaletteScope.hpp"
#include "Scopes.hpp"
#include "ScriptedClipboard.hpp"
#include "SelectEditMode.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "VimBlockWidth.hpp"
#include "VimJumpList.hpp"
#include "VimMarkPosition.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"
#include "VimTestSupport.hpp"
#include "VimViewLines.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;
using core::VimRegister;
using core::VimRegisterKind;
using Lines = std::vector<std::string>;

[[nodiscard]] std::optional<core::ExViewRequest> view_of(std::string_view text)
{
    const auto result =
        core::evaluate_ex(text, core::default_editor_settings(), core::Appearance::dark);
    return result.has_value() ? result.value().view : std::nullopt;
}

[[nodiscard]] std::optional<core::ExFailure> failure_of(std::string_view text)
{
    const auto result =
        core::evaluate_ex(text, core::default_editor_settings(), core::Appearance::dark);
    if (result.has_value())
    {
        return std::nullopt;
    }
    const auto *failure = std::get_if<core::ExFailure>(&result.error());
    return failure == nullptr ? std::nullopt : std::optional{*failure};
}

[[nodiscard]] std::string message_of(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string{};
}

[[nodiscard]] Lines labels_of(const app::EditorFrame &frame)
{
    Lines labels;
    if (!frame.command_palette.has_value())
    {
        return labels;
    }
    for (const core::CommandChoice &row : frame.command_palette.value().rows)
    {
        labels.emplace_back(row.label.text());
    }
    return labels;
}

[[nodiscard]] std::size_t total_of(const app::EditorFrame &frame)
{
    return frame.command_palette.has_value() ? frame.command_palette.value().total : 0;
}

[[nodiscard]] std::string subject_of(const app::EditorFrame &frame)
{
    if (!frame.command_palette.has_value() || !frame.command_palette.value().subject.has_value())
    {
        return {};
    }
    return std::string(frame.command_palette.value().subject.value().text());
}

[[nodiscard]] core::VimState stored(core::VimState state, char name, VimRegister value)
{
    return core::vim_register_stored(state, name, value);
}

// ---------------------------------------------------------------- Ex の字面

void verify_view_words()
{
    const auto registers = view_of("registers \"0-a1b");
    const auto display = view_of("di ab");
    expect(registers.has_value() && registers.value().verb == core::ExViewVerb::registers &&
               registers.value().names == "\"0-a1b" && display.has_value() &&
               display.value().verb == core::ExViewVerb::registers &&
               display.value().names == "ab" && view_of("reg").has_value() &&
               !view_of("re").has_value(),
           ":reg and :di take the names as a set of letters; :reg is the shortest name");
    expect(view_of("ju").value_or(core::ExViewRequest{core::ExViewVerb::file, {}}).verb ==
                   core::ExViewVerb::jumps &&
               view_of("changes").value_or(core::ExViewRequest{core::ExViewVerb::file, {}}).verb ==
                   core::ExViewVerb::changes &&
               failure_of("chang") == core::ExFailure::unknown_command &&
               view_of("mes").value_or(core::ExViewRequest{core::ExViewVerb::file, {}}).verb ==
                   core::ExViewVerb::messages &&
               view_of("messages clear")
                       .value_or(core::ExViewRequest{core::ExViewVerb::file, {}})
                       .verb == core::ExViewVerb::clear_messages,
           ":ju :changes :mes and :mes clear are read with Vim's shortest names");
    expect(view_of("f").value_or(core::ExViewRequest{core::ExViewVerb::jumps, {}}).verb ==
                   core::ExViewVerb::file &&
               view_of("fi").has_value() &&
               view_of("as").value_or(core::ExViewRequest{core::ExViewVerb::file, {}}).verb ==
                   core::ExViewVerb::ascii &&
               view_of("pw").value_or(core::ExViewRequest{core::ExViewVerb::file, {}}).verb ==
                   core::ExViewVerb::working_folder,
           ":f :as :pw are the one-line commands");
    expect(failure_of("f other.txt") == core::ExFailure::trailing_characters &&
               failure_of("mes x") == core::ExFailure::trailing_characters &&
               failure_of("ju 1") == core::ExFailure::trailing_characters &&
               failure_of("reg!") == core::ExFailure::no_bang_allowed &&
               failure_of("2reg a") == core::ExFailure::no_range_allowed &&
               failure_of("%ju") == core::ExFailure::no_range_allowed,
           ":f {name} (rename) is not made; ! and ranges are refused");
    const auto files =
        core::evaluate_ex("files", core::default_editor_settings(), core::Appearance::dark);
    expect(files.has_value() && files.value().palette.has_value() &&
               !files.value().view.has_value(),
           ":files is still the tab list, not :file");
    expect(core::palette_query_of("\"a").scope == core::PaletteScope::registers &&
               core::palette_query_of("<").scope == core::PaletteScope::jumps &&
               core::palette_query_of(">").scope == core::PaletteScope::changes &&
               core::palette_query_of("|").scope == core::PaletteScope::messages &&
               core::palette_input_for(core::PaletteQuery{core::PaletteScope::registers, ""}) ==
                   "\"",
           "the lists are Ctrl+P sources with marks no file name can start with");
}

// ---------------------------------------------------------------- `:reg` の行（Vim の実測）

void verify_register_lines()
{
    core::VimState state = empty_vim_state();
    state = stored(state, 'b',
                   VimRegister{"one\ttwo\rthree\x01"
                               "end",
                               VimRegisterKind::characters});
    state = stored(state, 'c', VimRegister{"l1\nl2\n", VimRegisterKind::lines});
    state = stored(state, 'd', VimRegister{"c1\nc2", VimRegisterKind::characters});
    state =
        stored(state, 'e', VimRegister{"b1\nb22", VimRegisterKind::block, core::VimBlockWidth{3}});
    expect(core::vim_register_lines(state, "bcde", false, {}) ==
               Lines{"  c  \"b   one^Itwo^Mthree^Aend", "  l  \"c   l1^Jl2^J", "  c  \"d   c1^Jc2",
                     "  b  \"e   b1^Jb22"},
           "control characters are ^I ^M ^A, lines join with ^J and linewise ends with ^J "
           "(reg-control)");
    std::string tens;
    std::string wide;
    for (std::size_t at = 0; at < 50; ++at)
    {
        tens += at < 20 ? "abcdefghij" : "";
        wide += "\xE6\x97\xA5\xE6\x9C\xAC";
    }
    state = stored(state, 'f', VimRegister{tens, VimRegisterKind::characters});
    state = stored(state, 'g', VimRegister{wide, VimRegisterKind::characters});
    state = stored(state, 'h', VimRegister{"a\nb\nc\nd\n", VimRegisterKind::lines});
    std::string japanese;
    for (std::size_t at = 0; at < 17; ++at)
    {
        japanese += "\xE6\x97\xA5\xE6\x9C\xAC";
    }
    expect(
        core::vim_register_lines(state, "fgh", false, {}) ==
            Lines{
                "  c  \"f   abcdefghijabcdefghijabcdefghijabcdefghijabcdefghijabcdefghijabcdefghi",
                "  c  \"g   " + japanese, "  l  \"h   a^Jb^Jc^Jd^J"},
        "the content is cut to 69 cells of the 80 columns (reg-long)");
    expect(core::vim_register_lines(state, "A", false, {}).empty() &&
               core::vim_register_lines(state, "zq", false, {}).empty(),
           "an uppercase name does not match and empty registers are not listed (reg-empty)");
    core::VimState listed = empty_vim_state();
    listed.unnamed_register = core::VimRegisterSnapshot::from(
        VimRegister{"al\nga", VimRegisterKind::block, core::VimBlockWidth{2}});
    listed =
        stored(listed, '0', VimRegister{"al\nga", VimRegisterKind::block, core::VimBlockWidth{2}});
    listed = stored(listed, 'a', VimRegister{"third ", VimRegisterKind::characters});
    listed = stored(listed, '-', VimRegister{"line", VimRegisterKind::characters});
    expect(core::vim_register_lines(listed, "\"0-a1b", false, {}) ==
                   Lines{"  b  \"\"   al^Jga", "  b  \"0   al^Jga", "  c  \"a   third ",
                         "  c  \"-   line"} &&
               core::vim_register_lines(listed, "\"", false, {}) == Lines{"  b  \"\"   al^Jga"},
           "the order is \" then 0-9 then a-z then - whatever the order of the names (reg-basic)");
}

// ---------------------------------------------------------------- `:ju` `:changes`（実測）

[[nodiscard]] std::string numbered_lines(std::string_view lead)
{
    std::string text;
    for (std::size_t line = 1; line <= 12; ++line)
    {
        text += std::string(lead) + "line " + std::to_string(line) + (line < 12 ? "\n" : "");
    }
    return text;
}

void verify_jump_lines()
{
    Editing editing(vim_fixture_reading());
    open_vim_document(editing, numbered_lines("  "));
    auto &controller = editing.controller();
    vim_replay(controller, "Ggg5G3l9G");
    const auto jumps = run_ex(controller, "ju");
    expect(labels_of(jumps) == Lines{"   3    12    2 line 12", "   2     1    2 line 1",
                                     "   1     5    5 line 5", ">"} &&
               subject_of(jumps) == " jump line  col file/text",
           ":ju lists the cleaned jump list with > after the newest (jumps)");
    applied(controller, app::CancelCommand{});
    Editing back(vim_fixture_reading());
    open_vim_document(back, numbered_lines("  "));
    vim_replay(back.controller(), "Ggg5G9G<C-o><C-o>");
    expect(labels_of(run_ex(back.controller(), "jumps")) ==
               Lines{"   1    12    2 line 12", ">  0     1    2 line 1", "   1     5    2 line 5",
                     "   2     9    2 line 9"},
           "after Ctrl-O the > marks the current entry (jumps-back)");
    Editing twice(vim_fixture_reading());
    open_vim_document(twice, numbered_lines(""));
    vim_replay(twice.controller(), "GggGgg");
    expect(labels_of(run_ex(twice.controller(), "ju")) ==
               Lines{"   2     1    0 line 1", "   1    12    0 line 12", ">"},
           "the same line is listed once, the later one (jumps-dup)");
}

void verify_change_lines()
{
    Editing editing(vim_fixture_reading());
    open_vim_document(editing, numbered_lines("\t"));
    auto &controller = editing.controller();
    vim_replay(controller, "3Gx7G$x11GAz<Esc>");
    const auto changes = run_ex(controller, "changes");
    expect(labels_of(changes) == Lines{"    3     3    1 ine 3", "    2     7    6 line ",
                                       "    1    11    8 line 11z", ">"} &&
               subject_of(changes) == "change line  col text",
           ":changes lists the change list with the text after the indent (changes)");
    applied(controller, app::CancelCommand{});
    vim_replay(controller, "g;g;");
    expect(labels_of(run_ex(controller, "changes")) == Lines{"    1     3    1 ine 3",
                                                             ">   0     7    6 line ",
                                                             "    1    11    8 line 11z"},
           "after g;g; the > marks the current change (changes-back)");
    Editing empty(vim_fixture_reading());
    open_vim_document(empty, "a");
    expect(labels_of(run_ex(empty.controller(), "changes")) == Lines{">"},
           "no change is only > (changes-empty)");
}

// ---------------------------------------------------------------- `:f` `:as`（実測）

void verify_file_information()
{
    const auto three = buffer_of("one\ntwo\nthree");
    expect(core::vim_file_information("D:\\t\\input.txt", false, three, three.line_start({2})) ==
                   "\"D:\\t\\input.txt\" line 2 of 3 --66%-- col 1" &&
               core::vim_file_information("D:\\t\\input.txt", true, three, three.line_start({3})) ==
                   "\"D:\\t\\input.txt\" [Modified] line 3 of 3 --100%-- col 1",
           ":f shows the name, [Modified], the line and the percent (file-clean file-modified)");
    const auto tab = buffer_of("\tabc\nx");
    const auto wide = buffer_of("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\nx");
    expect(core::vim_file_information("a", false, tab, core::Offset{3}) ==
                   "\"a\" line 1 of 2 --50%-- col 4-11" &&
               core::vim_file_information("a", false, wide, core::Offset{6}) ==
                   "\"a\" line 1 of 2 --50%-- col 7-5",
           "the column is byte-virtual when they differ (file-tab-col file-wide-col)");
    expect(core::vim_file_information(std::nullopt, false, buffer_of(""), core::Offset{0}) ==
                   "\"[No Name]\" --No lines in buffer--" &&
               core::vim_file_information(std::nullopt, true, buffer_of("a\nb"), core::Offset{0}) ==
                   "\"[No Name]\" [Modified] line 1 of 2 --50%-- col 1",
           "an untitled document is [No Name] (file-empty-noname file-noname-text)");
}

void verify_ascii_information()
{
    const auto at_start = [](std::string_view text)
    { return core::vim_ascii_information(buffer_of(text), core::Offset{0}); };
    expect(at_start("abc") == "<a>  97,  Hex 61,  Octal 141" &&
               at_start("\xE6\x97\xA5x") == "<\xE6\x97\xA5> 26085, Hex 65e5, Octal 62745" &&
               at_start("\xF0\x9F\x98\x80x") ==
                   "<\xF0\x9F\x98\x80> 128512, Hex 0001f600, Octal 373000" &&
               at_start("e\xCC\x81x") ==
                   "<e>  101,  Hex 65,  Octal 145 < \xCC\x81> 769, Hex 0301, Octal 1401" &&
               at_start("\xE2\x80\x8D") == "<<200d>> 8205, Hex 200d, Octal 20015" &&
               at_start("") == "NUL",
           ":as matches Vim for characters without a digraph (ascii-a -nihon -emoji -combining "
           "-zwj -empty-line)");
    // Vim は二重字のある字に `Oct …, Digr …` を出す（ascii-space `Digr SP` など）。Nib は二重字を
    // 持たないので Octal の形。DEL は Unix の Vim と同じ `^?`（Windows の Vim は DEL を表示できる
    // 字として生のまま出す・CLAUDE.md の isprint）。
    expect(at_start("\tx") == "<^I>  9,  Hex 09,  Octal 011" &&
               at_start("\x7Fx") == "<^?>  127,  Hex 7f,  Octal 177" &&
               at_start("\xC3\xA9x") == "<\xC3\xA9> 233, Hex 00e9, Octal 351",
           "characters with a digraph in Vim are shown without Digr");
    expect(core::vim_ascii_information(buffer_of("ab"), core::Offset{2}) == "NUL" &&
               core::vim_ascii_information(buffer_of("ab"), core::Offset{1}) ==
                   "<b>  98,  Hex 62,  Octal 142",
           "the end of a line is NUL (ascii-eol)");
}

// ---------------------------------------------------------------- controller の道

void verify_register_list_in_palette()
{
    Editing editing(vim_fixture_reading());
    open_vim_document(editing, "alpha beta");
    auto &controller = editing.controller();
    editing.clipboard().hold(Content{std::string("os\r\n")});
    vim_replay(controller, "\"ayw");
    const std::size_t before = editing.clipboard().reads();
    const auto named = run_ex(controller, "reg a");
    expect(labels_of(named) == Lines{"  c  \"a   alpha "} &&
               subject_of(named) == "Type Name Content" && editing.clipboard().reads() == before,
           ":reg a lists a with Vim's title and does not read the clipboard");
    const auto landed = controller.apply_frame(app::ActivateCommandChoice{0});
    expect(!landed.command_palette.has_value() && caret_at(landed, 1, 1) &&
               vim_body(landed) == "alpha beta",
           "choosing a row closes the list and changes nothing");
    const auto all = run_ex(controller, "reg");
    expect(editing.clipboard().reads() == before + 1 &&
               labels_of(all) == Lines{"  c  \"\"   alpha ", "  c  \"a   alpha ", "  l  \"*   os^J",
                                       "  l  \"+   os^J", "  c  \":   reg",
                                       "  c  \"%   C:\\work\\note.txt"},
           ":reg reads the clipboard once and lists * and + (ScriptedClipboard only)");
    applied(controller, app::CancelCommand{});
    applied(controller, app::OpenCommandPalette{});
    const auto typed = controller.apply_frame(app::CommandText{"\""});
    expect(editing.clipboard().reads() == before + 1 && labels_of(typed).size() == 4,
           "typing \" in Ctrl+P lists the registers without reading the clipboard");
}

void verify_one_line_notices()
{
    Editing editing(vim_fixture_reading());
    open_vim_document(editing, "one\ntwo\nthree");
    auto &controller = editing.controller();
    vim_replay(controller, "j");
    const std::size_t undo = controller.history().position();
    vim_replay(controller, "<C-g>");
    expect(message_of(controller.frame()) == "\"C:\\work\\note.txt\" line 2 of 3 --66%-- col 1" &&
               caret_at(controller.frame(), 2, 1) && controller.history().position() == undo,
           "Ctrl-G shows the file line and moves nothing");
    vim_replay(controller, "ga");
    expect(message_of(controller.frame()) == "<t>  116,  Hex 74,  Octal 164" &&
               caret_at(controller.frame(), 2, 1),
           "ga shows the character under the caret");
    expect(message_of(run_ex(controller, "as")) == "<t>  116,  Hex 74,  Octal 164" &&
               message_of(run_ex(controller, "f")) ==
                   "\"C:\\work\\note.txt\" line 2 of 3 --66%-- col 1",
           ":as and :f are the same lines as ga and Ctrl-G");
    expect(message_of(run_ex(controller, "pwd")) == "C:\\work",
           ":pwd shows the folder of the document when no root is set");
    Editing untitled(vim_fixture_reading());
    applied(untitled.controller(), app::SelectEditMode{core::EditMode::vim});
    expect(message_of(run_ex(untitled.controller(), "pwd")) ==
                   std::string(core::ui_text(core::UiMessage::notice_no_working_folder,
                                             untitled.controller().display_language())) &&
               message_of(run_ex(untitled.controller(), "f")) ==
                   "\"[No Name]\" --No lines in buffer--",
           ":pwd without a folder says so and :f of an empty untitled document is [No Name]");
}

void verify_message_history()
{
    Editing editing(vim_fixture_reading());
    open_vim_document(editing, "abc");
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "as"));
    static_cast<void>(run_ex(controller, "nosuchcommand"));
    const std::string refused = message_of(controller.frame());
    static_cast<void>(run_ex(controller, "as"));
    const auto listed = run_ex(controller, "mes");
    expect(labels_of(listed) ==
               Lines{"<a>  97,  Hex 61,  Octal 141", refused, "<a>  97,  Hex 61,  Octal 141"},
           ":mes lists the shown notices oldest first, the same notice each time it was shown");
    applied(controller, app::CancelCommand{});
    for (std::size_t at = 0; at < 205; ++at)
    {
        static_cast<void>(run_ex(controller, "f"));
    }
    expect(total_of(run_ex(controller, "mes")) == 200, "the history keeps Vim's 200 messages");
    applied(controller, app::CancelCommand{});
    static_cast<void>(run_ex(controller, "mes clear"));
    expect(total_of(run_ex(controller, "mes")) == 0, ":mes clear empties the history");
}
// `<C-g>` が鍵の名前になったので、defaults.vim の定番 `inoremap <C-u> <C-g>u<C-u>` の右辺が流れる。
// INSERT の `Ctrl-g u` は undo の区切りで、本文に BEL を入れない（#2313 のレビュー 1）。
void verify_insert_ctrl_g_map()
{
    for (const auto &[key, typed, left] :
         {std::tuple<std::string_view, std::string_view, std::string_view>{"<C-u>", "Afoo bar<C-u>",
                                                                           "x"},
          std::tuple<std::string_view, std::string_view, std::string_view>{
              "<C-w>", "A one two<C-w>", "x one "}})
    {
        Editing editing(vim_fixture_reading());
        open_vim_document(editing, "x");
        auto &controller = editing.controller();
        static_cast<void>(
            run_ex(controller, "inoremap " + std::string(key) + " <C-g>u" + std::string(key)));
        vim_replay(controller, typed);
        const std::string erased = whole_vim_body(controller);
        vim_replay(controller, "<Esc>u");
        const std::string undone = whole_vim_body(controller);
        expect(erased == left && !undone.contains('\x07') &&
                   undone == std::string("x") + std::string(typed.substr(1, typed.size() - 6)),
               "inoremap {key} <C-g>u{key} makes the erase its own undo step and types no BEL");
    }
}
} // namespace

void verify_vim_view_list_contracts()
{
    verify_view_words();
    verify_register_lines();
    verify_jump_lines();
    verify_change_lines();
    verify_file_information();
    verify_ascii_information();
    verify_register_list_in_palette();
    verify_one_line_notices();
    verify_message_history();
    verify_insert_ctrl_g_map();
}
} // namespace nenenib::tests
