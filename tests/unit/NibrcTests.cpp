// 手で書くカスタマイズのファイル `.nibrc` の段 1（core だけ・#2326・ADR 0206）の契約。scope
// `--nibrc`。行の分け方・許しの表・候補・問題の文・重ね。書き直しは NibrcRewriteTests.cpp。
#include "Appearance.hpp"
#include "ClosestName.hpp"
#include "DisplayLanguage.hpp"
#include "EditorSettings.hpp"
#include "ExAnswerKind.hpp"
#include "ExArgumentRanges.hpp"
#include "ExResult.hpp"
#include "ExSettingsOf.hpp"
#include "ExWindowState.hpp"
#include "Nibrc.hpp"
#include "NibrcLimits.hpp"
#include "NibrcLines.hpp"
#include "NibrcProblemKind.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "VimSearchHighlight.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using core::NibrcLineKind;
using core::NibrcProblemKind;

[[nodiscard]] core::ExWindowState dark_window()
{
    return core::ExWindowState{core::Appearance::dark};
}

[[nodiscard]] core::NibrcOverlay overlay_of(std::string_view bytes)
{
    return core::nibrc_overlay(bytes, core::default_editor_settings(), dark_window());
}

// 1 行だけの `.nibrc` の最初の問題の種類（問題が無ければ値なし）。
[[nodiscard]] std::optional<NibrcProblemKind> first_problem(std::string_view line)
{
    const auto overlay = overlay_of(line);
    if (overlay.issues.empty())
    {
        return std::nullopt;
    }
    return overlay.issues.front().problem.kind;
}

[[nodiscard]] std::string_view issue_text(std::string_view bytes, const core::NibrcIssue &issue)
{
    return bytes.substr(issue.range.begin.value, issue.range.end.value - issue.range.begin.value);
}

void verify_nibrc_lines()
{
    const std::string_view bytes = "\xEF\xBB\xBF"
                                   "set wrap\r\n"
                                   "\n"
                                   "  \t \r\n"
                                   "  \" comment\n"
                                   "# hash\n"
                                   " :: set so=3\r\n"
                                   ":\n"
                                   "set a\rb";
    const auto text = core::nibrc_lines(bytes);
    expect(text.bom == 3, "nibrc: 先頭の BOM を読み飛ばす");
    expect(text.lines.size() == 8, "nibrc: 最後の改行の無い行も 1 行に数える");
    const std::array<NibrcLineKind, 8> kinds{NibrcLineKind::command,      NibrcLineKind::blank,
                                             NibrcLineKind::blank,        NibrcLineKind::comment,
                                             NibrcLineKind::hash_comment, NibrcLineKind::command,
                                             NibrcLineKind::blank,        NibrcLineKind::command};
    bool same = text.lines.size() == kinds.size();
    for (std::size_t index = 0; same && index < kinds.size(); ++index)
    {
        same = text.lines[index].kind == kinds[index] && text.lines[index].number == index + 1;
    }
    expect(same, "nibrc: 空の行・空白だけの行・`\"` のコメント・`#`・`:` だけの行を分ける");
    expect(core::nibrc_command(bytes, text.lines[0]) == "set wrap",
           "nibrc: CRLF の CR は行の中身に入れない");
    expect(core::nibrc_command(bytes, text.lines[5]) == "set so=3",
           "nibrc: 行の頭の空白と `:` を落とす");
    expect(core::nibrc_command(bytes, text.lines[7]) == "set a\rb",
           "nibrc: 改行でない CR は行の中の字として残す");
    expect(text.lines[0].next == text.lines[1].begin && text.lines[7].next == bytes.size(),
           "nibrc: 次の行の頭は改行の後");
    expect(core::nibrc_lines("").lines.empty() && core::nibrc_lines("\xEF\xBB\xBF").lines.empty(),
           "nibrc: 空のファイルは行が無い");
}

void verify_closest_name()
{
    constexpr std::array<std::string_view, 5> names{"wrap", "scrolloff", "nowrap", "warp",
                                                    "cursor"};
    expect(core::closest_name("wrp", names).value_or("") == "wrap",
           "closest: 1 つ足りない名前の候補");
    expect(core::closest_name("wap", names).value_or("") == "wrap",
           "closest: 同じ距離なら表の順の先");
    expect(core::closest_name("scrollof", names).value_or("") == "scrolloff",
           "closest: 長い名前の 1 字の違い");
    expect(core::closest_name("wrap", names).value_or("") != "wrap",
           "closest: 打った字と同じ名前は候補にしない");
    expect(!core::closest_name("zzzzzz", names).has_value(), "closest: 距離 3 以上は候補なし");
    expect(core::closest_name("cursorlin", names).value_or("") == "",
           "closest: 長さの差が 3 以上なら候補なし");
}

