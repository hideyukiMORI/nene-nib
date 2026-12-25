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
#include "VimSearchHighlight.hpp"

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
               "ignorecase=on No effect in Nib: termguicolors Not supported yet: history";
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
    const bool valued = row.treatment != VimOptionTreatment::fixed || row.nib_value_known;
    return sorted && distinct && valued &&
           (!row.nib_only || row.treatment == VimOptionTreatment::active);
}

// `fontsize` `guifont` `display` の問いは今までの道が答えない（#2336 の前から・`.nibrc` は
// font_text で読む・`display` は文書ごとの値で評価が文書を見ない・ADR 0207 の決定 3）。表は
// 今までの道の実行を変えない。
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
        !text.starts_with("No effect in Nib: ") && !text.starts_with("Not supported yet: ");
    // 印は先に置く（長い既定の `highlight` `lispwords` が 1 行の上限で切れても見える）。
    switch (row.treatment)
    {
    case VimOptionTreatment::active:
        return unmarked && active_answers(row.name, question);
    case VimOptionTreatment::inert:
        return text.starts_with("No effect in Nib: " + std::string(row.name));
    case VimOptionTreatment::reserved:
        return row.nib_value_known
                   ? text == std::string(row.name) + "=" +
                                 std::string(row.nib_value.substr(0, row.nib_value.find('|')))
                   : text.starts_with("Not supported yet: " + std::string(row.name));
    case VimOptionTreatment::fixed:
        return unmarked && !text.empty();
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
    expect(vim_rows == 421, "set table: Vim 9.1 の名前を全部持つ（`:set` が並べる 383 と、ほかの版"
                            "（GUI など）の 38・eng/vim-options.json）");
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
    expect(message_of("set tgc?") == "No effect in Nib: termguicolors=off" &&
               message_of("set ls?") == "laststatus=2" &&
               message_of("set scl?") == "No effect in Nib: signcolumn=auto" &&
               message_of("set hl?").starts_with("No effect in Nib: highlight=8:SpecialKey"),
           "inert は印を先に置いて Vim の既定を答え、fixed は Nib の値を答える");
    expect(message_of("set brk?") == "Not supported yet: breakat= ^I!@*-+;:,./?",
           "答えの制御文字は Vim と同じ `^I` の形で見せる（1 行の文は制御文字を持てない）");
    expect(unapplied("set scl=yes", VimOptionTreatment::inert, "No effect in Nib: signcolumn") &&
               message_of("set scl?") == "No effect in Nib: signcolumn=auto",
           "inert は値を覚えない");
    expect(unapplied("set t_vb=", VimOptionTreatment::inert, "No effect in Nib: t_vb") &&
               unapplied("set display=lastline", VimOptionTreatment::reserved,
                         "Not supported yet: display") &&
               fails_with("set display=bogus", ExFailure::invalid_argument),
           "Vim の端末の option と、今までの道が読まない Vim の値（`display=lastline`）は知らせて"
           "受ける");
    expect(unapplied("set go-=T", VimOptionTreatment::inert, "No effect in Nib: guioptions") &&
               unapplied("set linespace=2", VimOptionTreatment::inert,
                         "No effect in Nib: linespace") &&
               fails_with("set linespace=x", ExFailure::invalid_argument),
           "ほかの版の名前（Vim の文書の一覧から・GUI の `guioptions` など）も受けて知らせる");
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
            silent("set history=100", "history=100") && message_of("set hi?") == "history=100" &&
            silent("set number", "number=on") && message_of("set nu?") == "number=on" &&
            unapplied("set nonu", VimOptionTreatment::reserved, "Not supported yet: number") &&
            message_of("set ul?") == "Not supported yet: undolevels=1000" &&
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
    expect(
        unapplied("set ls=0", VimOptionTreatment::fixed, "Nib always has laststatus=2") &&
            unapplied("set compatible", VimOptionTreatment::fixed,
                      "Nib always has compatible=off") &&
            unapplied("set noshowmode", VimOptionTreatment::fixed, "Nib always has showmode=on") &&
            unapplied("set mouse=", VimOptionTreatment::fixed, "Nib always has mouse=a") &&
            unapplied("set ls&", VimOptionTreatment::fixed, "Nib always has laststatus=2") &&
            fails_with("set ls=x", ExFailure::invalid_argument),
        "fixed: 違う値も断らずに受け、Nib の値を知らせる（値の型は検査する・D158）");
    expect(
        fails_with("set nomagic", ExFailure::unsupported_argument) &&
            !fails_with("set ts=4", ExFailure::unsupported_argument),
        "今までの道が値を断る効く物（`magic`・`tabstop` は #2463 から効く）の `:` の行は今のまま");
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
                   "`undolevels` はまだ対応していません。この設定は効きません" &&
               core::nibrc_problem_text(reserved, core::DisplayLanguage::english) ==
                   "`undolevels` is not supported yet. This setting has no effect.",
           "nibrc: 例 11 の文");
    const auto fixed = core::nibrc_overlay("set laststatus=0\nset nomagic\nset tabstop=4\n",
                                           core::default_editor_settings(),
                                           core::ExWindowState{core::Appearance::dark});
    expect(
        fixed.issues.size() == 2 && fixed.settings.indent.tab_stop.columns() == 4 &&
            std::ranges::all_of(fixed.issues,
                                [](const core::NibrcIssue &issue)
                                {
                                    return issue.problem.kind ==
                                               core::NibrcProblemKind::fixed_option &&
                                           issue.severity == core::DiagnosticSeverity::warning;
                                }) &&
            core::nibrc_problem_text(fixed.issues.at(1).problem, core::DisplayLanguage::japanese) ==
                "Nib の `magic` は `on` で、変えられません。この設定は効きません" &&
            fixed.issues.at(0).problem.value == "2" && fixed.issues.at(1).problem.value == "on",
        "nibrc: 変えられない値は警告で、Nib の値（core の定数）を添える");
    const auto typo = core::nibrc_overlay("set cursorlin\n", core::default_editor_settings(),
                                          core::ExWindowState{core::Appearance::dark});
    expect(typo.issues.size() == 1 && typo.issues.front().problem.candidate == "cursorline",
           "nibrc: 候補は効く物と予約から選ぶ（例 1）");
}
// よく使う vimrc の行（設計席の一覧・2026-12-17）。1 行に 1 つずつ置いた `.nibrc` は誤り 0 件
// （警告は可）。断るのが正しい行は vimrc_refused_lines に名指しする。
constexpr std::array<std::string_view, 72> vimrc_lines{"nocompatible",
                                                       "number",
                                                       "relativenumber",
                                                       "ruler",
                                                       "showcmd",
                                                       "showmode",
                                                       "laststatus=2",
                                                       "backspace=indent,eol,start",
                                                       "hidden",
                                                       "mouse=a",
                                                       "title",
                                                       "cursorline",
                                                       "wildmenu",
                                                       "wildmode=longest:full,full",
                                                       "scrolloff=5",
                                                       "sidescrolloff=8",
                                                       "nobackup",
                                                       "nowritebackup",
                                                       "noswapfile",
                                                       "undofile",
                                                       "undodir=~/.vim/undo",
                                                       "history=1000",
                                                       "incsearch",
                                                       "hlsearch",
                                                       "ignorecase",
                                                       "smartcase",
                                                       "wrapscan",
                                                       "tabstop=4",
                                                       "shiftwidth=4",
                                                       "softtabstop=4",
                                                       "expandtab",
                                                       "autoindent",
                                                       "smartindent",
                                                       "shiftround",
                                                       "splitright",
                                                       "splitbelow",
                                                       "updatetime=300",
                                                       "timeoutlen=500",
                                                       "ttimeoutlen=10",
                                                       "belloff=all",
                                                       "noerrorbells",
                                                       "visualbell",
                                                       "t_vb=",
                                                       "termguicolors",
                                                       "background=dark",
                                                       "signcolumn=yes",
                                                       "colorcolumn=80",
                                                       "list",
                                                       "listchars=tab:>-,trail:.",
                                                       "nowrap",
                                                       "linebreak",
                                                       "breakindent",
                                                       "showmatch",
                                                       "matchtime=1",
                                                       "whichwrap+=h,l",
                                                       "clipboard=unnamed",
                                                       "autoread",
                                                       "nofixendofline",
                                                       "spelllang=en",
                                                       "complete-=i",
                                                       "completeopt=menuone,noselect",
                                                       "shortmess+=c",
                                                       "path+=**",
                                                       "foldmethod=indent",
                                                       "foldlevel=99",
                                                       "encoding=utf-8",
                                                       "fileencoding=utf-8",
                                                       "fileformats=unix,dos",
                                                       "guioptions-=T",
                                                       "guioptions-=m",
                                                       "lazyredraw",
                                                       "ttyfast"};

