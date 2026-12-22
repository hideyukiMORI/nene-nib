// scope `--vim-repeat-ex`（#2192 の段 B）: `@:` と読むだけのレジスタ `":`。
// oracle は鍵を 1 本の `:normal!` に流すが、Vim は `:normal` の中の `:` の行を打たれた行と見なさず
// `":` を書かない（`@:` は E30）ので、fixture にはできない。下の表の期待値はどの行も
// 「Vim 9.1・手で測った・feedkeys(…, 'xt') で鍵を打った形で流した」値で、測り方（script と
// 鍵の列）は docs/quality/vim-repeat-ex-2026-12-07.md の 1 節（同じ script は
// D:/NeNeNib/scripts/20261207/2192-at-colon/measure.sh と cases.txt）。本文は Vim の
// 「末尾に改行のあるファイル」と同じ行で、Nib には最後の改行を除いて渡す。桁は 1 から数える。
// 試験の鍵は vim_replay（窓と同じ打った鍵の道）で流す。
#include "Editing.hpp"
#include "EditorController.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "VimMode.hpp"
#include "VimNamedRegisters.hpp"
#include "VimNumberedRegisters.hpp"
#include "VimRegister.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"
#include "VimTestSupport.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using application::EditorController;

// 名前・本文・鍵・後の本文・行・桁・`":` の本文。
using MeasuredCase = std::tuple<std::string_view, std::string_view, std::string_view,
                                std::string_view, std::size_t, std::size_t, std::string_view>;

constexpr std::string_view three = "a1 a\na2 a\na3 a";

// どの行も Vim 9.1・手で測った・feedkeys(…, 'xt')（cases.txt の同じ名前の行）。
constexpr std::array<MeasuredCase, 24> measured{{
    // `@:` は前の Ex をもう一度（次の行で）。
    {"at-colon", three, ":s/a/X/<CR>j@:", "X1 a\nX2 a\na3 a", 2, 1, "s/a/X/"},
    // 回数は同じ行で回数ぶん。2 回目で当たりが尽きると 3 回目は失敗して止まる。
    {"count2", three, ":s/a/X/<CR>j2@:", "X1 a\nX2 X\na3 a", 2, 1, "s/a/X/"},
    {"count3", three, ":s/a/X/<CR>j3@:", "X1 a\nX2 X\na3 a", 2, 1, "s/a/X/"},
    {"count-range", "a1 a\na2 a\na3 a\na4 a", ":s/a/X/<CR>j2@:j@:", "X1 a\nX2 X\nX3 a\na4 a", 3, 1,
     "s/a/X/"},
    // `@@` は `@:` を繰り返す。
    {"at-at", three, ":s/a/X/<CR>j@:j@@", "X1 a\nX2 a\nX3 a", 3, 1, "s/a/X/"},
    // `":p` `":P` は文字単位で貼る（回数も効く）。
    {"put-colon", three, ":s/a/X/<CR>j\":p", "X1 a\nas/a/X/2 a\na3 a", 2, 7, "s/a/X/"},
    {"put-colon-before", three, ":s/a/X/<CR>j\":P", "X1 a\ns/a/X/a2 a\na3 a", 2, 6, "s/a/X/"},
    {"put-colon-count", three, ":s/a/X/<CR>j2\":p", "X1 a\nas/a/X/s/a/X/2 a\na3 a", 2, 13,
     "s/a/X/"},
    // 入力行の `Ctrl-R :` と INSERT の `Ctrl-R :`。
    {"ctrl-r-colon", three, ":s/a/X/<CR>j:<C-r>:<CR>", "X1 a\nX2 a\na3 a", 2, 1, "s/a/X/"},
    {"insert-ctrl-r-colon", three, ":s/a/X/<CR>jA <C-r>:<Esc>", "X1 a\na2 a s/a/X/\na3 a", 2, 11,
     "s/a/X/"},
    // マクロの中の `@:`（録画は `@:` の 2 鍵）。
    {"macro-records-at", three, ":s/a/X/<CR>jqq@:qj@q", "X1 a\nX2 a\nX3 a", 3, 1, "s/a/X/"},
    // マクロが流した `:` の行は `":` を書かない（打った鍵が無い）。
    {"macro-with-ex", three, "qq:s/a/Y/<CR>qj:s/2/Z/<CR>j@q@:", "Y1 a\naZ a\nY3 a", 3, 1, "s/2/Z/"},
    // `:g` の後の `@:` は `:g` ごと。
    {"global", three, ":g/2/s/a/Y/<CR>gg@:", "a1 a\nY2 Y\na3 a", 2, 1, "g/2/s/a/Y/"},
    // `.` は Ex を繰り返さない（`@:` の前後の `x` を繰り返す）。
    {"dot-after", three, ":s/a/X/<CR>jx@:j.", "X1 a\n2 X\n3 a", 3, 1, "s/a/X/"},
    {"dot-after-at", three, "x:s/a/X/<CR>j@:j.", "1 X\nX2 a\n3 a", 3, 1, "s/a/X/"},
    // 前の Ex が無い `@:` と `":p` は何もしない。
    {"none", three, "@:", three, 1, 1, ""},
    {"put-empty", three, "\":p", three, 1, 1, ""},
    // 失敗した行も `":` に残り、`@:` の失敗は本文を変えない。
    {"fail-only", three, ":s/zz/X/<CR>", three, 1, 1, "s/zz/X/"},
    {"fail-then-at", "a1 a\na2 a\nzz", ":s/a/X/<CR>jj@:k@:", "X1 a\nX2 a\nzz", 2, 1, "s/a/X/"},
    // Esc で捨てた行は `":` を変えない。履歴から呼んだ行は打った行。
    {"esc-keeps", three, ":s/a/X/<CR>:s/2/Q/<Esc>j@:", "X1 a\nX2 a\na3 a", 2, 1, "s/a/X/"},
    {"history-recall", three, ":s/a/X/<CR>:s/2/Q/<CR>j:<Up><Up><CR>j@:", "X1 a\nX2 a\nX3 a", 3, 1,
     "s/a/X/"},
    // 検索の行は `":` を変えない。`:2` も Ex の行（cases.txt の set-then-at は Nib に `:normal` が
    // 無いので表に入れない）。
    {"search-not-colon", three, ":s/a/X/<CR>/3<CR>@:", "X1 a\na2 a\nX3 a", 3, 1, "s/a/X/"},
    {"at-colon-moves", three, ":2<CR>gg@:", three, 2, 1, "2"},
    // 録画と `.` は `":` に触れない。
    {"recording-dot", three, ":s/a/X/<CR>qqjxq@:.", "X1 a\n X\na3 a", 2, 1, "s/a/X/"},
}};

