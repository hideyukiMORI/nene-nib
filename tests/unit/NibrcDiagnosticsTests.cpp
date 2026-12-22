// #2443: `.nibrc` の段 3a（#2200 の段 3 の前半・ADR 0206 の 2026-12-23 の追補）。F1 の操作
// 「カスタマイズを開く」と、`.nibrc` のタブの診断（ADR 0161
// の部品）。ファイルには触れない（替え玉の 口 ScriptedNibrc と ScriptedFiles）。--nibrc
// が続けて回す。
#include "CaretMotion.hpp"
#include "Diagnostic.hpp"
#include "DiagnosticCommand.hpp"
#include "DiagnosticCounts.hpp"
#include "DiagnosticSeverity.hpp"
#include "DiagnosticsCount.hpp"
#include "DisplayLanguage.hpp"
#include "Editing.hpp"
#include "EditorSettings.hpp"
#include "ExWindowState.hpp"
#include "FilePath.hpp"
#include "InsertText.hpp"
#include "MoveCaret.hpp"
#include "NewTab.hpp"
#include "Nibrc.hpp"
#include "NibrcCheckTick.hpp"
#include "NibrcOverlay.hpp"
#include "OpenCustomization.hpp"
#include "OpenDocument.hpp"
#include "RunDiagnosticCommand.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectionAnchoring.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"

#include <algorithm>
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
namespace app = nenenib::application;

constexpr std::string_view direct_path = "C:\\Users\\nib\\.nibrc";
constexpr std::string_view nested_path = "C:\\Users\\nib\\.config\\nib\\nibrc";

[[nodiscard]] std::optional<std::string> active_path(Editing &editing)
{
    const auto views = editing.controller().documents();
    const auto &path = views.at(editing.controller().frame().active_tab).path;
    return path.has_value() ? std::optional{std::string(path.value().text())} : std::nullopt;
}

[[nodiscard]] std::string body_of(Editing &editing)
{
    const auto &text = editing.controller().text();
    return text.text_range(core::Offset{0}, core::Offset{text.size_bytes()});
}

[[nodiscard]] core::DiagnosticCounts counts_of(Editing &editing)
{
    return editing.controller().frame().diagnostic_counts;
}

// 1 から数えた行の番号（本文の先頭からのバイトの位置 → 行）。
[[nodiscard]] std::size_t line_at(std::string_view text, std::size_t offset)
{
    std::size_t line = 1;
    for (std::size_t index = 0; index < offset && index < text.size(); ++index)
    {
        line += text[index] == '\n' ? 1U : 0U;
    }
    return line;
}

// 採用案 §2 の見本（行・重さ）。文は表の行（nibrc_problem_text）と 3 言語で同じかを照らす。
struct Sample
{
    std::size_t line;
    core::DiagnosticSeverity severity;
};

constexpr std::string_view samples_text = "\" samples\r\n"
                                          "set cursorlin\r\n"
                                          "set wrap=1\r\n"
                                          "colorscheme desrt\r\n"
                                          "nnoremap <leadr>w :w<CR>\r\n"
                                          "nmap abcd x\r\n"
                                          "let mapleader=\",,\"\r\n"
                                          "set fileformat=unix\r\n"
                                          "syntax on\r\n"
                                          "# indent\r\n"
                                          "set scrolloff=3\r\n"
                                          "set scrolloff=4\r\n";

// 1 つの言語で、問題ごとに 1 つの診断（範囲・重さ・表の行の文・問題の行の上）か。
[[nodiscard]] bool mapped_in(const core::NibrcOverlay &overlay, core::DisplayLanguage language)
{
    const auto diagnostics = core::nibrc_diagnostics(overlay, language);
    if (diagnostics.size() != overlay.issues.size())
    {
        return false;
    }
    for (std::size_t index = 0; index < diagnostics.size(); ++index)
    {
        const core::Diagnostic &diagnostic = diagnostics.at(index);
        const auto &issue = overlay.issues.at(index);
        if (diagnostic.range != issue.range || diagnostic.severity != issue.severity ||
            diagnostic.message != core::nibrc_problem_text(issue.problem, language) ||
            diagnostic.message.empty() ||
            line_at(samples_text, diagnostic.range.begin.value) != issue.line)
        {
            return false;
        }
    }
    return true;
}