// 断るのが正しい行は無い（`fileencoding=utf-8` は新しい文書の既定として黙って受け、`guioptions` は
// GUI の版の名前として効き目の無い物・#2336）。
constexpr std::array<std::string_view, 0> vimrc_refused_lines{};

[[nodiscard]] std::size_t vimrc_errors(std::string_view argument)
{
    const std::string bytes = "set " + std::string(argument) + "\n";
    const auto overlay = core::nibrc_overlay(bytes, core::default_editor_settings(),
                                             core::ExWindowState{core::Appearance::dark});
    return static_cast<std::size_t>(
        std::ranges::count_if(overlay.issues, [](const core::NibrcIssue &issue)
                              { return issue.severity == core::DiagnosticSeverity::error; }));
}

void verify_vimrc_lines()
{
    expect(vimrc_errors("fileencoding=utf-8") == 0, "nibrc: fileencoding=utf-8 は黙って受ける");
    expect(vimrc_errors("fenc=utf8") == 0, "nibrc: fenc=utf8 も黙って受ける");
    expect(vimrc_errors("fileencoding=cp932") == 1, "nibrc: fileencoding のほかの値は断る");
    for (const std::string_view argument : vimrc_lines)
    {
        const bool refused = std::ranges::contains(vimrc_refused_lines, argument);
        expect(
            (vimrc_errors(argument) == 0) != refused,
            ("vimrc: set " + std::string(argument) + (refused ? " is an error" : " has no error"))
                .c_str());
    }
}
[[nodiscard]] core::NibrcOverlay overlay_of(std::string_view bytes)
{
    return core::nibrc_overlay(bytes, core::default_editor_settings(),
                               core::ExWindowState{core::Appearance::dark});
}

