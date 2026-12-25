// #2373: `.nibrc` の段 2（ADR 0206 の決定 3・6）。起動の合図 ReadNibrc で 1 回だけ読み、誤りの行を
// 飛ばして残りを重ね、1 行で知らせる。描き直しは絵に効く値が違うときだけ。起動では settings.vN も
// `.nibrc` も書かない。読んだ後に `:set` が設定を保存するときは、効いている値（重ねた値を含む）を
// 書く（採用案 §3.1）。ファイルには触れない（替え玉の口 ScriptedNibrc）。
#include "CommandChoice.hpp"
#include "DisplayLanguage.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorSettings.hpp"
#include "InsertText.hpp"
#include "LineWrapping.hpp"
#include "NewTab.hpp"
#include "Nibrc.hpp"
#include "NibrcFailure.hpp"
#include "NibrcLimits.hpp"
#include "NibrcOverlay.hpp"
#include "ReadNibrc.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SettleRecentTab.hpp"
#include "TabStep.hpp"
#include "TestSupport.hpp"
#include "VimSearchHighlight.hpp"
#include "VisibleLines.hpp"
#include "WalkRecentTab.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

[[nodiscard]] std::string notice_of(Editing &editing)
{
    const auto &message = editing.controller().frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

// ファイルが無い起動は何も変えず、描き直しも頼まない（今の起動と同じ仕事の数）。読むのは窓で
// 1 回だけで、起動では設定を書かない。
void verify_absent_file()
{
    Editing editing;
    const auto before = editing.controller().delivery().settings;
    expect(editing.nibrc().reads() == 0, "the controller does not read .nibrc before the signal");
    const auto delivered = editing.controller().apply(app::ReadNibrc{});
    expect(editing.nibrc().reads() == 1 && !delivered.repaint &&
               core::same_settings(delivered.settings, before) && notice_of(editing).empty() &&
               editing.settings().writes() == 0,
           "a start without .nibrc changes nothing and asks for no repaint");
    static_cast<void>(editing.controller().apply(app::ReadNibrc{}));
    expect(editing.nibrc().reads() == 1, "the window reads .nibrc once");
}

// 誤りの行だけ飛ばして残りを重ね、最初の誤りの行と残りの数を 1 行で知らせる。書かない。
void verify_skipped_lines()
{
    Editing editing;
    editing.nibrc().serve("\" comment\r\nset nowrap\r\nset cursorlin\r\nset scrolloff=5\r\n"
                          "# hash\r\nset wrp\r\n");
    const auto delivered = editing.controller().apply(app::ReadNibrc{});
    expect(delivered.repaint && delivered.settings.wrapping == core::LineWrapping::no_wrap &&
               delivered.settings.scrolloff == 5 && editing.settings().writes() == 0,
           "the lines without errors are layered, with one repaint and no settings write");
    const std::string notice = notice_of(editing);
    expect(notice.find("3") != std::string::npos &&
               notice.find("cursorline") != std::string::npos &&
               notice.find(" 2 ") != std::string::npos,
           "the notice names the first error line, its text with the candidate, and 2 more");
}

// 誤りが 1 つなら「ほか」を言わない。文は表示言語の列から引く。
void verify_single_error_text()
{
    Editing editing;
    editing.nibrc().serve("set nowrap\nsyntax on\n");
    static_cast<void>(editing.controller().apply(app::ReadNibrc{}));
    core::NibrcOverlay overlay = core::nibrc_overlay(
        "set nowrap\nsyntax on\n", core::default_editor_settings(), core::ExWindowState{});
    const auto expected =
        core::nibrc_skipped_text(overlay, editing.controller().display_language());
    expect(expected.has_value() && notice_of(editing) == expected.value(),
           "one error line is shown with its line number and text, without a count of others");
    overlay.dropped_errors = 3;
    const auto more = core::nibrc_skipped_text(overlay, core::DisplayLanguage::english);
    expect(more.has_value() && more.value().find("(and 3 more)") != std::string::npos,
           "errors counted past the issue limit join the count of other skipped lines");
    overlay.issues.clear();
    const auto counted = core::nibrc_skipped_text(overlay, core::DisplayLanguage::english);
    expect(counted.has_value() && counted.value() == "Lines skipped in `.nibrc`: 3",
           "errors only past the issue limit (the kept 100 all warnings) still say how many lines "
           "were skipped");
    overlay.dropped_errors = 0;
    expect(!core::nibrc_skipped_text(overlay, core::DisplayLanguage::english).has_value(),
           "with no error at all there is no notice");
}

// 振る舞いだけの値（検索の大小・map）や今と同じ値は、効かせても描き直さない。
void verify_behaviour_values()
{
    Editing editing;
    editing.nibrc().serve("set ignorecase\nnnoremap x dd\nset wrap\n");
    const auto delivered = editing.controller().apply(app::ReadNibrc{});
    expect(!delivered.repaint && delivered.settings.ignorecase &&
               delivered.settings.maps.size() == 1 && notice_of(editing).empty() &&
               editing.settings().writes() == 0,
           "values that only change behaviour are adopted without a repaint");
}

// Tab の幅は本文の絵に効くので、違うのが ts
// だけでも描き直す。ほかの字下げの値だけなら描き直さない。
void verify_tab_stop_value()
{
    Editing wider;
    wider.nibrc().serve("set ts=2\n");
    const auto drawn = wider.controller().apply(app::ReadNibrc{});
    expect(drawn.repaint && drawn.settings.indent.tab_stop.columns() == 2 &&
               wider.settings().writes() == 0,
           "tabstop alone is adopted with one repaint");
    Editing shifted;
    shifted.nibrc().serve("set sw=2 et\n");
    const auto kept = shifted.controller().apply(app::ReadNibrc{});
    expect(!kept.repaint && kept.settings.indent.shift_width == 2,
           "the other indent values alone are adopted without a repaint");
}

// 窓の記憶（hlsearch）は Vim の状態へ写し、強調は絵に効くので描き直す。
void verify_window_values()
{
    Editing editing;
    editing.nibrc().serve("set nohlsearch\nset nowrapscan\n");
    const auto delivered = editing.controller().apply(app::ReadNibrc{});
    const auto &vim = editing.controller().vim_state();
    expect(delivered.repaint && vim.highlight == core::VimSearchHighlight::off && !vim.wrapscan &&
               editing.settings().writes() == 0,
           "window-only values reach the Vim state and the search highlight repaints");
}

// 読めない・大きすぎる・UTF-16 は 1 行の知らせで、値は変えない。
void verify_unread_files()
{
    Editing large;
    large.nibrc().refuse(app::NibrcFailure::too_large);
    const auto refused = large.controller().apply(app::ReadNibrc{});
    expect(refused.repaint && notice_of(large).find(std::to_string(core::nibrc_byte_limit /
                                                                   1024U)) != std::string::npos,
           "a .nibrc over the limit is not read and says the limit in one line");
    Editing locked;
    locked.nibrc().refuse(app::NibrcFailure::unreadable);
    static_cast<void>(locked.controller().apply(app::ReadNibrc{}));
    expect(!notice_of(locked).empty(), "an unreadable .nibrc says so in one line");
    Editing wide;
    const auto before = wide.controller().delivery().settings;
    wide.nibrc().serve(std::string("\xFF\xFE"
                                   "s\0e\0t\0",
                                   8));
    const auto delivered = wide.controller().apply(app::ReadNibrc{});
    expect(core::same_settings(delivered.settings, before) && !notice_of(wide).empty() &&
               core::nibrc_wide_encoding(std::string_view("\xFE\xFF", 2)) &&
               !core::nibrc_wide_encoding("\xEF\xBB\xBFset nowrap"),
           "a UTF-16 .nibrc is not split into lines; one line asks for UTF-8 (a UTF-8 BOM reads)");
}

// 'restorewindow' は起動では写さないので、黙って捨てずに誤りの行として飛ばし、知らせに数える。
void verify_window_memory_line()
{
    Editing editing;
    editing.nibrc().serve("set norestorewindow\nset nowrap\n");
    const auto delivered = editing.controller().apply(app::ReadNibrc{});
    expect(delivered.settings.wrapping == core::LineWrapping::no_wrap &&
               notice_of(editing).find("restorewindow") != std::string::npos &&
               editing.settings().writes() == 0,
           "a restorewindow line is skipped as an error and named in the notice");
}

// CR だけで改行したファイルは全体が 1 行で、その 1 行の誤りとして飛ばして知らせる（ADR 0206 の
// 2026-12-18 の追補 1）。
void verify_cr_only_file()
{
    Editing editing;
    const auto before = editing.controller().delivery().settings;
    editing.nibrc().serve("set nowrap\rset so=5\r");
    const auto delivered = editing.controller().apply(app::ReadNibrc{});
    expect(core::same_settings(delivered.settings, before) && !notice_of(editing).empty(),
           "a .nibrc with CR-only line ends is one line, skipped as one error with a notice");
}

// 起動の途中で立った知らせがあればステータスにはそれを残し、`.nibrc` の知らせは `:messages` の
// 履歴に古い順で載る。
void verify_notice_kept_in_history()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(run_ex(controller, "nosuchcommand"));
    const std::string earlier = notice_of(editing);
    editing.nibrc().serve("set wrp\n");
    applied(controller, app::ReadNibrc{});
    const std::string shown = notice_of(editing);
    const auto listed = run_ex(controller, "mes");
    std::vector<std::string> history;
    if (listed.command_palette.has_value())
    {
        for (const core::CommandChoice &row : listed.command_palette.value().rows)
        {
            history.emplace_back(row.label.text());
        }
    }
    expect(!earlier.empty() && shown == earlier && history.size() == 2 &&
               history.front() == earlier && history.back().find("wrp") != std::string::npos,
           "an earlier notice stays on the status bar and the .nibrc notice goes to :messages");
}