void verify_argument_ranges()
{
    const std::string_view line = "set  sw=4   et";
    const auto ranges = core::ex_set_argument_ranges(line);
    expect(ranges.has_value() && ranges.value().size() == 2, "ranges: `:set` の引数を分ける");
    expect(ranges.has_value() && ranges.value().size() == 2 &&
               line.substr(ranges.value()[1].begin.value, 2) == "et" &&
               ranges.value()[0].begin.value == 5,
           "ranges: 範囲は行の先頭からのバイトの位置");
    expect(core::ex_set_argument_ranges("se guifont=Cascadia Mono:h12")
                   .value_or(std::vector<core::OffsetRange>{})
                   .size() == 1,
           "ranges: guifont= は行の残り全部");
    expect(!core::ex_set_argument_ranges("1,3set wrap").has_value() &&
               !core::ex_set_argument_ranges("colorscheme desert").has_value(),
           "ranges: 範囲つき・`:set` 系でない行は値なし");
    const auto scheme = core::ex_colorscheme_argument_range("colorscheme  desert");
    expect(scheme.has_value() && scheme.value().begin.value == 13 && scheme.value().end.value == 19,
           "ranges: `:colorscheme` の引数");
}

void verify_answer_kinds()
{
    const auto kind_of = [](std::string_view text)
    {
        const auto answer = core::evaluate_ex(text, core::default_editor_settings(), dark_window());
        return answer ? std::optional{core::ex_answer_kind(answer.value())} : std::nullopt;
    };
    using core::ExAnswerKind;
    const std::array<std::pair<std::string_view, ExAnswerKind>, 18> cases{{
        {"set nowrap", ExAnswerKind::placed},
        {"set sw=4 et", ExAnswerKind::placed},
        {"set nohlsearch", ExAnswerKind::placed},
        {"set ww=b,s,h", ExAnswerKind::placed},
        {"colorscheme desert", ExAnswerKind::placed},
        {"set clipboard=", ExAnswerKind::answered},
        {"set lsp", ExAnswerKind::answered},
        {"set language=en", ExAnswerKind::answered},
        {"nnoremap x dd", ExAnswerKind::mapped},
        {"let mapleader=\",\"", ExAnswerKind::mapped},
        {"set wrap?", ExAnswerKind::asked},
        {"set lsp?", ExAnswerKind::asked},
        {"nmap", ExAnswerKind::asked},
        {"set fileformat=unix", ExAnswerKind::document_value},
        {"set filetype=cpp", ExAnswerKind::document_value},
        {"syntax on", ExAnswerKind::syntax},
        {"tabnew", ExAnswerKind::command},
        {"noh", ExAnswerKind::command},
    }};
    for (const auto &[text, kind] : cases)
    {
        expect(kind_of(text) == kind, "answer kind: Ex の答えの形");
    }
}

void verify_settings_of()
{
    const core::EditorSettings base = core::default_editor_settings();
    const auto placed = [&base](std::string_view text)
    {
        const auto answer = core::evaluate_ex(text, base, dark_window());
        return answer ? core::ex_settings_of(answer.value(), base) : std::nullopt;
    };
    expect(!placed("set wrap?").has_value() && !placed("set nohlsearch").has_value() &&
               !placed("set clipboard?").has_value(),
           "settings of: 問いと窓の記憶だけの答えは保存する設定が無い");
    expect(placed("set sw=3 et").value_or(base).indent.shift_width == 3 &&
               placed("set sw=3 et").value_or(base).indent.expand_tab,
           "settings of: 字下げの値を設定へ重ねる");
    expect(placed("set ww=b,s,h").value_or(base).whichwrap == "b,s,h",
           "settings of: 'whichwrap' を設定へ重ねる");
    expect(!placed("set clipboard=").value_or(base).clipboard_unnamed &&
               placed("set lsp").value_or(base).lsp &&
               placed("set language=en").value_or(base).ui_language ==
                   core::DisplayLanguageChoice::english,
           "settings of: controller が答える値も同じ 1 本で設定へ写す");
    const auto answer = core::evaluate_ex("set nohlsearch nowrapscan", base, dark_window());
    const auto window = answer ? core::ex_window_of(answer.value(), dark_window()) : dark_window();
    expect(window.highlight == core::VimSearchHighlight::off && !window.wrapscan,
           "window of: 窓の記憶へ重ねる");
}