[[nodiscard]] bool not_e518(std::string_view text)
{
    const auto result = evaluated(text);
    return result.has_value() || !failure_text(text).starts_with("E518");
}

// レビュー（2026-12-17）の 1・2・5: 閉じた値は項目ごとに一致・表に在る名前に E518 を出さない・
// 負の数。
void verify_review_values()
{
    for (const std::string_view text : {"set nf=hexfoo", "set ve=allx", "set cot=menuonexyz",
                                        "set wim=fullx", "set bo=allfoo", "set ve=block\\ all"})
    {
        expect(fails_with(text, ExFailure::invalid_argument),
               (std::string(text) + " は E474（先頭の一致では通さない）").c_str());
    }
    for (const std::string_view text : {"set wim=longest:full,full", "set cpt=kfoo,sbar,kspell"})
    {
        expect(evaluated(text).has_value(), (std::string(text) + " は受ける").c_str());
    }
    for (const std::string_view text :
         {"set fileformat", "set filetype", "set fileencoding", "set ff&", "set ff&vim", "set ff",
          "set nosw", "set magic!", "set display?", "set display&"})
    {
        expect(not_e518(text), (std::string(text) + " は E518 にしない").c_str());
    }
    expect(fails_with("set nosw", ExFailure::invalid_argument), "set nosw は E474");
    const auto asked = evaluated("set ff");
    expect(asked.has_value() && !asked.value().format.has_value() &&
               asked.value().message.text() == "fileformat=dos",
           "set ff は値を問い、今の文書の値（既定は dos）を答える（#2355）");
    expect(fails_with("set tw=-1", ExFailure::not_positive) &&
               failure_text("set report=-1").starts_with("E487: Argument must be positive"),
           "負を受けない数は E487");
    expect(evaluated("set matchtime=-1").has_value() && evaluated("set t_vb=").has_value(),
           "負を受ける数と t_xx は受ける");
}

// 再確認 1: 効く名前には、どの書き方でも「効き目が無い」と言わない。閉じた値の 1 つを選ぶ物を
// 動かす形（`ff+=unix`）は Vim と同じ E474。
[[nodiscard]] bool says_no_effect(std::string_view text)
{
    const auto result = evaluated(text);
    return result.has_value() && result.value().message.text().contains("No effect in Nib");
}

// 効く 1 つの名前の全部の書き方。
void verify_active_forms(std::string_view name)
{
    constexpr std::array<std::string_view, 13> suffixes{
        "", "?", "!", "&", "&vim", "<", "=x", ":x", "+=x", "-=x", "^=x", "=", "+=1"};
    for (const std::string_view prefix : {"", "no", "inv"})
    {
        for (const std::string_view suffix : suffixes)
        {
            const std::string text =
                "set " + std::string(prefix) + std::string(name) + std::string(suffix);
            expect(!says_no_effect(text), (text + " は効き目が無いと言わない").c_str());
        }
    }
}

void verify_active_never_inert()
{
    for (const core::VimOptionRow &row : core::vim_option_table)
    {
        if (row.treatment == VimOptionTreatment::active)
        {
            verify_active_forms(row.name);
        }
    }
    for (const std::string_view text : {"set ff+=unix", "set ff^=unix", "set ff-=unix"})
    {
        expect(fails_with(text, ExFailure::invalid_argument),
               (std::string(text) + " は E474").c_str());
    }
}

