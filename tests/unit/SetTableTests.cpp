// `:set` の名前の表（#2336・ADR 0207）の契約。scope `--set-table`。表の形・今までの道との分担・
// 書き方と値の検査・知らせの文・`.nibrc` の警告。
//
// Vim 9.1 の実測（`vim -u NONE -i NONE -N -n -es`・`language messages C`・2026-12-17・道具
// D:/NeNeNib/scripts/20261217/2336/probe2.vim）: `set foo` は `E518: Unknown option: foo`、`set ic
// foo=1 scs` は `E518: Unknown option: foo=1`、`set invfoo` は `E518: Unknown option: invfoo`、`set
// nols` は E474、 `set ts!` は E488、`set tgc=1` `set ambw=dbl` `set nrformats=alpah` `set
// ff+=unix` は E474、 `set ww=b,z` `set mouse=z` `set shm+=Z` は E539、`set ls=x` は E521。
#include "Appearance.hpp"
#include "DisplayLanguage.hpp"
#include "EditorSettings.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"
#include "ExWindowState.hpp"
#include "Nibrc.hpp"
#include "NibrcProblemKind.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "VimOptionTable.hpp"
#include "VimOptions.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using core::ExFailure;
using core::VimOptionTreatment;

[[nodiscard]] std::expected<core::ExResult, core::ExEvaluationFailure>
evaluated(std::string_view text)
{
    return core::evaluate_ex(text, core::default_editor_settings(), core::Appearance::dark);
}

[[nodiscard]] std::string message_of(std::string_view text)
{
    const auto result = evaluated(text);
    return result.has_value() ? std::string(result.value().message.text()) : std::string{};
}

[[nodiscard]] bool fails_with(std::string_view text, ExFailure failure)
{
    const auto result = evaluated(text);
    return !result.has_value() && result.error() == core::ExEvaluationFailure{failure};
}

[[nodiscard]] std::string failure_text(std::string_view text)
{
    const auto result = evaluated(text);
    return result.has_value() ? std::string{}
                              : std::string(core::ex_failure_message(result.error(), text).text());
}

// 黙って受けた（設定も知らせの印も無く、文は答えだけ）。
[[nodiscard]] bool silent(std::string_view text, std::string_view answer)
{
    const auto result = evaluated(text);
    return result.has_value() && !result.value().settings.has_value() &&
           result.value().unapplied.empty() && result.value().message.text() == answer;
}

[[nodiscard]] bool unapplied(std::string_view text, VimOptionTreatment treatment,
                             std::string_view message)
{
    const auto result = evaluated(text);
    return result.has_value() && !result.value().settings.has_value() &&
           result.value().unapplied.size() == 1 &&
           result.value().unapplied.front().treatment == treatment &&
           result.value().message.text() == message;
}

// 並べた行が止まったときの `:` の行の文。
[[nodiscard]] std::string stopped_text(std::string_view text)
{
    const auto result = evaluated(text);
    if (!result.has_value())
    {
        return {};
    }
    const std::optional<core::ExEvaluationFailure> &stopped = result.value().stopped;
    if (!stopped.has_value())
    {
        return {};
    }
    return std::string(core::ex_failure_message(stopped.value(), text).text());
}

[[nodiscard]] bool mixed_line()
{
    const auto result = evaluated("set tgc ic history=1000");
    if (!result.has_value())
    {
        return false;
    }
    const core::ExResult &value = result.value();
    const auto &unapplied_arguments = value.unapplied;
    return value.settings.has_value() &&
           value.settings.value_or(core::default_editor_settings()).ignorecase &&
           unapplied_arguments.size() == 2 && unapplied_arguments.at(0).argument == 0 &&
           unapplied_arguments.at(1).argument == 2 &&
           unapplied_arguments.at(1).treatment == VimOptionTreatment::reserved &&
           value.message.text() ==
               "No effect in Nib: termguicolors ignorecase=on Not supported yet: history";
}

// 表の 1 行の形: 長い名前の順・短い名前はその行だけを指す・fixed は Nib の値を持つ・Nib だけの
// 名前は効く物。
[[nodiscard]] bool row_shaped(std::size_t index)
{
    const auto &row = core::vim_option_table.at(index);
    const bool sorted = index == 0 || core::vim_option_table.at(index - 1).name < row.name;
    const auto named = core::vim_option_named(row.short_name);
    const bool distinct =
        row.short_name.empty() || (named.has_value() && named.value().name == row.name);
    // Nib の値を持たない fixed は `number` だけ（別の採用案 #2164・今までどおりどの形も断る）。
    const bool valued =
        row.treatment != VimOptionTreatment::fixed || row.nib_value_known || row.name == "number";
    return sorted && distinct && valued &&
           (!row.nib_only || row.treatment == VimOptionTreatment::active);
}

// `fontsize` `guifont` `display` の問いは今までの道が答えない（#2336 の前から・`.nibrc` は
// font_text で読む）。表は今までの道の実行を変えない。
[[nodiscard]] bool active_answers(std::string_view name, std::string_view question)
{
    return name == "fontsize" || name == "guifont" || name == "display" ||
           !fails_with(question, ExFailure::unknown_option);
}

