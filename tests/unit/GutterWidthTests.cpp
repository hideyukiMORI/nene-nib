// scope `--body-layout` の行番号の欄の幅（#1936）。桁の純関数 gutter_digits の境、欄の幅の
// body_layout_in と枠の配置 pane_layouts の桁、controller の pane_split と frame の gutters が
// 同じ値で、7 桁・8 桁の文書の欄の幅と本文の原点が合う契約。
#include "BodyLayout.hpp"
#include "DevicePixels.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "FontSize.hpp"
#include "GutterDigits.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InsertText.hpp"
#include "LayoutRect.hpp"
#include "LineView.hpp"
#include "NewTab.hpp"
#include "OpenDocument.hpp"
#include "PaneGutters.hpp"
#include "PaneLayouts.hpp"
#include "PaneSplit.hpp"
#include "Scopes.hpp"
#include "ScriptedFiles.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "SwitchPane.hpp"
#include "TestSupport.hpp"
#include "TextViewGeometry.hpp"
#include "VisibleLines.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;
using core::PaneGutters;

constexpr core::LayoutRect band{0, 40, 640, 332};
constexpr core::LayoutRect client{0, 0, 1200, 800};

void verify_gutter_digits()
{
    expect(core::gutter_digits(0) == 6 && core::gutter_digits(1) == 6 &&
               core::gutter_digits(9) == 6 && core::gutter_digits(10) == 6,
           "short documents keep the six-digit gutter");
    expect(core::gutter_digits(99'999) == 6 && core::gutter_digits(100'000) == 6 &&
               core::gutter_digits(999'999) == 6,
           "up to 999,999 lines the gutter keeps six digits");
    expect(core::gutter_digits(1'000'000) == 7 && core::gutter_digits(9'999'999) == 7,
           "seven-digit line counts take seven digits");
    expect(core::gutter_digits(10'000'000) == 8 && core::gutter_digits(16'777'216) == 8,
           "eight-digit line counts take eight digits");
    expect(core::gutter_digits(std::numeric_limits<std::size_t>::max()) == 20,
           "the largest line count takes its twenty digits");
}

void verify_gutter_widths()
{
    const auto font = core::default_font_size();
    const auto six = core::body_layout_in(band, 96, font, 6);
    const auto today = core::body_layout(640, 360, 96, font);
    expect(six.gutter == today.gutter && six.content == today.content &&
               core::width_of(six.gutter) == 56,
           "six digits keep the 56 DIP gutter of body_layout");
    expect(core::body_layout_in(band, 96, font, 1).gutter == six.gutter,
           "fewer digits than six never narrow the gutter");
    const auto seven = core::body_layout_in(band, 96, font, 7);
    const auto eight = core::body_layout_in(band, 96, font, 8);
    expect(core::width_of(seven.gutter) == 66 && core::width_of(eight.gutter) == 76,
           "each digit past six widens the gutter by 10 DIP");
    const auto padding = six.content.left - six.gutter.right;
    expect(seven.content.left - seven.gutter.right == padding &&
               eight.content.left - eight.gutter.right == padding,
           "the body starts the same padding after the wider gutter");
    expect(eight.line_height == six.line_height && eight.visible_lines == six.visible_lines &&
               eight.content.right == six.content.right,
           "the digits change only the gutter and the body's left edge");
    expect(core::width_of(core::body_layout_in(band, 120, font, 8).gutter) ==
               core::to_pixels(76, 120),
           "the wider gutter scales with the DPI");
    const auto large = core::FontSize::from_points(40).value();
    expect(core::width_of(core::body_layout_in(band, 96, large, 8).gutter) >
               core::width_of(core::body_layout_in(band, 96, large, 6).gutter),
           "the wider gutter follows the font size");
}

[[nodiscard]] std::optional<core::LayoutRect> band_of(const std::optional<core::BodyLayout> &pane)
{
    return pane.transform([](const core::BodyLayout &body) { return body.band; });
}

void verify_pane_gutters()
{
    const auto font = core::default_font_size();
    const auto one =
        core::pane_layouts(client, 96, font, core::PaneSplit{core::SplitLayout::none, {}, {7, 6}});
    expect(core::width_of(one.first.gutter) == 66 && !one.second.has_value(),
           "one pane takes the first side's digits");
    const auto two = core::pane_layouts(client, 96, font,
                                        core::PaneSplit{core::SplitLayout::vertical, {}, {6, 8}});
    expect(two.second.has_value() && core::width_of(two.first.gutter) == 56 &&
               core::width_of(two.second.value().gutter) == 76,
           "each pane takes its own digits");
    const auto even =
        core::pane_layouts(client, 96, font, core::PaneSplit{core::SplitLayout::vertical});
    expect(even.first.band == two.first.band && band_of(even.second).has_value() &&
               band_of(even.second) == band_of(two.second),
           "the digits do not move the divider");
}

[[nodiscard]] core::FilePath work_path(std::string_view name)
{
    return core::FilePath::parse("C:\\work\\" + std::string(name) + ".txt").value();
}

// 窓が送る本文の寸法（EditorWindow::body_view と同じ形・1 枠）。幅は pane_split の桁で引いた
// 配置の本文の幅。
[[nodiscard]] app::VisibleLines window_view(const app::EditorController &controller)
{
    const auto body =
        core::pane_layouts(client, 96, core::default_font_size(), controller.pane_split()).first;
    return app::VisibleLines{
        body.visible_lines,
        core::TextViewGeometry{core::width_of(body.content), body.line_height, 96}};
}

// 描く所（renderer）が frame の値で引く本文の幅。
[[nodiscard]] std::int32_t drawn_width(const app::EditorFrame &frame)
{
    return core::width_of(
        core::pane_layouts(client, 96, frame.settings.font_size,
                           core::PaneSplit{frame.layout, frame.share, frame.gutters})
            .first.content);
}

// 113 升の長い行の画面行の数（ScriptedTextLayouts は 1 升 10 画素・6 桁の本文 1136 画素に 113 升・
// 7 桁の 1126 画素に 112 升）。
[[nodiscard]] std::size_t long_rows(const app::EditorFrame &frame)
{
    const auto found = std::ranges::find_if(frame.lines, [](const app::LineView &line)
                                            { return line.text.size() == 113; });
    return found == frame.lines.end() ? 0 : found->screen_rows;
}

// 桁が変わったかを窓は pane_split の値の比べ（pane_arrangement）で知り、本文の寸法を送り直す
// （follow_split）。比べが変わる・送り直した幅で折り返す・描く幅が送った幅と同じ、を縛る。
void verify_resent_width(app::EditorController &controller, PaneGutters expected, std::size_t rows,
                         const char *description)
{
    const auto sent = window_view(controller);
    applied(controller, sent);
    const auto frame = controller.frame();
    expect(controller.pane_split().gutters == expected && frame.gutters == expected &&
               drawn_width(frame) == sent.geometry.width && long_rows(frame) == rows,
           description);
}

// 999,999 行（1 行目が 113 升）の文書で、Enter で 7 桁・undo で 6 桁に戻る。
void verify_digits_follow_edits()
{
    Editing editing;
    editing.files().hold_at("C:\\work\\six.txt",
                            Bytes{std::string(113, 'x') + std::string(999'998, '\n')});
    auto &controller = editing.controller();
    applied(controller, window_view(controller));
    applied(controller, app::OpenDocument{work_path("six")});
    verify_resent_width(controller, PaneGutters{6, 6}, 1,
                        "999,999 lines keep the six-digit gutter and its width");
    const auto six = controller.pane_split();
    applied(controller, app::InsertText{"\n"});
    expect(!(controller.pane_split() == six),
           "the 1,000,000th line changes the arrangement the window compares");
    verify_resent_width(controller, PaneGutters{7, 6}, 2,
                        "the resent seven-digit width wraps the long line and is the drawn width");
    const auto seven = controller.pane_split();
    applied(controller, app::HistoryAction{core::HistoryDirection::undo});
    expect(!(controller.pane_split() == seven), "undo back to 999,999 lines changes it again");
    verify_resent_width(controller, PaneGutters{6, 6}, 1,
                        "undo returns to the six-digit gutter and its width");
    applied(controller, app::InsertText{"\n"});
    applied(controller, app::SplitPane{core::SplitLayout::vertical});
    expect(controller.pane_split().gutters == PaneGutters{7, 7} &&
               controller.frame().gutters == PaneGutters{7, 7},
           "both panes of the same document take its digits");
    applied(controller, app::NewTab{});
    expect(controller.pane_split().gutters == PaneGutters{6, 7} &&
               controller.frame().gutters == PaneGutters{6, 7},
           "a short document beside the seven-digit pane keeps six digits on its side");
    applied(controller, app::SwitchPane{});
    expect(controller.pane_split().gutters == PaneGutters{6, 7} &&
               controller.frame().gutters == PaneGutters{6, 7},
           "the digits stay with the panes' positions when the other pane operates");
}
} // namespace

void verify_gutter_width_scope()
{
    verify_gutter_digits();
    verify_gutter_widths();
    verify_pane_gutters();
    verify_digits_follow_edits();
}
} // namespace nenenib::tests