// ReadNibrc は使う人の操作ではない合図なので、Ctrl+Tab の歩きを切らず（次の 1 歩は使った順の
// 3 つ目）、出ている知らせも消さない（契約 --background-work の形）。
void verify_signal_keeps_walk()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    applied(controller, app::InsertText{"a"});
    for (const std::string_view body : {"b", "c", "d"})
    {
        applied(controller, app::NewTab{});
        applied(controller, app::InsertText{std::string(body)});
    }
    applied(controller, app::WalkRecentTab{core::TabStep::next});
    editing.nibrc().serve("set ignorecase\n");
    applied(controller, app::ReadNibrc{});
    expect(controller.tab_walking(), "the .nibrc signal does not settle the Ctrl+Tab walk");
    const auto third = controller.apply_frame(app::WalkRecentTab{core::TabStep::next});
    expect(!third.lines.empty() && third.lines.front().text == "b" && controller.tab_walking(),
           "the next walk after the .nibrc signal reaches the third tab in the order");
    applied(controller, app::SettleRecentTab{});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(run_ex(controller, "nosuchcommand"));
    const std::string shown = notice_of(editing);
    Editing again;
    applied(again.controller(), app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(run_ex(again.controller(), "nosuchcommand"));
    applied(again.controller(), app::ReadNibrc{});
    expect(!shown.empty() && notice_of(again) == shown,
           "the .nibrc signal without a file keeps the notice on the status bar");
}