// 問いの答え（`set x?`）が扱いに合う。今までの道が先に読む名前は active だけ。
[[nodiscard]] bool row_answers(const core::VimOptionRow &row)
{
    const std::string question = "set " + std::string(row.name) + "?";
    const std::string text = message_of(question);
    const bool unmarked =
        !text.contains("(no effect in Nib)") && !text.contains("(not supported yet)");
    switch (row.treatment)
    {
    case VimOptionTreatment::active:
        return unmarked && active_answers(row.name, question);
    // 長い既定（`highlight` `lispwords`）は 1 行の上限で切れて印が見えない（`…` で終わる）。
    case VimOptionTreatment::inert:
        return text.ends_with("(no effect in Nib)") || text.ends_with("…");
    case VimOptionTreatment::reserved:
        return text.ends_with("(not supported yet)") || text.ends_with("…");
    case VimOptionTreatment::fixed:
        return row.nib_value_known ? unmarked && !text.empty()
                                   : fails_with(question, ExFailure::unsupported_argument);
    case VimOptionTreatment::refused:
        return row.nib_value_known ? !text.empty()
                                   : fails_with(question, ExFailure::refused_option);
    }
    return false;
}

[[nodiscard]] bool candidate_listed(const std::string &candidate)
{
    if (!candidate.starts_with("set "))
    {
        return true;
    }
    const std::string name = candidate.substr(4, candidate.find('=') - 4);
    return core::vim_option_known(name) ||
           (name.starts_with("no") && core::vim_option_known(name.substr(2)));
}

void verify_table_shape()
{
    bool shaped = true;
    std::size_t vim_rows = 0;
    for (std::size_t index = 0; index < core::vim_option_table.size(); ++index)
    {
        shaped = shaped && row_shaped(index);
        vim_rows += core::vim_option_table.at(index).nib_only ? 0U : 1U;
    }
    expect(shaped, "set table: 名前の順・短い名前・fixed の Nib の値・Nib だけの名前は効く物");
    expect(vim_rows == 383, "set table: Vim 9.1 の 383 の名前を全部持つ（eng/vim-options.json）");
}

// 今までの道が読む名前と表の active が同じ（表の行を足しても実行は変えない）。
void verify_active_rows()
{
    expect(std::ranges::all_of(core::vim_option_table, row_answers),
           "set table: 扱いごとの問いの答え（今までの道が先に読む名前は active だけ）");
    expect(std::ranges::all_of(core::ex_command_candidates(), candidate_listed),
           "set table: `:` の補完の `set ` の候補の名前は全部表にある");
}

void verify_inert_and_reserved()
{
    expect(
        unapplied("set termguicolors", VimOptionTreatment::inert,
                  "No effect in Nib: termguicolors") &&
            unapplied("set notgc", VimOptionTreatment::inert, "No effect in Nib: termguicolors") &&
            unapplied("set invtgc", VimOptionTreatment::inert, "No effect in Nib: termguicolors") &&
            unapplied("set tgc!", VimOptionTreatment::inert, "No effect in Nib: termguicolors") &&
            unapplied("set tgc&", VimOptionTreatment::inert, "No effect in Nib: termguicolors"),
        "inert: 真偽の形は全部受けて 1 行知らせる");
    expect(message_of("set tgc?") == "termguicolors=off (no effect in Nib)" &&
               message_of("set ls?") == "laststatus=2" &&
               message_of("set scl?") == "signcolumn=auto (no effect in Nib)",
           "inert は Vim の既定を答え、fixed は Nib の値を答える");
    expect(message_of("set brk?") == "breakat= ^I!@*-+;:,./? (not supported yet)",
           "答えの制御文字は Vim と同じ `^I` の形で見せる（1 行の文は制御文字を持てない）");
    expect(unapplied("set scl=yes", VimOptionTreatment::inert, "No effect in Nib: signcolumn") &&
               message_of("set scl?") == "signcolumn=auto (no effect in Nib)",
           "inert は値を覚えない");
    expect(fails_with("set tgc=1", ExFailure::invalid_argument) &&
               fails_with("set scl=bogus", ExFailure::invalid_argument) &&
               fails_with("set shm+=Z", ExFailure::illegal_character) &&
               fails_with("set mouse=z", ExFailure::illegal_character) &&
               fails_with("set nrformats=alpah", ExFailure::invalid_argument) &&
               fails_with("set ttm=x", ExFailure::invalid_argument),
           "inert と reserved も値の型と閉じた値を検査する（Vim の E474・E539・E521）");
    expect(
        unapplied("set shm+=I", VimOptionTreatment::inert, "No effect in Nib: shortmess") &&
            unapplied("set ttimeoutlen=-1", VimOptionTreatment::inert,
                      "No effect in Nib: ttimeoutlen") &&
            unapplied("set wildmode=longest:full", VimOptionTreatment::inert,
                      "No effect in Nib: wildmode") &&
            unapplied("set fo-=cro", VimOptionTreatment::inert, "No effect in Nib: formatoptions"),
        "inert: 足す・負の数・閉じた値で始まる項目・字の並びを除く");
    expect(
        unapplied("set history=1000", VimOptionTreatment::reserved, "Not supported yet: history") &&
            silent("set history=100", "history=100") &&
            message_of("set hi?") == "history=100 (not supported yet)" &&
            unapplied("set nostartofline", VimOptionTreatment::reserved,
                      "Not supported yet: startofline") &&
            silent("set sol", "startofline=on") &&
            fails_with("set nohistory", ExFailure::invalid_argument) &&
            fails_with("set history!", ExFailure::trailing_characters),
        "reserved: Nib の今の振る舞いと同じ値は黙って受け、違えば知らせる");
}