// 見本の行 sample に、その重さの診断があるか。
[[nodiscard]] bool diagnosed_on(const std::vector<core::Diagnostic> &diagnostics,
                                const Sample &sample)
{
    return std::ranges::any_of(diagnostics,
                               [&sample](const core::Diagnostic &diagnostic)
                               {
                                   return line_at(samples_text, diagnostic.range.begin.value) ==
                                              sample.line &&
                                          diagnostic.severity == sample.severity;
                               });
}

// 見本の 11 行（例 1・3〜10・12）。行の番号・重さ・文（3 言語）・範囲がその行の中にあること。
void verify_sample_diagnostics()
{
    constexpr std::array<Sample, 11> expected{{{2, core::DiagnosticSeverity::error},
                                               {3, core::DiagnosticSeverity::error},
                                               {4, core::DiagnosticSeverity::error},
                                               {5, core::DiagnosticSeverity::error},
                                               {6, core::DiagnosticSeverity::error},
                                               {7, core::DiagnosticSeverity::error},
                                               {8, core::DiagnosticSeverity::error},
                                               {9, core::DiagnosticSeverity::error},
                                               {10, core::DiagnosticSeverity::error},
                                               {11, core::DiagnosticSeverity::warning},
                                               {12, core::DiagnosticSeverity::warning}}};
    const auto overlay =
        core::nibrc_overlay(samples_text, core::default_editor_settings(), core::ExWindowState{});
    expect(mapped_in(overlay, core::DisplayLanguage::japanese) &&
               mapped_in(overlay, core::DisplayLanguage::english) &&
               mapped_in(overlay, core::DisplayLanguage::simplified_chinese),
           "each .nibrc problem maps to one diagnostic with the row text of the display "
           "language, on the line of the problem");
    const auto diagnostics = core::nibrc_diagnostics(overlay, core::DisplayLanguage::english);
    const auto found = std::ranges::count_if(expected, [&diagnostics](const Sample &sample)
                                             { return diagnosed_on(diagnostics, sample); });
    expect(found >= 10 && !diagnostics.empty() &&
               diagnostics.front().message.find("cursorline") != std::string::npos,
           "the design samples (unknown name, on-off value, theme, key name, long left side, "
           "leader, document value, syntax, hash comment, overridden) are diagnosed on their "
           "lines");
}

// 雛形はコメントだけの CRLF の行で、重ねても何も変えず問題も無い。
void verify_template()
{
    for (const core::DisplayLanguage language :
         {core::DisplayLanguage::japanese, core::DisplayLanguage::english,
          core::DisplayLanguage::simplified_chinese})
    {
        const std::string text = core::nibrc_template(language);
        const auto overlay =
            core::nibrc_overlay(text, core::default_editor_settings(), core::ExWindowState{});
        expect(text.starts_with("\" ") && text.ends_with("\r\n") &&
                   text.find("\" set scrolloff=5\r\n") != std::string::npos &&
                   overlay.issues.empty() &&
                   core::same_settings(overlay.settings, core::default_editor_settings()),
               "the template is comment lines only, CRLF, with no problem and no value");
    }
}

// 置き場が分からなければ 1 行知らせて何も開かない。
void verify_open_without_place()
{
    Editing editing;
    applied(editing.controller(), app::OpenCustomization{});
    const auto &message = editing.controller().frame().command_message;
    expect(message.has_value() && !active_path(editing).has_value() &&
               editing.controller().frame().tabs.size() == 1,
           "without a home folder, opening the customization only says so");
}

// 効いている方（found が返す方）を開く。直下だけ・入れ子だけ・両方（直下が効く）。
void verify_open_found()
{
    const std::array<std::pair<std::array<bool, 2>, std::string_view>, 3> cases{
        {{{true, false}, direct_path}, {{false, true}, nested_path}, {{true, true}, direct_path}}};
    for (const auto &[present, opened] : cases)
    {
        Editing editing;
        editing.nibrc().place(present.at(0), present.at(1));
        editing.files().hold_at(std::string(direct_path), Bytes{std::string("set nowrap\r\n")});
        editing.files().hold_at(std::string(nested_path), Bytes{std::string("set wrap\r\n")});
        applied(editing.controller(), app::OpenCustomization{});
        expect(editing.nibrc().finds() == 1 && editing.nibrc().reads() == 0 &&
                   active_path(editing) == std::optional{std::string(opened)} &&
                   editing.settings().writes() == 0 && editing.files().writes() == 0,
               "opening the customization opens the .nibrc that is in effect");
    }
}