// レビューの 4・7: 一覧の引数はまだ無い物として受ける・並べた行は種類ごとに印を 1 回。
void verify_review_notices()
{
    expect(
        unapplied("set all", VimOptionTreatment::reserved, "Not supported yet: all") &&
            unapplied("set all&", VimOptionTreatment::reserved, "Not supported yet: all") &&
            unapplied("set termcap", VimOptionTreatment::reserved, "Not supported yet: termcap") &&
            unapplied("set", VimOptionTreatment::reserved, "Not supported yet: set"),
        "set all・all&・termcap・set だけはまだ対応していない");
    expect(message_of("set tw=80 cc=80") == "Not supported yet: textwidth, colorcolumn",
           "並べた行は種類ごとに印を 1 回だけ置く");
    const auto listing = overlay_of("set all\nset termcap\n");
    expect(listing.issues.size() == 2 &&
               std::ranges::all_of(listing.issues,
                                   [](const core::NibrcIssue &issue)
                                   {
                                       return issue.severity == core::DiagnosticSeverity::warning &&
                                              issue.problem.candidate.empty();
                                   }),
           "nibrc: set all は警告で候補を付けない");
}

// レビューの 3 と fileencoding の並べた行（設計席 2026-12-17）。
void verify_review_nibrc()
{
    const auto twice = overlay_of("set history=1000\nset history=2000\nset tw=80\n");
    expect(twice.issues.size() == 2 &&
               std::ranges::none_of(
                   twice.issues, [](const core::NibrcIssue &issue)
                   { return issue.problem.kind == core::NibrcProblemKind::overridden; }),
           "nibrc: 効かない名前は上書きを言わず、同じ名前の同じ警告は 1 つ");
    const auto mixed = overlay_of("set encoding=utf-8 fileencoding=utf-8 ignorecase\n");
    expect(std::ranges::none_of(mixed.issues, [](const core::NibrcIssue &issue)
                                { return issue.severity == core::DiagnosticSeverity::error; }) &&
               mixed.settings.ignorecase,
           "nibrc: 並べた fileencoding=utf-8 は黙って受け、残りは効かせる");
}

// 保存しない窓の記憶の真偽（#1561 の wrapscan・#2367 の
// joinspaces・D178）。置く・反転・既定・問いと、
// 短い名前が長い名前と同じ答えになること。ExSettingsTests の verify_ex_set_fixed_options
// から移した。
void verify_window_switches()
{
    const auto defaults = core::default_editor_settings();
    const core::ExWindowState unwrapped{core::Appearance::dark, core::VimSearchHighlight::on, true,
                                        false};
    expect(evaluated("set nows").value().wrapscan == std::optional{false} &&
               core::evaluate_ex("set ws!", defaults, unwrapped).value().wrapscan ==
                   std::optional{true} &&
               core::evaluate_ex("set ws&", defaults, unwrapped).value().wrapscan ==
                   std::optional{true} &&
               core::evaluate_ex("set ws?", defaults, unwrapped).value().message.text() ==
                   "wrapscan=off",
           "wrapscan is a Vim state option toggled, reset and asked like incsearch");
    core::ExWindowState single{core::Appearance::dark};
    single.joinspaces = false;
    const auto unjoined = evaluated("set nojs");
    expect(unjoined.value().joinspaces == std::optional{false} &&
               !unjoined.value().settings.has_value() &&
               message_of("set nojs") == "joinspaces=off" &&
               core::evaluate_ex("set js!", defaults, single).value().joinspaces ==
                   std::optional{true} &&
               core::evaluate_ex("set js&", defaults, single).value().joinspaces ==
                   std::optional{true} &&
               core::evaluate_ex("set js?", defaults, single).value().message.text() ==
                   "joinspaces=off" &&
               message_of("set js?") == "joinspaces=on" &&
               evaluated("set nojs ws").value().joinspaces == std::optional{false} &&
               evaluated("set nojs ws").value().wrapscan == std::optional{true} &&
               evaluated("set nojs").value().unapplied.empty(),
           "joinspaces is a Vim state option toggled, reset and asked like wrapscan");
    for (const auto *form : {"", "no", "inv"})
    {
        for (const auto *tail : {"", "!", "?", "&"})
        {
            const auto shorter =
                core::evaluate_ex(std::string("set ") + form + "js" + tail, defaults, single);
            const auto longer = core::evaluate_ex(std::string("set ") + form + "joinspaces" + tail,
                                                  defaults, single);
            expect(shorter.has_value() == longer.has_value() &&
                       (!shorter.has_value() ||
                        (shorter.value().joinspaces == longer.value().joinspaces &&
                         shorter.value().message.text() == longer.value().message.text())),
                   (std::string("set ") + form + "js" + tail + " answers as joinspaces").c_str());
        }
    }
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
    verify_vimrc_lines();
    verify_review_values();
    verify_review_notices();
    verify_review_nibrc();
    verify_active_never_inert();
    verify_window_switches();
}
} // namespace nenenib::tests