void verify_fixed_and_refused()
{
    expect(silent("set laststatus=2", "laststatus=2") &&
               silent("set nocompatible", "compatible=off") && silent("set bs=2", "backspace=2") &&
               silent("set backspace=start,eol,indent", "backspace=start,eol,indent") &&
               silent("set ffs=unix,dos", "fileformats=unix,dos") &&
               silent("set encoding=utf8", "encoding=utf8") && silent("set nobinary", "binary=off"),
           "fixed と refused: Nib の値（同じ意味の書き方・並びの順を問わない）は黙って受ける");
    expect(fails_with("set ls=1", ExFailure::unsupported_argument) &&
               fails_with("set compatible", ExFailure::unsupported_argument) &&
               fails_with("set ls&", ExFailure::unsupported_argument) &&
               failure_text("set ls=1") == "Not supported: set ls=1",
           "fixed: 違う値は今の `ts=4` と同じに断る");
    expect(fails_with("set enc=latin1", ExFailure::refused_option) &&
               fails_with("set fileencodings=utf-8", ExFailure::refused_option) &&
               fails_with("set binary", ExFailure::refused_option) &&
               fails_with("set fencs?", ExFailure::refused_option) &&
               failure_text("set enc=latin1") ==
                   "Not supported in Nib: enc=latin1 (it changes how the text is read or saved)",
           "refused: 本文の読み方か保存の形を変える物は理由つきで断る");
}

void verify_unknown_and_lines()
{
    expect(fails_with("set foo", ExFailure::unknown_option) &&
               failure_text("set foo") == "E518: Unknown option: foo" &&
               failure_text("set invfoo") == "E518: Unknown option: invfoo" &&
               failure_text("set nofoo?") == "E518: Unknown option: nofoo?" &&
               std::string(core::ex_failure_message(ExFailure::unknown_option).text()) ==
                   "E518: Unknown option",
           "表に無い名前は Vim の E518 に打った引数を添える");
    expect(stopped_text("set ic foo=1 scs") == "E518: Unknown option: foo=1",
           "並べた行は止まった引数の名前を添える");
    expect(mixed_line(), "並べた行: 効かない引数は止めず、引数の位置を持つ");
}

void verify_nibrc_warnings()
{
    const auto overlay = core::nibrc_overlay(
        "set termguicolors\nset history=1000\nset fileencodings=utf-8\nset nobinary\nset so=3\n",
        core::default_editor_settings(), core::ExWindowState{core::Appearance::dark});
    const auto &issues = overlay.issues;
    expect(issues.size() == 3 &&
               issues.at(0).problem.kind == core::NibrcProblemKind::inert_option &&
               issues.at(0).problem.name == "termguicolors" &&
               issues.at(0).severity == core::DiagnosticSeverity::warning &&
               issues.at(1).problem.kind == core::NibrcProblemKind::reserved_option &&
               issues.at(1).line == 2 &&
               issues.at(2).problem.kind == core::NibrcProblemKind::refused_option &&
               issues.at(2).severity == core::DiagnosticSeverity::error &&
               overlay.settings.scrolloff == 3,
           "nibrc: inert と reserved は警告で行を通し、refused は誤り");
    const core::NibrcProblem reserved{core::NibrcProblemKind::reserved_option, "undolevels"};
    expect(core::nibrc_problem_text(reserved, core::DisplayLanguage::japanese) ==
                   "`undolevels` はまだ対応していません。この行は効きません" &&
               core::nibrc_problem_text(reserved, core::DisplayLanguage::english) ==
                   "`undolevels` is not supported yet. This line has no effect.",
           "nibrc: 例 11 の文");
    const auto typo = core::nibrc_overlay("set cursorlin\n", core::default_editor_settings(),
                                          core::ExWindowState{core::Appearance::dark});
    expect(typo.issues.size() == 1 && typo.issues.front().problem.candidate == "cursorline",
           "nibrc: 候補は効く物と予約から選ぶ（例 1）");
}
} // namespace

void verify_set_table_scope()
{
    verify_table_shape();
    verify_active_rows();
    verify_inert_and_reserved();
    verify_fixed_and_refused();
    verify_unknown_and_lines();
    verify_nibrc_warnings();
}
} // namespace nenenib::tests