[[nodiscard]] std::string colon_register(const EditorController &controller)
{
    return core::vim_register_text_of(controller.vim_state(), {}, U':').value_or("<none>");
}

[[nodiscard]] std::string named_register(const EditorController &controller, char32_t name)
{
    return controller.vim_state()
        .registers.registers.at(core::vim_register_index(name).value_or(0))
        .value()
        .text;
}

void verify_measured_cases()
{
    for (const auto &[name, text, keys, body, line, column, colon] : measured)
    {
        Editing editing;
        open_vim_document(editing, std::string{text});
        auto &controller = editing.controller();
        vim_replay(controller, keys);
        const std::string what = std::string{"--vim-repeat-ex "} + std::string{name};
        expect(whole_vim_body(controller) == body, (what + ": body").c_str());
        expect(caret_at(controller.frame(), line, column), (what + ": caret").c_str());
        expect(colon_register(controller) == colon, (what + ": \":").c_str());
    }
}

// 表の外の欄（Vim 9.1・手で測った・同じ script）: マクロの本文と、読むだけの `":` へ書く命令。
void verify_measured_registers()
{
    Editing editing;
    open_vim_document(editing, std::string{three});
    auto &controller = editing.controller();
    vim_replay(controller, ":s/a/X/<CR>jqq@:qj@q");
    expect(named_register(controller, U'q') == "@:", "qq@:q records the two keys @:");

    Editing recorded;
    open_vim_document(recorded, std::string{three});
    vim_replay(recorded.controller(), ":s/a/X/<CR>qqjxq@:.");
    expect(named_register(recorded.controller(), U'q') == "jx", "@: and . leave \"q as recorded");

    // `":yy` `":dd` `":x` はビープして本文も無名も変えない（Vim の valid_yank_reg(…, TRUE)）。
    constexpr std::array<std::string_view, 3> writes{"\":yy", "\":dd", "\":x"};
    for (const std::string_view write : writes)
    {
        Editing writing;
        open_vim_document(writing, std::string{three});
        auto &written = writing.controller();
        vim_replay(written, ":s/a/X/<CR>");
        vim_replay(written, write);
        expect(whole_vim_body(written) == "X1 a\na2 a\na3 a" && caret_at(written.frame(), 1, 1) &&
                   written.vim_state().unnamed_register.value().text.empty() &&
                   colon_register(written) == "s/a/X/",
               (std::string{"a write into \": is refused: "} + std::string{write}).c_str());
    }
}
// VISUAL と矩形の書く命令（Vim 9.1・手で測った・cases2.txt の v-* V-* ctrl-v-*・レビュー M1）。
// Vim は VISUAL を終えてからオペレータを断る: 本文も無名・`"-`・`"1`・`"a` も変えず、`":` は
// 残り、NORMAL へ戻る。v-d-empty は `":` が空でも断る形。
constexpr std::array<std::pair<std::string_view, std::string_view>, 11> visual_writes{{
    {"v-d", ":s/a/X/<CR>v\":d"},
    {"v-d-empty", "v\":d"},
    {"v-y", ":s/a/X/<CR>vl\":y"},
    {"V-y", ":s/a/X/<CR>V\":y"},
    {"V-d", ":s/a/X/<CR>V\":d"},
    {"ctrl-v-d", ":s/a/X/<CR><C-v>j\":d"},
    {"ctrl-v-y", ":s/a/X/<CR><C-v>j\":y"},
    {"v-D", ":s/a/X/<CR>v\":D"},
    {"v-X", ":s/a/X/<CR>v\":X"},
    {"v-Y", ":s/a/X/<CR>v\":Y"},
    {"v-x", ":s/a/X/<CR>v\":x"},
}};