// 表示言語を変える行は、frame の文の言語も変える。
void verify_language_line()
{
    Editing editing;
    editing.nibrc().serve("set language=en\n");
    const auto delivered = editing.controller().apply(app::ReadNibrc{});
    expect(delivered.repaint &&
               editing.controller().display_language() == core::DisplayLanguage::english,
           "a language line resolves the display language once");
}

// 読んだ後に `:set` が保存するときは、効いている値（重ねた値を含む）を書く（採用案 §3.1・
// `.nibrc` の行の書き直しは段 4）。
void verify_later_save_writes_effective_values()
{
    Editing editing;
    editing.nibrc().serve("set scrolloff=7\n");
    static_cast<void>(editing.controller().apply(app::ReadNibrc{}));
    static_cast<void>(run_ex(editing.controller(), "set ignorecase"));
    const auto &written = editing.settings().written();
    expect(editing.settings().writes() == 1 && written.has_value() &&
               written.value().scrolloff == 7 && written.value().ignorecase,
           "a later :set writes the effective values, the layered ones included");
}
} // namespace

void verify_nibrc_startup_contracts()
{
    verify_absent_file();
    verify_skipped_lines();
    verify_single_error_text();
    verify_behaviour_values();
    verify_tab_stop_value();
    verify_window_values();
    verify_unread_files();
    verify_window_memory_line();
    verify_cr_only_file();
    verify_notice_kept_in_history();
    verify_signal_keeps_walk();
    verify_language_line();
    verify_later_save_writes_effective_values();
}
} // namespace nenenib::tests
