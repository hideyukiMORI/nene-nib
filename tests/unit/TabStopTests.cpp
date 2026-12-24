// scope `--tab-stop`（#2463・D185 D186・ADR 0034 / 0045 / 0196 の 2026-12-24 の追補）。Tab の幅
// 'tabstop' と字下げの文書ごとの層（`:set` `:setlocal` `:setglobal`）、値の持ち越し（編集・undo・
// タブ・分割の枠・読み直し・保存・自動退避）、境の幅（1・16・17・9999）での折り返し・格子・
// ミニマップ・インデントガイドを確かめる。Vim の鍵の答えの正本は fixture（`ts-`）で、ここは Nib の
// 層と表示の値を見る。
#include "AutosaveTick.hpp"
#include "CaretMotion.hpp"
#include "Column.hpp"
#include "DisplayForm.hpp"
#include "DisplayText.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "GridRowView.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentGuides.hpp"
#include "IndentOverride.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "LineView.hpp"
#include "Minimap.hpp"
#include "MinimapFrame.hpp"
#include "MinimapRows.hpp"
#include "MoveCaret.hpp"
#include "Offset.hpp"
#include "OpenDocument.hpp"
#include "PaneFrame.hpp"
#include "PointText.hpp"
#include "PointerClicks.hpp"
#include "ReloadDocument.hpp"
#include "SaveDocument.hpp"
#include "Scopes.hpp"
#include "SelectDisplay.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "SettingsFailure.hpp"
#include "SettingsIssue.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "SwitchTab.hpp"
#include "TabStop.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "TextViewGeometry.hpp"
#include "VimIndent.hpp"
#include "VimTestSupport.hpp"
#include "VirtualColumn.hpp"
#include "VisibleLines.hpp"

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
namespace app = nenenib::application;
namespace core = nenenib::core;
using core::TabStop;

constexpr std::string_view first_path = "C:\\work\\first.txt";
constexpr std::string_view second_path = "C:\\work\\second.txt";
// 1 升 10 画素（ScriptedTextLayouts）で 8 升の幅。
constexpr core::TextViewGeometry eight_cells{85, 20, 96};

[[nodiscard]] TabStop stop_of(std::size_t columns)
{
    return TabStop::of(columns).value_or(TabStop::standard());
}

[[nodiscard]] core::FilePath path_of(std::string_view path)
{
    return core::FilePath::parse(path).value();
}

[[nodiscard]] std::string said(app::EditorController &controller, std::string text)
{
    const auto frame = run_ex(controller, std::move(text));
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string{};
}

// 今の文書に効く Tab の幅（本文が持つ値）。
[[nodiscard]] std::size_t width_of(app::EditorController &controller)
{
    return controller.text().tab_stop().columns();
}

// 保存した設定の Tab の幅（書いていなければ 0）。
[[nodiscard]] std::size_t saved_width(Editing &editing)
{
    const auto written = editing.settings().written();
    return written.has_value() ? written.value().indent.tab_stop.columns() : 0;
}

// 2 つのファイルを Vim のモードで開く（操作中は second・帯は first が 0 番目）。
void open_pair(Editing &editing)
{
    editing.files().hold_at(std::string(first_path), Bytes{std::string("\tone\n")});
    editing.files().hold_at(std::string(second_path), Bytes{std::string("\ttwo\n")});
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10, eight_cells});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    applied(controller, app::OpenDocument{path_of(first_path)});
    applied(controller, app::OpenDocument{path_of(second_path)});
}