// VISUAL の `":c` `":C` と矩形の `":c`（cases2.txt の v-c v-C ctrl-v-c）。Vim は消さずに INSERT へ
// 入るが、Nib は書く命令として断る（手引きの「Vim との細かい違い」の `":cw` と同じ差）。
constexpr std::array<std::string_view, 3> visual_changes{":s/a/X/<CR>v\":c", ":s/a/X/<CR>v\":C",
                                                         ":s/a/X/<CR><C-v>j\":c"};

[[nodiscard]] bool registers_untouched(const EditorController &controller)
{
    const auto &vim = controller.vim_state();
    return vim.unnamed_register.value().text.empty() && vim.small_delete.value().text.empty() &&
           vim.numbered.registers.at(1).value().text.empty() &&
           named_register(controller, U'a').empty();
}

void verify_visual_writes()
{
    for (const auto &[name, keys] : visual_writes)
    {
        Editing editing;
        open_vim_document(editing, std::string{three});
        auto &controller = editing.controller();
        vim_replay(controller, keys);
        const bool emptied = name == "v-d-empty";
        const std::string what = std::string{"--vim-repeat-ex "} + std::string{name};
        expect(whole_vim_body(controller) == (emptied ? three : "X1 a\na2 a\na3 a"),
               (what + ": body").c_str());
        expect(registers_untouched(controller) &&
                   colon_register(controller) == (emptied ? "" : "s/a/X/"),
               (what + ": registers").c_str());
        expect(controller.vim_state().mode == core::VimMode::normal, (what + ": mode").c_str());
    }
    for (const std::string_view keys : visual_changes)
    {
        Editing editing;
        open_vim_document(editing, std::string{three});
        auto &controller = editing.controller();
        vim_replay(controller, keys);
        expect(whole_vim_body(controller) == "X1 a\na2 a\na3 a" &&
                   registers_untouched(controller) &&
                   controller.vim_state().mode == core::VimMode::normal,
               (std::string{"a VISUAL change into \": is refused (Vim enters INSERT): "} +
                std::string{keys})
                   .c_str());
    }
}
} // namespace

void verify_vim_repeat_ex_scope()
{
    verify_measured_cases();
    verify_measured_registers();
    verify_visual_writes();
}
} // namespace nenenib::tests
