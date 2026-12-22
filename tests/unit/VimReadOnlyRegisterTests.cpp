// scope `--vim-readonly-registers`（#769）: 読むだけのレジスタ `".` `"/` `"%` と `q"`。
// `".` と `"/` の貼り付け・`@`・`<C-r>` の大半は oracle の fixture（`readonly-register-*`）で測る。
// ここに置くのは fixture にできない形だけ:
// - `-es` の Vim が終了コード 1 で返す形（E29 の空の `".`・E354 の書き込み・E35 の空の `"/`）。
// - `u`（`:normal!` の中は先読みへ積んだ挿入が前の挿入と同じ undo の単位になり、打った鍵の形と
//   違う）。
// - `"%`（oracle の名前は input.txt で固定できない）と `q"`（`:normal` の中では録画できない）。
// 測った値はどれも「Vim 9.1・手で測った・feedkeys(…, 'xt') で鍵を打った形で流した」値で、測り方と
// 鍵の列は docs/quality/vim-readonly-registers-2026-12-22.md。`"%` の本文は Nib の決め（`:f` と同じ
// パスの全体・ADR 0050 の 2026-12-22 の追補）で、Vim の相対の名前とは違う。
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorIntent.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "VimMode.hpp"
#include "VimNamedRegisters.hpp"
#include "VimNumberedRegisters.hpp"
#include "VimPatternCase.hpp"
#include "VimRegister.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchSnapshot.hpp"
#include "VimSmartcase.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"
#include "VimTestSupport.hpp"
#include "VimViewLines.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using application::EditorController;
using application::SelectEditMode;
using application::VisibleLines;
using core::EditMode;

// 名前・本文・鍵・後の本文・行・桁。
using MeasuredCase = std::tuple<std::string_view, std::string_view, std::string_view,
                                std::string_view, std::size_t, std::size_t>;

constexpr std::string_view two = "one two\nthree";
constexpr std::string_view three = "one two\nthree\nfour";
constexpr std::string_view sample_name = "C:\\work\\note.txt";

constexpr std::array<MeasuredCase, 14> measured{{
    // `".p` の挿入は 1 つの undo の単位（前の `ixy` は残る）。VISUAL は消すのと入れるのが 1 単位。
    {"dot-undo", two, "ixy<Esc>j\".pu", "xyone two\nthree", 2, 3},
    {"dot-visual-p-undo", three, "ixy<Esc>jlvl\".pu", "xyone two\nthree\nfour", 2, 3},
    {"dot-visual-p-undo-twice", three, "ixy<Esc>jlvl\".puu", "one two\nthree\nfour", 1, 1},
    // INSERT の `<C-r>.` は同じ INSERT の単位に入る。
    {"dot-insert-ctrl-r-undo", two, "ixy<Esc>jAa<C-r>.b<Esc>u", "xyone two\nthree", 2, 5},
    // まだ挿入していない `".p` と、空の `"/` は何もしない。
    {"dot-none", two, "\".p", two, 1, 1},
    {"slash-none", two, "\"/p", two, 1, 1},
    // 読むだけのレジスタへ書く命令はビープして何もしない。VISUAL は NORMAL へ戻る。
    {"dot-yank", two, "ixy<Esc>\".yy", "xyone two\nthree", 1, 2},
    {"dot-visual-d", two, "ixy<Esc>v\".d", "xyone two\nthree", 1, 2},
    {"slash-yank", two, "/two<CR>\"/yy", two, 1, 5},
    {"slash-visual-d", two, "/two<CR>v\"/d", two, 1, 5},
    // `q"` は `q0` と同じく番号 0 へ録り、無名はそのまま（`"0p` は録った鍵・`p` は x の消した字）。
    {"q-unnamed-zero", two, "q\"xq\"0p", "nxe two\nthree", 1, 2},
    {"q-unnamed-p", two, "q\"xqp", "noe two\nthree", 1, 2},
    // `@"` は無名（x が消した `o`）を流す。測りは feedkeys の終わりで INSERT を抜けるので、
    // ここは `<Esc>` を足して同じ所で比べる。
    {"q-unnamed-at", two, "q\"xq@\"<Esc>", "ne two\n\nthree", 2, 1},
    // `@%` は E354 で何もしない。
    {"pct-at", two, "@%", two, 1, 1},
}};

void verify_measured_cases()
{
    for (const auto &[name, text, keys, body, line, column] : measured)
    {
        Editing editing;
        open_vim_document(editing, std::string{text});
        auto &controller = editing.controller();
        vim_replay(controller, keys);
        const std::string what = std::string{"--vim-readonly-registers "} + std::string{name};
        expect(whole_vim_body(controller) == body, (what + ": body").c_str());
        expect(caret_at(controller.frame(), line, column), (what + ": caret").c_str());
        expect(controller.vim_state().mode == core::VimMode::normal, (what + ": mode").c_str());
    }
}

[[nodiscard]] std::string register_text(const EditorController &controller, char32_t name)
{
    return core::vim_register_text_of(controller.vim_state(), sample_name, name).value_or("<none>");
}