// 値の型と、層を決める純関数。
void verify_tab_stop_value()
{
    expect(!TabStop::of(0).has_value() && !TabStop::of(10000).has_value() &&
               TabStop::of(1).has_value() && TabStop::of(9999).has_value() &&
               TabStop::standard().columns() == 8,
           "a tab width is 1 to 9999 and 8 unless changed");
    expect(stop_of(4).advance(0) == 4 && stop_of(4).advance(3) == 1 && stop_of(4).advance(4) == 4 &&
               stop_of(9999).advance(1) == 9998 && stop_of(1).advance(7) == 1,
           "a tab reaches the next multiple of the width");
    const core::VimIndent standard{.shift_width = 2, .expand_tab = true};
    core::IndentOverride local;
    expect(core::indent_for(standard, local) == standard, "without overrides the setting applies");
    local.tab_stop = stop_of(3);
    local.expand_tab = false;
    const auto mixed = core::indent_for(standard, local);
    expect(mixed.tab_stop == stop_of(3) && !mixed.expand_tab && mixed.shift_width == 2,
           "an override replaces only its own item");
    core::IndentOverride change;
    change.tab_stop = stop_of(5);
    expect(core::overridden_with(local, change).tab_stop == stop_of(5) &&
               core::overridden_with(local, change).expand_tab == std::optional{false} &&
               !core::override_released(local, change).tab_stop.has_value() &&
               core::override_released(local, change).expand_tab == std::optional{false},
           "placing and releasing touch only the items of the change");
}

// 桁は本文の幅で数え、編集しても幅は変わらない。
void verify_text_columns()
{
    const auto text = buffer_of("a\tb\xE3\x81\x82\tc");
    const auto four = text.with_tab_stop(stop_of(4));
    expect(core::virtual_columns_before(text, core::Offset{2}) == 8 &&
               core::virtual_columns_before(four, core::Offset{2}) == 4 &&
               core::virtual_columns_before(four, core::Offset{7}) == 8 &&
               core::line_virtual_width(four, core::LineNumber{1}) == 9,
           "columns follow the width of the text, wide characters included");
    const auto edited = four.replaced(core::Offset{0}, core::Offset{1}, "xyz");
    expect(edited.tab_stop() == stop_of(4) &&
               core::virtual_columns_before(edited, core::Offset{4}) == 4,
           "an edit keeps the width");
}

// `:set` は既定を 1 回保存し、`:setlocal` は保存せず今の文書だけ、`:setglobal` は既定だけ。
void verify_layers()
{
    Editing editing;
    open_pair(editing);
    auto &controller = editing.controller();
    const auto writes = editing.settings().writes();
    expect(said(controller, "set ts=4") == "tabstop=4" && width_of(controller) == 4 &&
               editing.settings().writes() == writes + 1 && saved_width(editing) == 4,
           ":set ts= changes and saves the default");
    expect(said(controller, "setlocal ts=3") == "tabstop=3" && width_of(controller) == 3 &&
               editing.settings().writes() == writes + 1,
           ":setlocal ts= changes this document and saves nothing");
    expect(said(controller, "set ts?") == "tabstop=3" &&
               said(controller, "setlocal ts?") == "tabstop=3" &&
               said(controller, "setglobal ts?") == "tabstop=4",
           "the questions answer the layer they name");
    applied(controller, app::SwitchTab{0});
    expect(width_of(controller) == 4, "another document follows the default");
    static_cast<void>(run_ex(controller, "setglobal ts=6"));
    expect(width_of(controller) == 6 && saved_width(editing) == 6,
           ":setglobal ts= changes the default, and a document without its own value follows");
    applied(controller, app::SwitchTab{1});
    expect(width_of(controller) == 3, "the document with its own value keeps it");
    static_cast<void>(run_ex(controller, "setlocal ts<"));
    expect(width_of(controller) == 6, ":setlocal ts< copies the default");
    static_cast<void>(run_ex(controller, "setlocal ts=3"));
    static_cast<void>(run_ex(controller, "set ts=5"));
    expect(width_of(controller) == 5 && said(controller, "setlocal ts?") == "tabstop=5",
           ":set ts= also takes this document's own value off");
}