void verify_overlay_values()
{
    const std::string_view bytes = "\" Nib の設定\n"
                                   "set scrolloff=5 nowrap\n"
                                   "set sw=2\n"
                                   "set sw=4 et\n"
                                   "set nohlsearch\n"
                                   "set clipboard=\n"
                                   "colorscheme desert\n"
                                   "let mapleader=\",\"\n"
                                   "nnoremap <leader>w :w<CR>\n";
    const auto overlay = overlay_of(bytes);
    expect(overlay.issues.size() == 1 &&
               overlay.issues.front().problem.kind == NibrcProblemKind::overridden &&
               overlay.issues.front().line == 4,
           "overlay: 誤りの無いファイルは、同じ値を 2 行で決めた警告だけ");
    const auto &settings = overlay.settings;
    expect(settings.scrolloff == 5 && settings.wrapping == core::LineWrapping::no_wrap,
           "overlay: `:set` の値を重ねる");
    expect(settings.indent.shift_width == 4 && settings.indent.expand_tab &&
               overlay.window.indent.shift_width == 4,
           "overlay: 後ろの行の値を重ねる");
    expect(overlay.window.highlight == core::VimSearchHighlight::off,
           "overlay: 窓の記憶だけの値も置く");
    expect(!settings.clipboard_unnamed, "overlay: controller が答える値も置く");
    expect(settings.theme.has_value() && settings.theme.value().name() == "desert",
           "overlay: `:colorscheme` を置く");
    expect(settings.mapleader == "," && settings.maps.size() == 1 &&
               settings.maps.front().lhs == "<leader>w",
           "overlay: map と mapleader を置く");
}

void verify_overlay_refusals()
{
    const std::array<std::pair<std::string_view, NibrcProblemKind>, 16> cases{{
        {"set fileformat=unix", NibrcProblemKind::document_value},
        {"set wrap?", NibrcProblemKind::question},
        {"nmap", NibrcProblemKind::question},
        {"syntax on", NibrcProblemKind::syntax_command},
        {"w", NibrcProblemKind::command},
        {"tabnew", NibrcProblemKind::command},
        {"noh", NibrcProblemKind::command},
        {"filetype plugin on", NibrcProblemKind::command},
        {"1,3set wrap", NibrcProblemKind::range},
        {"# 字下げ", NibrcProblemKind::hash_comment},
        {"set wrp", NibrcProblemKind::unknown_option},
        {"set wrap=1", NibrcProblemKind::invalid_value},
        {"colorscheme desrt", NibrcProblemKind::unknown_theme},
        {"nnoremap <leadr>w :w<CR>", NibrcProblemKind::unknown_key},
        {"nmap abcd x", NibrcProblemKind::long_lhs},
        {"let mapleader=\",,\"", NibrcProblemKind::bad_leader},
    }};
    for (const auto &[line, kind] : cases)
    {
        expect(first_problem(line) == kind, "overlay: 許しの表と誤りの種類");
    }
    const std::string long_line = "set so=1 " + std::string(core::nibrc_line_limit, 'x');
    expect(first_problem(long_line) == NibrcProblemKind::line_too_long,
           "overlay: 1 行の上限を超える行");
    expect(first_problem("set so=1\x01") == NibrcProblemKind::invalid_text,
           "overlay: 制御文字の行");
}

void verify_overlay_details()
{
    const std::string_view bytes = "set wrp\n"
                                   "colorscheme desrt\n"
                                   "nnoremap <leadr>w :w<CR>\n"
                                   "set fileformat=unix\n"
                                   "set so=4 bogus\n"
                                   "set so=6\n";
    const auto overlay = overlay_of(bytes);
    expect(overlay.issues.size() == 5, "overlay details: 誤りの行ごとに 1 つ");
    if (overlay.issues.size() != 5)
    {
        return;
    }
    const auto &issues = overlay.issues;
    expect(issues[0].line == 1 && issues[0].problem.name == "wrp" &&
               issues[0].problem.candidate == "wrap" && issue_text(bytes, issues[0]) == "wrp",
           "overlay details: 知らない名前と候補と範囲");
    expect(issues[1].problem.name == "desrt" && issues[1].problem.candidate == "desert" &&
               issue_text(bytes, issues[1]) == "desrt",
           "overlay details: 知らない配色と候補");
    expect(issues[2].problem.name == "<leadr>" && issues[2].problem.candidate == "<leader>" &&
               issue_text(bytes, issues[2]) == "<leadr>",
           "overlay details: 知らない鍵の名前と候補");
    expect(issues[3].problem.name == "fileformat", "overlay details: 文書ごとの値の名前");
    expect(issues[4].line == 5 && issue_text(bytes, issues[4]) == "bogus" &&
               issues[4].problem.kind == NibrcProblemKind::unknown_option,
           "overlay details: 途中で止まった `:set` は止まった引数に印");
    expect(overlay.settings.scrolloff == 6, "overlay details: 誤りの行を飛ばして続きを重ねる");
    const auto stopped = overlay_of("set so=4 bogus\n");
    expect(stopped.settings.scrolloff == 0,
           "overlay details: 途中で止まった行は前の引数も置かない");
    expect(issues[0].severity == core::DiagnosticSeverity::error, "overlay details: 誤りの重さ");
}