// `".` の本文は打った鍵の写し（`<BS>` は `<80>kb`・改行は `\n`）で、Esc を含まない。
void verify_dot_text()
{
    Editing editing;
    open_vim_document(editing, std::string{two});
    auto &controller = editing.controller();
    expect(controller.vim_state().last_insert == nullptr && register_text(controller, U'.').empty(),
           "\". is empty before any insert");
    vim_replay(controller, "iab<BS>c<CR>d<Esc>");
    expect(register_text(controller, U'.') == "ab\xC2\x80kbc\nd",
           "\". holds the typed keys with <BS> as <80>kb and <CR> as a newline");
    vim_replay(controller, "3Axy<Esc>");
    expect(register_text(controller, U'.') == "xy", "\". of a counted insert is one round");
    vim_replay(controller, "i<Esc>");
    expect(controller.vim_state().last_insert != nullptr && register_text(controller, U'.').empty(),
           "\". of an empty insert is empty but set");
    vim_replay(controller, "ccnew<Esc>");
    expect(register_text(controller, U'.') == "new", "\". leaves out the command that entered");
}

// `"/` は最後の検索（`/` `?` `*` と `:s` の pattern）。
void verify_slash_text()
{
    Editing editing;
    open_vim_document(editing, std::string{two});
    auto &controller = editing.controller();
    vim_replay(controller, "/two<CR>");
    expect(register_text(controller, U'/') == "two", "\"/ is the last search");
    vim_replay(controller, ":s/one/1/<CR>");
    expect(register_text(controller, U'/') == "one", "\"/ follows the :s pattern");
}

// `"%` は今の文書のパスの全体（`:f` と同じ綴り）。無題の文書では空で、貼り付けは何もしない。
void verify_file_name()
{
    Editing editing;
    open_vim_document(editing, std::string{two});
    auto &controller = editing.controller();
    vim_replay(controller, "\"%p");
    expect(whole_vim_body(controller) == "oC:\\work\\note.txtne two\nthree" &&
               caret_at(controller.frame(), 1, 17),
           "\"%p puts the whole path after the caret");
    vim_replay(controller, "u02\"%P");
    expect(whole_vim_body(controller) == "C:\\work\\note.txtC:\\work\\note.txtone two\nthree",
           "2\"%P puts the path twice");
    vim_replay(controller, "uA-<C-r>%<Esc>");
    expect(whole_vim_body(controller) == "one two-C:\\work\\note.txt\nthree",
           "<C-r>% inserts the path");
    vim_replay(controller, "u:pu %<CR>");
    expect(whole_vim_body(controller) == "one two\nC:\\work\\note.txt\nthree",
           ":pu % puts the path as a line");
    vim_replay(controller, "u\"%yy");
    expect(whole_vim_body(controller) == two &&
               controller.vim_state().unnamed_register.value().text.empty(),
           "\"%yy is refused");

    Editing untitled;
    applied(untitled.controller(), VisibleLines{vim_visible_lines});
    applied(untitled.controller(), SelectEditMode{EditMode::vim});
    auto &blank = untitled.controller();
    vim_replay(blank, "ione<Esc>\"%p");
    expect(whole_vim_body(blank) == "one" &&
               core::vim_register_text_of(blank.vim_state(), {}, U'%').value_or("x").empty(),
           "an untitled document has an empty \"%");
}

// `q"` の録画中は `recording @"` と出す名前を持つ。
void verify_unnamed_recording()
{
    Editing editing;
    open_vim_document(editing, std::string{two});
    auto &controller = editing.controller();
    vim_replay(controller, "q\"");
    const auto &recording = controller.vim_state().macro_recording;
    expect(recording.has_value() && recording.value().name == '"' && !recording.value().append,
           "q\" records as @\"");
    vim_replay(controller, "jq");
    expect(controller.vim_state().numbered.registers.at(0).value().text == "j" &&
               !controller.vim_state().macro_recording.has_value(),
           "q\"jq records j into \"0");
}

// `:reg` の並びは Vim の ex_display と同じ（`"` 0-9 a-z `-` `.` `:` `%` `/`）。
void verify_register_lines()
{
    core::VimState state =
        core::vim_resting_state(core::VimRegister{"", core::VimRegisterKind::uninitialized});
    state.last_insert = std::make_shared<const std::string>("xy");
    state.last_command_line = std::make_shared<const std::string>("s/o/O/");
    state.last_search =
        core::VimSearchSnapshot::from("o", core::VimSearchDirection::forward,
                                      core::VimPatternCase::sensitive, core::VimSmartcase::honored);
    using Lines = std::vector<std::string>;
    expect(core::vim_register_lines(state, "", false, "C:\\a.txt") ==
               Lines{"  c  \".   xy", "  c  \":   s/o/O/", "  c  \"%   C:\\a.txt", "  c  \"/   o"},
           ":reg lists . : % / in Vim's order");
    expect(core::vim_register_lines(state, "%/", false, "C:\\a.txt") ==
               Lines{"  c  \"%   C:\\a.txt", "  c  \"/   o"},
           ":reg %/ lists only those names");
    expect(core::vim_register_lines(state, "%", false, "").empty(),
           ":reg % lists nothing for an untitled document");
    state.last_insert = std::make_shared<const std::string>("");
    expect(core::vim_register_lines(state, ".", false, "") == Lines{"  c  \".   "},
           ":reg . lists an empty last insert");
}
} // namespace

void verify_vim_readonly_registers_scope()
{
    verify_measured_cases();
    verify_dot_text();
    verify_slash_text();
    verify_file_name();
    verify_unnamed_recording();
    verify_register_lines();
}
} // namespace nenenib::tests