// どちらも無ければ直下の名前で雛形のタブ（未保存・ファイルは作らない）。もう 1 回でも同じタブ。
void verify_open_template()
{
    Editing editing;
    editing.nibrc().place(false, false);
    applied(editing.controller(), app::OpenCustomization{});
    const auto views = editing.controller().documents();
    const auto active = editing.controller().frame().active_tab;
    expect(active_path(editing) == std::optional{std::string(direct_path)} &&
               body_of(editing) == core::nibrc_template(editing.controller().display_language()) &&
               views.at(active).save_state == core::SaveState::modified &&
               editing.files().writes() == 0 && counts_of(editing).errors == 0 &&
               counts_of(editing).warnings == 0,
           "with no .nibrc, a template tab named after the home .nibrc opens, unsaved, unwritten");
    applied(editing.controller(), app::NewTab{});
    applied(editing.controller(), app::OpenCustomization{});
    expect(editing.controller().frame().tabs.size() == 2 &&
               active_path(editing) == std::optional{std::string(direct_path)},
           "opening the customization again switches to the template tab");
}

// `.nibrc` のタブは開いたときに診断があり、同じ本文の別のファイルには出ない。打った後は落ち着きの
// 合図で作り直し、直すと消える。`]d` で誤りの行へ跳ぶ。
void verify_tab_diagnostics()
{
    Editing editing;
    editing.nibrc().place(true, false);
    const std::string body = "set nowrap\r\nset cursorlin\r\n";
    editing.files().hold_at(std::string(direct_path), Bytes{body});
    editing.files().hold_at("C:\\work\\plain.txt", Bytes{body});
    applied(editing.controller(),
            app::OpenDocument{core::FilePath::parse("C:\\work\\plain.txt").value()});
    expect(counts_of(editing).errors == 0 && counts_of(editing).warnings == 0,
           "a document that is not .nibrc gets no .nibrc diagnostics");
    applied(editing.controller(), app::OpenCustomization{});
    expect(counts_of(editing) == core::DiagnosticCounts{1, 0, core::DiagnosticsCount::complete},
           "the .nibrc tab is diagnosed as soon as it opens");
    const auto jumped =
        editing.controller().apply(app::RunDiagnosticCommand{core::DiagnosticCommand::next});
    static_cast<void>(jumped);
    expect(editing.controller().frame().caret.position.line.value == 2,
           "the next diagnostic is the error line");
    // 行の頭に 1 字足すと 1 行目も誤りになるが、落ち着くまで作り直さない。
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_start, core::SelectionAnchoring::collapse});
    const auto typed = editing.controller().apply(app::InsertText{"x"});
    expect(typed.nibrc_check_timer && counts_of(editing).errors == 1,
           "typing in a .nibrc tab asks for the settle timer and keeps the old diagnostics");
    applied(editing.controller(), app::NibrcCheckTick{});
    expect(counts_of(editing).errors == 2, "the settle signal checks the text again");
    // 2 行目の綴りを直すと、その診断は落ち着いた後に消える（1 行目の誤りは残る）。
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::next_line, core::SelectionAnchoring::collapse});
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::line_end, core::SelectionAnchoring::collapse});
    applied(editing.controller(), app::InsertText{"e"});
    applied(editing.controller(), app::NibrcCheckTick{});
    expect(body_of(editing) == "xset nowrap\r\nset cursorline\r\n" &&
               counts_of(editing).errors == 1,
           "fixing the spelling removes its diagnostic once the text settles");
    const auto settled = editing.controller().apply(app::NibrcCheckTick{});
    expect(!settled.nibrc_check_timer && counts_of(editing).errors == 1,
           "a settle signal with nothing new changes nothing");
    // ほかの文書の打鍵は落ち着きの待ちを頼まない。
    applied(editing.controller(), app::NewTab{});
    const auto other = editing.controller().apply(app::InsertText{"set cursorlin"});
    expect(!other.nibrc_check_timer && counts_of(editing).errors == 0,
           "typing in another document asks for no .nibrc work");
    expect(editing.files().writes() == 0 && editing.settings().writes() == 0,
           "diagnosing a .nibrc tab writes nothing");
}
} // namespace

void verify_nibrc_diagnostics_contracts()
{
    verify_sample_diagnostics();
    verify_template();
    verify_open_without_place();
    verify_open_found();
    verify_open_template();
    verify_tab_diagnostics();
}
} // namespace nenenib::tests