void verify_overlay_overridden()
{
    const std::string_view bytes = "set so=3\n"
                                   "set wrap nowrap\n"
                                   "set scrolloff=5\n";
    const auto overlay = overlay_of(bytes);
    expect(overlay.issues.size() == 1, "overridden: 前の行でも決めた値に 1 つの警告");
    if (overlay.issues.size() == 1)
    {
        const auto &issue = overlay.issues.front();
        expect(issue.line == 3 && issue.problem.line == 1 && issue.problem.name == "scrolloff" &&
                   issue.severity == core::DiagnosticSeverity::warning &&
                   issue_text(bytes, issue) == "scrolloff=5",
               "overridden: 後ろの行に、前の行の番号と長い名前");
    }
    expect(overlay.settings.scrolloff == 5 &&
               overlay.settings.wrapping == core::LineWrapping::no_wrap,
           "overridden: 後ろの行が効く（警告の行も重ねる）");
}

void verify_overlay_limit()
{
    const std::string large(core::nibrc_byte_limit + 1, ' ');
    const auto overlay = overlay_of(large);
    expect(overlay.issues.size() == 1 &&
               overlay.issues.front().problem.kind == NibrcProblemKind::too_large &&
               overlay.issues.front().problem.limit == 64,
           "overlay: 上限を超えるファイルは読まずに 1 つの誤り");
    const std::string full = std::string(core::nibrc_byte_limit - 9, ' ') + "\nset so=7";
    expect(overlay_of(full).settings.scrolloff == 7, "overlay: 上限ちょうどまでは読む");
}

void verify_problem_texts()
{
    constexpr std::array<core::DisplayLanguage, 3> languages{
        core::DisplayLanguage::japanese, core::DisplayLanguage::english,
        core::DisplayLanguage::simplified_chinese};
    bool filled = true;
    for (auto kind = std::to_underlying(NibrcProblemKind::too_large);
         kind <= std::to_underlying(NibrcProblemKind::window_value); ++kind)
    {
        for (const auto language : languages)
        {
            const core::NibrcProblem problem{static_cast<NibrcProblemKind>(kind), "name", "", 3, 5};
            const std::string text = core::nibrc_problem_text(problem, language);
            filled = filled && !text.empty() && text.find("{0}") == std::string::npos &&
                     text.find("{1}") == std::string::npos;
        }
    }
    expect(filled, "texts: どの問題も 3 言語で置き場を埋めた文");
    const core::NibrcProblem suggested{NibrcProblemKind::unknown_option, "wrp", "wrap"};
    expect(core::nibrc_problem_text(suggested, core::DisplayLanguage::english) ==
               "There is no option `wrp`. Did you mean `wrap`?",
           "texts: 候補のある文");
    const core::NibrcProblem overridden{NibrcProblemKind::overridden, "scrolloff", "", 0, 5};
    expect(core::nibrc_problem_text(overridden, core::DisplayLanguage::japanese) ==
               "`scrolloff` は 5 行目でも決めています。後ろの行（この行）が効きます",
           "texts: 前の行の番号を差し込む");
}
} // namespace

void verify_nibrc_scope()
{
    verify_nibrc_lines();
    verify_closest_name();
    verify_argument_ranges();
    verify_answer_kinds();
    verify_settings_of();
    verify_overlay_values();
    verify_overlay_refusals();
    verify_overlay_details();
    verify_overlay_overridden();
    verify_overlay_limit();
    verify_problem_texts();
    verify_nibrc_rewrite_contracts();
    verify_nibrc_review_contracts();
    verify_nibrc_startup_contracts();
    verify_nibrc_diagnostics_contracts();
    verify_nibrc_save_contracts();
    verify_nibrc_write_back_contracts();
}
} // namespace nenenib::tests