// 字下げのほかの 3 つも同じ層。書き方の組み合わせは今の文書の値から計算する。
void verify_other_layers()
{
    Editing editing;
    open_pair(editing);
    auto &controller = editing.controller();
    const auto writes = editing.settings().writes();
    static_cast<void>(run_ex(controller, "setlocal sw=2 et sts=-1"));
    expect(said(controller, "set sw? et? sts?") == "shiftwidth=2 expandtab=on softtabstop=-1" &&
               said(controller, "setglobal sw? et? sts?") ==
                   "shiftwidth=8 expandtab=off softtabstop=0" &&
               editing.settings().writes() == writes,
           ":setlocal places shiftwidth, expandtab and softtabstop without saving");
    vim_normal(controller, "gg>>");
    expect(whole_vim_body(controller) == "          two\n",
           ">> uses the document's shiftwidth and expandtab");
    static_cast<void>(run_ex(controller, "setlocal sw+=1 et!"));
    expect(said(controller, "set sw? et?") == "shiftwidth=3 expandtab=off",
           "+= and ! read the document's value");
    applied(controller, app::SwitchTab{0});
    expect(said(controller, "set sw? et? sts?") == "shiftwidth=8 expandtab=off softtabstop=0",
           "another document keeps the defaults");
}

// 断り方と、断った後の値（Vim 9.1 の実測・D:/NeNeNib/temp/2463/vim/out.txt）。
void verify_refusals()
{
    Editing editing;
    open_pair(editing);
    auto &controller = editing.controller();
    for (const std::string_view text : {"set ts=0", "set ts=-1", "set ts=10000", "set ts-=9"})
    {
        static_cast<void>(run_ex(controller, "set ts=4"));
        static_cast<void>(run_ex(controller, std::string(text)));
        expect(width_of(controller) == 8, "an out of range tabstop is refused and leaves 8");
    }
    static_cast<void>(run_ex(controller, "set ts=4"));
    static_cast<void>(run_ex(controller, "set ts=x"));
    expect(width_of(controller) == 4, "a tabstop that is not a number changes nothing");
    static_cast<void>(run_ex(controller, "setlocal ts=0"));
    expect(width_of(controller) == 8 && said(controller, "setglobal ts?") == "tabstop=4",
           "a refused :setlocal leaves 8 in this document only");
    static_cast<void>(run_ex(controller, "setlocal ts<"));
    static_cast<void>(run_ex(controller, "set sw=-1"));
    expect(said(controller, "set sw?") == "shiftwidth=4", "a refused sw takes the tab width");
}

// 保存できない `:set ts=` は既定も今の文書の値も変えない。
void verify_unsaved_setting()
{
    Editing editing;
    open_pair(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "setlocal ts=3"));
    editing.settings().fail(app::SettingsIssue{app::SettingsFailure::unwritable});
    static_cast<void>(run_ex(controller, "set ts=5"));
    expect(width_of(controller) == 3 && said(controller, "setglobal ts?") == "tabstop=8",
           "a :set ts= that cannot be saved keeps both values");
}

// もう 1 つの枠の 1 行目の文字組みに渡る Tab の幅（枠が無ければ 0）。
[[nodiscard]] std::size_t other_width(const app::EditorFrame &frame)
{
    const auto *other =
        frame.other.has_value() ? std::get_if<app::PaneFrame>(&frame.other.value()) : nullptr;
    return other == nullptr || other->lines.empty() ? 0 : other->lines.front().tab_stop.columns();
}

// 編集・undo・タブの往復・分割の枠・保存・読み直し・自動退避で、文書の値を持ち越す。
void verify_kept()
{
    Editing editing;
    open_pair(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "setlocal ts=3"));
    vim_normal(controller, "xu<C-r>u");
    expect(width_of(controller) == 3, "edits, undo and redo keep the document's tab width");
    applied(controller, app::SplitPane{core::SplitLayout::vertical});
    applied(controller, app::SwitchTab{0});
    const auto frame = controller.frame();
    expect(frame.lines.front().tab_stop.columns() == 8 && other_width(frame) == 3,
           "two panes draw each document at its own tab width");
    static_cast<void>(run_ex(controller, "set ts=5"));
    expect(controller.frame().lines.front().tab_stop.columns() == 5 &&
               other_width(controller.frame()) == 3,
           "a new default reaches the pane that follows it only");
    applied(controller, app::SplitPane{core::SplitLayout::none});
    applied(controller, app::SwitchTab{1});
    vim_normal(controller, "x");
    applied(controller, app::AutosaveTick{});
    expect(width_of(controller) == 3, "an autosave keeps the document's tab width");
    applied(controller, app::SaveDocument{path_of(second_path), core::TextEncoding::utf8});
    expect(width_of(controller) == 3, "a save keeps the document's tab width");
    editing.files().hold_at(std::string(second_path), Bytes{std::string("\toutside\n")});
    applied(controller, app::ReloadDocument{});
    expect(controller.text().text() == "\toutside\n" && width_of(controller) == 3,
           "a reload keeps the document's tab width");
}

