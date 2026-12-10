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
#include "InsertText.hpp"
#include "LayoutRect.hpp"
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
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "VisibleLines.hpp"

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
    expect(core::width_of(seven.gutter) == 64 && core::width_of(eight.gutter) == 72,
           "each digit past six widens the gutter by 8 DIP");
    const auto padding = six.content.left - six.gutter.right;
    expect(seven.content.left - seven.gutter.right == padding &&
               eight.content.left - eight.gutter.right == padding,
           "the body starts the same padding after the wider gutter");
    expect(eight.line_height == six.line_height && eight.visible_lines == six.visible_lines &&
               eight.content.right == six.content.right,
           "the digits change only the gutter and the body's left edge");
    expect(core::width_of(core::body_layout_in(band, 120, font, 8).gutter) ==
               core::to_pixels(72, 120),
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

[[nodiscard]] std::optional<core::LayoutRect>
content_of(const std::optional<core::BodyLayout> &pane)
{
    return pane.transform([](const core::BodyLayout &body) { return body.content; });
}

void verify_pane_gutters()
{
    const auto font = core::default_font_size();
    const auto one =
        core::pane_layouts(client, 96, font, core::PaneSplit{core::SplitLayout::none, {}, {7, 6}});
    expect(core::width_of(one.first.gutter) == 64 && !one.second.has_value(),
           "one pane takes the first side's digits");
    const auto two = core::pane_layouts(client, 96, font,
                                        core::PaneSplit{core::SplitLayout::vertical, {}, {6, 8}});
    expect(two.second.has_value() && core::width_of(two.first.gutter) == 56 &&
               core::width_of(two.second.value().gutter) == 72,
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

// 窓の当たり（pane_split）と描画（frame の gutters）が同じ桁で、欄の幅と本文の原点が合う。
[[nodiscard]] bool drawn_as_hit(app::EditorController &controller, PaneGutters expected)
{
    const auto frame = controller.frame();
    const auto font = frame.settings.font_size;
    const auto hit = core::pane_layouts(client, 96, font, controller.pane_split());
    const auto drawn = core::pane_layouts(
        client, 96, font, core::PaneSplit{frame.layout, frame.share, frame.gutters});
    return controller.pane_split().gutters == expected && frame.gutters == expected &&
           hit.first.gutter == drawn.first.gutter && hit.first.content == drawn.first.content &&
           content_of(hit.second) == content_of(drawn.second);
}

void verify_document_gutters()
{
    Editing editing;
    // 999,999 行と 10,000,000 行（改行だけの本文・行を歩かずに行数だけ大きい）。
    editing.files().hold_at("C:\\work\\six.txt", Bytes{std::string(999'998, '\n')});
    editing.files().hold_at("C:\\work\\eight.txt", Bytes{std::string(9'999'999, '\n')});
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    applied(controller, app::OpenDocument{work_path("six")});
    expect(drawn_as_hit(controller, PaneGutters{6, 6}), "999,999 lines keep the six-digit gutter");
    applied(controller, app::InsertText{"\n"});
    expect(drawn_as_hit(controller, PaneGutters{7, 6}),
           "the 1,000,000th line widens the gutter to seven digits");
    const auto font = controller.frame().settings.font_size;
    const auto seven = core::pane_layouts(client, 96, font, controller.pane_split()).first;
    expect(core::width_of(seven.gutter) == 64 && seven.content.left == seven.gutter.right + 8,
           "the seven-digit body starts after the wider gutter");
    applied(controller, app::OpenDocument{work_path("eight")});
    expect(drawn_as_hit(controller, PaneGutters{8, 6}), "10,000,000 lines take eight digits");
    applied(controller, app::SplitPane{core::SplitLayout::vertical});
    expect(drawn_as_hit(controller, PaneGutters{8, 8}),
           "both panes of the same document take its digits");
    applied(controller, app::NewTab{});
    expect(drawn_as_hit(controller, PaneGutters{6, 8}),
           "a short document beside the eight-digit pane keeps six digits on its side");
    applied(controller, app::SwitchPane{});
    expect(drawn_as_hit(controller, PaneGutters{6, 8}),
           "the digits stay with the panes' positions when the other pane operates");
}
} // namespace

void verify_gutter_width_scope()
{
    verify_gutter_digits();
    verify_gutter_widths();
    verify_pane_gutters();
    verify_document_gutters();
}
} // namespace nenenib::tests