// 隠れているタブも既定の変更に従う（切り替えの前に幅がそろっている）。
void verify_parked_follow()
{
    Editing editing;
    open_pair(editing);
    auto &controller = editing.controller();
    static_cast<void>(run_ex(controller, "set ts=2"));
    applied(controller, app::SwitchTab{0});
    expect(width_of(controller) == 2 && controller.frame().lines.front().tab_stop.columns() == 2,
           "a parked document follows the new default");
    applied(controller, app::SelectEditMode{core::EditMode::ordinary});
    expect(width_of(controller) == 2, "the ordinary mode uses the same width (D186)");
}

// 1 行目が占める画面行の数。
[[nodiscard]] std::size_t rows_at(std::size_t columns, std::string text, core::DisplayForm form)
{
    Editing editing;
    auto &controller = editing.controller();
    editing.files().hold_at(std::string(first_path), Bytes{std::move(text)});
    applied(controller, app::VisibleLines{4, eight_cells});
    applied(controller, app::OpenDocument{path_of(first_path)});
    static_cast<void>(run_ex(controller, "set ts=" + std::to_string(columns)));
    const auto frame = controller.apply_frame(app::SelectDisplay{form});
    if (form == core::DisplayForm::grid)
    {
        std::size_t rows = 0;
        for (const app::GridRowView &row : frame.grid)
        {
            rows += row.number == core::LineNumber{1} ? 1U : 0U;
        }
        return rows;
    }
    return frame.lines.empty() ? 0 : frame.lines.front().screen_rows;
}

// 境の幅で、折り返しと格子の画面行の数（1 画面行 8 升・見えるのは 4 行）。
void verify_boundary_rows()
{
    using Row = std::pair<std::size_t, std::size_t>;
    for (const auto &[columns, rows] : std::array<Row, 4>{{{1, 1}, {8, 2}, {16, 3}, {17, 3}}})
    {
        expect(rows_at(columns, "a\tb", core::DisplayForm::text) == rows,
               "a wrapped line counts its rows at the tab width");
        expect(rows_at(columns, "a\tb", core::DisplayForm::grid) == rows,
               "the grid counts its rows at the tab width");
    }
    // 1250 は替え玉 ScriptedTextLayouts の数え方（10,000 升 ÷ 8 升）。本物の
    // DirectWrite の画面行の数を言うものではない。
    expect(
        rows_at(9999, "a\tb", core::DisplayForm::text) == 1250 &&
            rows_at(9999, "a\tb", core::DisplayForm::grid) == 5,
        "a tab of 9999 columns fills whole rows and only the visible ones and one more are made");
}

// 9999 桁の Tab の前後でキャレットが動き、行の終わりまで見える。
void verify_wide_caret()
{
    Editing editing;
    open_vim_document(editing, "a\tb\nabc");
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{4, eight_cells});
    static_cast<void>(run_ex(controller, "set ts=9999"));
    vim_normal(controller, "$");
    expect(caret_at(controller.frame(), 1, 3), "$ reaches the character after a huge tab");
    vim_normal(controller, "jk");
    expect(caret_at(controller.frame(), 1, 3), "j and k keep the wanted column at the line end");
    vim_normal(controller, "0llj");
    expect(caret_at(controller.frame(), 2, 3), "a short line stops at its last character");
}

// インデントガイドも文書の幅を読む。
void verify_faces()
{
    auto settings = core::feature_set(core::default_editor_settings(),
                                      core::EditorFeature::indent_guides, true);
    Editing editing(SettingsReading{std::move(settings)});
    auto &controller = editing.controller();
    editing.files().hold_at(std::string(first_path),
                            Bytes{std::string("\t\tc\n\td\na\n\tb\na\n\tb\na\n\tb\na\n\tb\na\n")});
    applied(controller, app::VisibleLines{10, core::TextViewGeometry{800, 20, 96}});
    applied(controller, app::OpenDocument{path_of(first_path)});
    for (const std::size_t columns : {1UL, 4UL, 16UL, 17UL, 9999UL})
    {
        const auto frame = run_ex(controller, "set ts=" + std::to_string(columns));
        const auto guides = frame.lines.front().indent_guides.value_or(app::IndentGuides{0, 0, 0});
        expect(guides.cells == columns * 2 && guides.step == columns,
               "indent guides count a tab level at the document's tab width");
    }
}

// 巨大な行では 1 バイトが 8 桁を超えて占められる（#2465 のレビュー A1）。通常モードの End と行末の
// 右のクリックは、Tab の幅に依らず行末に着く。
void verify_giant_line_end()
{
    std::string line;
    for (std::size_t index = 0; index < 2'500; ++index)
    {
        line += "1234567\t";
    }
    for (const std::size_t columns : {8UL, 100UL, 9999UL})
    {
        Editing editing;
        auto &controller = editing.controller();
        editing.files().hold_at(std::string(first_path), Bytes{line});
        applied(controller, app::VisibleLines{3, core::TextViewGeometry{400, 20, 96}});
        applied(controller, app::OpenDocument{path_of(first_path)});
        applied(controller, app::SelectDisplay{core::DisplayForm::text});
        static_cast<void>(run_ex(controller, "set ts=" + std::to_string(columns)));
        const auto ended = controller.apply_frame(
            app::MoveCaret{core::CaretMotion::line_end, core::SelectionAnchoring::collapse});
        expect(caret_at(ended, 1, line.size() + 1), "End reaches the end of a giant line of tabs");
        applied(controller,
                app::MoveCaret{core::CaretMotion::line_start, core::SelectionAnchoring::collapse});
        const auto clicked = controller.apply_frame(app::PointText{
            1.0e9F, 0, core::SelectionAnchoring::collapse, app::PointerClicks::single});
        expect(caret_at(clicked, 1, line.size() + 1),
               "a click right of a giant line of tabs reaches its end");
    }
}

// 幅だけを変えても、ミニマップの窓の行は新しい幅で作り直される（覚えの鍵 MinimapSource.stop）。
void verify_minimap_follows_width()
{
    auto settings =
        core::feature_set(core::default_editor_settings(), core::EditorFeature::minimap, true);
    Editing editing(SettingsReading{std::move(settings)});
    auto &controller = editing.controller();
    editing.files().hold_at(std::string(first_path), Bytes{std::string("\tx\n")});
    applied(controller, app::VisibleLines{10, core::TextViewGeometry{800, 20, 96}});
    applied(controller, app::OpenDocument{path_of(first_path)});
    const auto first_row = [](const app::EditorFrame &frame)
    {
        const auto rows = frame.minimap.has_value() ? frame.minimap.value().rows : nullptr;
        return rows != nullptr && !rows->rows.empty() ? rows->rows.front() : core::MinimapRow{};
    };
    expect(first_row(controller.frame()) == core::minimap_row("\tx", {}, stop_of(8)),
           "the minimap starts at the width 8");
    expect(first_row(run_ex(controller, "set ts=3")) == core::minimap_row("\tx", {}, stop_of(3)),
           "changing only the tab width rebuilds the minimap rows");
}
} // namespace

void verify_tab_stop_scope()
{
    verify_tab_stop_value();
    verify_text_columns();
    verify_layers();
    verify_other_layers();
    verify_refusals();
    verify_unsaved_setting();
    verify_kept();
    verify_parked_follow();
    verify_boundary_rows();
    verify_wide_caret();
    verify_faces();
    verify_giant_line_end();
    verify_minimap_follows_width();
}
} // namespace nenenib::tests
