// 窓の位置と大きさ（#2108・ADR 0199）。判定 window_fit の全部の分岐と、controller の読み書き
// （起動の 1 回・閉じるとき・`:set restorewindow`・操作の一覧）。--session が呼ぶ。
#include "DefaultWindow.hpp"
#include "Distribution.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorPorts.hpp"
#include "EndSession.hpp"
#include "FittedWindow.hpp"
#include "LayoutRect.hpp"
#include "Scopes.hpp"
#include "ScreenArea.hpp"
#include "ScriptedWindowPlacement.hpp"
#include "SessionEnd.hpp"
#include "TestSupport.hpp"
#include "ToggleRestoreWindow.hpp"
#include "TypingSoundMaterial.hpp"
#include "WindowFit.hpp"
#include "WindowMemory.hpp"
#include "WindowPlacement.hpp"
#include "WindowPlacementFailure.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <variant>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;

constexpr core::ScreenArea primary{core::LayoutRect{0, 0, 1920, 1040}, 96};
constexpr core::ScreenArea right_screen{core::LayoutRect{1920, 0, 3840, 1040}, 96};
constexpr core::ScreenArea left_screen{core::LayoutRect{-1920, 0, 0, 1040}, 96};
constexpr core::WindowPlacement middle{200, 100, 800, 600, 96, false};

[[nodiscard]] core::WindowFit fit_on(const core::WindowPlacement &placement,
                                     std::span<const core::ScreenArea> screens)
{
    return core::window_fit(placement, screens);
}

[[nodiscard]] bool is_default(const core::WindowFit &fit, bool maximized)
{
    return std::holds_alternative<core::DefaultWindow>(fit) &&
           std::get<core::DefaultWindow>(fit).maximized == maximized;
}

[[nodiscard]] bool is_fitted(const core::WindowFit &fit, const core::LayoutRect &bounds,
                             std::uint32_t dpi)
{
    return std::holds_alternative<core::FittedWindow>(fit) &&
           std::get<core::FittedWindow>(fit).bounds == bounds &&
           std::get<core::FittedWindow>(fit).dpi == dpi;
}

void verify_fit_basics()
{
    const std::array screens{primary};
    expect(is_default(core::window_fit(std::nullopt, screens), false),
           "window_fit: no record (or not remembering) opens at the default");
    expect(is_default(fit_on({0, 0, 0, 600, 96, true}, screens), false),
           "window_fit: a zero width is not a record and is not maximized");
    expect(is_default(fit_on({0, 0, 800, 600, 0, false}, screens), false),
           "window_fit: a zero DPI is not a record");
    expect(is_fitted(fit_on(middle, screens), {200, 100, 1000, 700}, 96),
           "window_fit: a record inside the work area is kept as it is");
    auto maximized = middle;
    maximized.maximized = true;
    const auto zoomed = fit_on(maximized, screens);
    expect(std::holds_alternative<core::FittedWindow>(zoomed) &&
               std::get<core::FittedWindow>(zoomed).maximized,
           "window_fit: the maximized record keeps its normal place and shows maximized");
    expect(is_default(fit_on({5000, 100, 800, 600, 96, true}, screens), true),
           "window_fit: a record off every screen opens at the default and keeps maximized");
    expect(is_default(core::window_fit(middle, std::span<const core::ScreenArea>{}), false),
           "window_fit: no screens at all opens at the default");
}

void verify_fit_edges()
{
    const std::array screens{primary};
    expect(is_default(fit_on({200, -1, 800, 600, 96, false}, screens), false),
           "window_fit: the title band above the top edge cannot be grabbed");
    expect(is_fitted(fit_on({200, 0, 800, 600, 96, false}, screens), {200, 0, 1000, 600}, 96),
           "window_fit: the band at the top edge is inside");
    expect(is_default(fit_on({200, 1001, 800, 600, 96, false}, screens), false),
           "window_fit: the band must fit above the bottom of the work area (40 DIP)");
    expect(
        is_fitted(fit_on({200, 1000, 800, 600, 96, false}, screens), {200, 1000, 1000, 1600}, 96),
        "window_fit: hanging below the screen while the band is grabbable is kept");
    expect(is_fitted(fit_on({1760, 100, 800, 600, 96, false}, screens), {1760, 100, 2560, 700}, 96),
           "window_fit: 160 DIP of the band on the screen is enough (sideways overhang kept)");
    expect(is_default(fit_on({1761, 100, 800, 600, 96, false}, screens), false),
           "window_fit: 159 px of the band is not enough");
    expect(is_fitted(fit_on({-640, 100, 800, 600, 96, false}, screens), {-640, 100, 160, 700}, 96),
           "window_fit: the left overhang with 160 px left is kept");
    expect(is_default(fit_on({200, 100, 359, 600, 96, false}, screens), false),
           "window_fit: narrower than the minimum window is the default");
    expect(is_default(fit_on({200, 100, 800, 199, 96, false}, screens), false),
           "window_fit: lower than the minimum window is the default");
    expect(is_default(fit_on({0, 0, 1921, 600, 96, false}, screens), false),
           "window_fit: wider than the work area is the default");
}

void verify_fit_screens()
{
    const std::array two{primary, right_screen};
    expect(is_fitted(fit_on({1800, 100, 800, 600, 96, false}, two), {1800, 100, 2600, 700}, 96),
           "window_fit: across two screens the one holding the band decides");
    const std::array left{left_screen, primary};
    expect(is_fitted(fit_on({-1500, 50, 800, 600, 96, false}, left), {-1500, 50, -700, 650}, 96),
           "window_fit: a screen at negative coordinates is a screen");
    const std::array scaled{core::ScreenArea{core::LayoutRect{0, 0, 1920, 1040}, 96}};
    expect(is_fitted(fit_on({100, 100, 1500, 900, 144, false}, scaled), {100, 100, 1100, 700}, 96),
           "window_fit: a record from 144 DPI is scaled to the 96 DPI screen before the checks");
    const std::array high{core::ScreenArea{core::LayoutRect{0, 0, 3840, 2080}, 192}};
    expect(is_default(fit_on({100, 100, 350, 300, 96, false}, high), false),
           "window_fit: scaled to 192 DPI the width 700 px is below the minimum 720 px");
    expect(is_fitted(fit_on({100, 100, 400, 300, 96, false}, high), {100, 100, 900, 700}, 192),
           "window_fit: scaled to 192 DPI the size doubles");
}

// 最大化の記録の例外（ADR 0199 の 2026-12-06 の追補）。画面 B で最大化して閉じた後に B の作業領域が
// 小さくなった・拡大率が上がった・B が外れた。
void verify_fit_maximized_exception()
{
    constexpr core::WindowPlacement zoomed{2000, 100, 1800, 1000, 96, true};
    const std::array before{primary, right_screen};
    expect(is_fitted(fit_on(zoomed, before), {2000, 100, 3800, 1100}, 96),
           "window_fit: the maximized record on B keeps its normal place while it fits");
    const std::array smaller{primary, core::ScreenArea{core::LayoutRect{1920, 0, 3200, 720}, 96}};
    const auto shrunk = fit_on(zoomed, smaller);
    expect(is_fitted(shrunk, {2240, 180, 2880, 540}, 96) &&
               std::get<core::FittedWindow>(shrunk).maximized,
           "window_fit: B got smaller, so maximize on B with B's default normal place");
    const std::array scaled{primary, core::ScreenArea{core::LayoutRect{1920, 0, 3840, 1040}, 192}};
    const auto enlarged = fit_on(zoomed, scaled);
    expect(is_fitted(enlarged, {2240, 160, 3520, 880}, 192) &&
               std::get<core::FittedWindow>(enlarged).maximized,
           "window_fit: B's scale went up, so maximize on B with B's default at B's DPI");
    const std::array alone{primary};
    expect(is_default(fit_on(zoomed, alone), true),
           "window_fit: without B the maximized record opens maximized at the default");
    auto normal = zoomed;
    normal.maximized = false;
    expect(is_default(fit_on(normal, smaller), false),
           "window_fit: a normal record that no longer fits has no exception");
}

// 拡大率の違う 2 つの画面をまたいだ記録（#2207・hide の机の実測）。どちらの画面にも置けるので、
// DPI が記録と同じ画面を先に採り、無ければ記録の矩形が最も広く重なる画面。列の順によらない。
void verify_fit_straddled()
{
    constexpr core::ScreenArea screen_a{core::LayoutRect{0, 0, 3840, 2100}, 120};
    constexpr core::ScreenArea screen_b{core::LayoutRect{3840, 0, 7680, 2160}, 168};
    const std::array a_first{screen_a, screen_b};
    const std::array b_first{screen_b, screen_a};
    constexpr core::WindowPlacement mostly_a{3190, 80, 1000, 640, 120, false};
    expect(is_fitted(fit_on(mostly_a, a_first), {3190, 80, 4190, 720}, 120) &&
               is_fitted(fit_on(mostly_a, b_first), {3190, 80, 4190, 720}, 120),
           "window_fit: a 120 DPI record across A and B stays at A's scale in either order");
    constexpr core::WindowPlacement mostly_b{3490, 80, 1000, 640, 168, false};
    expect(is_fitted(fit_on(mostly_b, a_first), {3490, 80, 4490, 720}, 168) &&
               is_fitted(fit_on(mostly_b, b_first), {3490, 80, 4490, 720}, 168),
           "window_fit: a 168 DPI record across A and B stays at B's scale in either order");
    // 記録の DPI の画面が無い（A の拡大率を 144 から 120 に変えた、など）。記録の矩形が A に
    // 650 px・B に 350 px 掛かるので、列の順によらず A（レビュー m1・2026-12-07 の追補 3）。
    constexpr core::WindowPlacement elsewhere{3190, 80, 1000, 640, 144, false};
    expect(is_fitted(fit_on(elsewhere, a_first), {3190, 80, 4023, 613}, 120) &&
               is_fitted(fit_on(elsewhere, b_first), {3190, 80, 4023, 613}, 120),
           "window_fit: with no screen at the record's DPI the widest overlap decides (A)");
    constexpr core::WindowPlacement elsewhere_b{3490, 80, 1000, 640, 144, false};
    expect(is_fitted(fit_on(elsewhere_b, a_first), {3490, 80, 4656, 826}, 168) &&
               is_fitted(fit_on(elsewhere_b, b_first), {3490, 80, 4656, 826}, 168),
           "window_fit: with no screen at the record's DPI the widest overlap decides (B)");
    auto zoomed = mostly_a;
    zoomed.width = 100'000;
    zoomed.maximized = true;
    const auto maximized = fit_on(zoomed, b_first);
    expect(is_fitted(maximized, core::default_window_bounds(screen_a), 120) &&
               std::get<core::FittedWindow>(maximized).maximized,
           "window_fit: a maximized record that no longer fits picks the same-DPI screen too");
}

// 記録と同じ DPI の画面が 2 つあり、どちらにも帯が掛かる最大化の記録（大きさは収まらない）。
// 記録の矩形が最も広く重なる画面で最大化し、広さが同じなら列の順で先（2026-12-07 の追補 3）。
void verify_fit_same_dpi_overlap()
{
    const std::array left_first{primary, right_screen};
    const std::array right_first{right_screen, primary};
    constexpr core::WindowPlacement mostly_right{1700, 100, 800, 2000, 96, true};
    const auto on_right = fit_on(mostly_right, left_first);
    expect(is_fitted(on_right, core::default_window_bounds(right_screen), 96) &&
               std::get<core::FittedWindow>(on_right).maximized,
           "window_fit: two same-DPI screens, the second in the list overlaps more and wins");
    constexpr core::WindowPlacement mostly_left{1300, 100, 800, 2000, 96, true};
    expect(is_fitted(fit_on(mostly_left, right_first), core::default_window_bounds(primary), 96),
           "window_fit: the wider overlap wins in the other order too");
    constexpr core::WindowPlacement halves{1520, 100, 800, 2000, 96, true};
    expect(
        is_fitted(fit_on(halves, left_first), core::default_window_bounds(primary), 96) &&
            is_fitted(fit_on(halves, right_first), core::default_window_bounds(right_screen), 96),
        "window_fit: the same overlap on both screens falls back to the order of the list");
}

// 縦に並べた画面（主画面の上に負の y）と、帯が上下の画面の境に掛かる記録。
void verify_fit_stacked()
{
    const std::array stacked{primary, core::ScreenArea{core::LayoutRect{0, -1080, 1920, 0}, 96}};
    expect(
        is_fitted(fit_on({200, -1000, 800, 600, 96, false}, stacked), {200, -1000, 1000, -400}, 96),
        "window_fit: a screen above the primary (negative y) is a screen");
    expect(is_fitted(fit_on({200, -40, 800, 600, 96, false}, stacked), {200, -40, 1000, 560}, 96),
           "window_fit: the band at the bottom of the upper screen is kept (window hangs below)");
    expect(is_default(fit_on({200, -20, 800, 600, 96, false}, stacked), false),
           "window_fit: a band across the border of the two screens is on neither");
    expect(is_fitted(fit_on({200, 0, 800, 600, 96, false}, stacked), {200, 0, 1000, 600}, 96),
           "window_fit: the band at the top of the lower screen is kept");
}

// 欄の範囲の端（座標 ±1,000,000・大きさ 100,000・DPI 24 と 2,400）。
void verify_fit_extremes()
{
    const std::array screens{primary};
    expect(is_default(fit_on({1'000'000, 100, 800, 600, 96, true}, screens), true),
           "window_fit: x=1,000,000 is a record but off every screen");
    expect(is_default(fit_on({1'000'001, 100, 800, 600, 96, true}, screens), false),
           "window_fit: x beyond 1,000,000 is not a record");
    expect(is_default(fit_on({200, 100, 100'000, 600, 96, false}, screens), false),
           "window_fit: a width of 100,000 does not fit the work area");
    const auto huge = fit_on({200, 100, 100'000, 600, 96, true}, screens);
    expect(is_fitted(huge, {640, 340, 1280, 700}, 96) &&
               std::get<core::FittedWindow>(huge).maximized,
           "window_fit: a maximized record 100,000 wide maximizes on the screen holding its band");
    expect(is_default(fit_on({200, 100, 100'001, 600, 96, false}, screens), false),
           "window_fit: a width beyond 100,000 is not a record");
    expect(is_fitted(fit_on({200, 100, 200, 150, 24, false}, screens), {200, 100, 1000, 700}, 96),
           "window_fit: a record from 24 DPI is scaled up four times");
    expect(is_fitted(fit_on({200, 100, 20'000, 15'000, 2'400, false}, screens),
                     {200, 100, 1000, 700}, 96),
           "window_fit: a record from 2,400 DPI is scaled down without overflow");
    expect(is_default(fit_on({200, 100, 200, 150, 23, false}, screens), false) &&
               is_default(fit_on({200, 100, 800, 600, 2'401, false}, screens), false),
           "window_fit: a DPI outside 24 to 2,400 is not a record");
}

// 替え玉の window.v1 を持つ controller（ほかの port は editing のもの）。
[[nodiscard]] std::unique_ptr<app::EditorController>
controller_with(Editing &editing, ScriptedWindowPlacement &windows)
{
    return std::make_unique<app::EditorController>(
        app::EditorPorts{editing.appearance(),
                         editing.clipboard(),
                         editing.files(),
                         editing.code_pages(),
                         editing.settings(),
                         editing.themes(),
                         editing.session(),
                         editing.history(),
                         editing.folders(),
                         editing.bookmarks(),
                         editing.folder_bookmarks(),
                         editing.text_layouts(),
                         editing.autosave(),
                         editing.fonts(),
                         editing.bell(),
                         editing.markdown(),
                         editing.reads(),
                         editing.language_server(),
                         editing.wall_clock(),
                         editing.printer(),
                         editing.shell_registration(),
                         editing.images(),
                         editing.start_lists(),
                         editing.ui_language(),
                         editing.project_search(),
                         editing.previews(),
                         editing.reveal(),
                         editing.links(),
                         editing.language_roots(),
                         editing.language_server_search(),
                         windows,
                         editing.file_entries(),
                         editing.snippets(),
                         editing.stamps(),
                         editing.nibrc(),
                         editing.typing_sound()},
        core::Distribution::unpackaged, core::TypingSoundMaterial::included);
}

void verify_start_reads_once()
{
    Editing editing;
    expect(editing.window_placement().reads() == 1 && editing.window_placement().writes() == 0 &&
               !editing.controller().window_placement().has_value(),
           "the start reads window.v1 once and a missing file has no record");
    Editing remembered;
    ScriptedWindowPlacement windows{app::WindowMemory{true, middle}};
    const auto controller = controller_with(remembered, windows);
    expect(controller->window_placement() == std::optional{middle} && windows.reads() == 1,
           "a remembered record is handed to the window");
    ScriptedWindowPlacement off{app::WindowMemory{false, middle}};
    const auto quiet = controller_with(remembered, off);
    expect(!quiet->window_placement().has_value(),
           "not remembering hands no record (the record stays in the file)");
    ScriptedWindowPlacement broken{std::unexpected(app::WindowPlacementFailure::malformed)};
    const auto opened = controller_with(remembered, broken);
    expect(!opened->window_placement().has_value(),
           "a broken window.v1 does not stop the start and opens at the default");
}

void verify_close_records()
{
    Editing editing;
    ScriptedWindowPlacement windows{std::unexpected(app::WindowPlacementFailure::malformed)};
    const auto controller = controller_with(editing, windows);
    applied(*controller,
            app::EndSession{.reason = app::SessionEnd::window_closed, .placement = middle});
    expect(windows.written() == std::optional{app::WindowMemory{true, middle}},
           "closing writes the record (a broken file is written again in the right form)");
    ScriptedWindowPlacement off{app::WindowMemory{false, std::nullopt}};
    const auto quiet = controller_with(editing, off);
    applied(*quiet, app::EndSession{.reason = app::SessionEnd::window_closed, .placement = middle});
    expect(off.writes() == 0, "not remembering does not write when closing");
    ScriptedWindowPlacement kept{app::WindowMemory{true, middle}};
    const auto unknown = controller_with(editing, kept);
    applied(*unknown, app::EndSession{app::SessionEnd::window_closed});
    applied(*unknown, app::EndSession{.reason = app::SessionEnd::window_closed,
                                      .placement = core::WindowPlacement{0, 0, 0, 0, 96, false}});
    expect(kept.writes() == 0, "an unread or invalid placement keeps the old record");
    ScriptedWindowPlacement failing{app::WindowMemory{true, std::nullopt}};
    failing.fail(app::WindowPlacementFailure::unwritable);
    const auto unwritable = controller_with(editing, failing);
    applied(*unwritable,
            app::EndSession{.reason = app::SessionEnd::window_closed, .placement = middle});
    expect(failing.writes() == 1, "a failed write is tried once and does not stop the closing");
}

// 閉じるときは window.v1 を読み直し、その restore に従う（ほかの窓が切り替えた後）。
void verify_close_follows_file()
{
    Editing editing;
    ScriptedWindowPlacement turned_off{app::WindowMemory{true, std::nullopt}};
    const auto remembering = controller_with(editing, turned_off);
    turned_off.serve(app::WindowMemory{false, std::nullopt});
    applied(*remembering,
            app::EndSession{.reason = app::SessionEnd::window_closed, .placement = middle});
    expect(turned_off.writes() == 0,
           "closing does not write when another window turned remembering off");
    ScriptedWindowPlacement turned_on{app::WindowMemory{false, std::nullopt}};
    const auto forgetting = controller_with(editing, turned_on);
    turned_on.serve(app::WindowMemory{true, std::nullopt});
    applied(*forgetting,
            app::EndSession{.reason = app::SessionEnd::window_closed, .placement = middle});
    expect(turned_on.written() == std::optional{app::WindowMemory{true, middle}},
           "closing writes when another window turned remembering on");
}

// 反転と問いはファイルの今の値から（ADR 0199 の 2026-12-06 の追補）。値を置く形は読みを 1 回だけ。
void verify_switching_follows_file()
{
    Editing editing;
    ScriptedWindowPlacement windows{app::WindowMemory{true, middle}};
    const auto controller = controller_with(editing, windows);
    windows.serve(app::WindowMemory{false, middle});
    auto frame = run_ex(*controller, "set rsw?");
    expect(frame.command_message.has_value() &&
               frame.command_message.value().text() == "restorewindow=off" && windows.writes() == 0,
           ":set rsw? answers the value another window wrote");
    windows.serve(app::WindowMemory{false, middle});
    applied(*controller, app::ToggleRestoreWindow{});
    frame = controller->frame();
    expect(windows.written() == std::optional{app::WindowMemory{true, middle}} &&
               frame.command_message.has_value() &&
               frame.command_message.value().text() == "restorewindow=on",
           "the operation flips the value in the file, not the one read at the start");
    windows.serve(app::WindowMemory{false, middle});
    frame = run_ex(*controller, "set rsw!");
    expect(windows.written() == std::optional{app::WindowMemory{true, middle}},
           ":set rsw! flips the value in the file");
    const auto reads = windows.reads();
    frame = run_ex(*controller, "set norestorewindow");
    expect(windows.reads() == reads + 1 &&
               windows.written() == std::optional{app::WindowMemory{false, middle}},
           ":set norestorewindow reads once before writing (no second reading)");
}

void verify_switching()
{
    Editing editing;
    ScriptedWindowPlacement windows{app::WindowMemory{true, middle}};
    const auto controller = controller_with(editing, windows);
    auto frame = run_ex(*controller, "set norestorewindow");
    expect(windows.written() == std::optional{app::WindowMemory{false, middle}} &&
               !controller->window_placement().has_value(),
           ":set norestorewindow writes window.v1 at once and keeps the record");
    frame = run_ex(*controller, "set rsw?");
    expect(frame.command_message.has_value() &&
               frame.command_message.value().text() == "restorewindow=off",
           ":set rsw? answers the current value");
    frame = run_ex(*controller, "set rsw!");
    expect(windows.written() == std::optional{app::WindowMemory{true, middle}},
           ":set rsw! turns remembering on again");
    applied(*controller, app::ToggleRestoreWindow{});
    frame = controller->frame();
    expect(windows.written() == std::optional{app::WindowMemory{false, middle}} &&
               frame.command_message.has_value() &&
               frame.command_message.value().text() == "restorewindow=off",
           "the operation flips remembering like :set restorewindow!");
    windows.fail(app::WindowPlacementFailure::unwritable);
    applied(*controller, app::ToggleRestoreWindow{});
    frame = controller->frame();
    expect(frame.command_message.has_value() &&
               frame.command_message.value().text() != "restorewindow=on",
           "a failed write of the switch says so in one line");
}

// 全画面表示の窓の矩形はモニターの矩形とちょうど同じ（#2234・ADR 0199 の 2026-12-10 の追補の
// 決定 3）。主画面・左の負の座標の画面・作業領域より大きい物理の端・拡大率の違う画面で同じ。
// 全画面表示をやめるときの戻り先（#2234・ADR 0199 の 2026-12-10 の追補の決定 4）。起動と同じ
// window_fit
// の規則で、入る前の置き方が今の画面に置けるなら空（そのまま戻す）、置けなければ置き直す。
[[nodiscard]] bool same_fitted(const std::optional<core::FittedWindow> &answer,
                               const core::LayoutRect &bounds, std::uint32_t dpi, bool maximized)
{
    return answer.has_value() && answer.value().bounds == bounds && answer.value().dpi == dpi &&
           answer.value().maximized == maximized;
}

void verify_fullscreen_return()
{
    const core::ScreenArea laptop{core::LayoutRect{0, 0, 1920, 1040}, 96};
    const core::ScreenArea outside{core::LayoutRect{1920, 0, 4480, 1400}, 96};
    const std::array<core::ScreenArea, 2> both{laptop, outside};
    const std::array<core::ScreenArea, 1> laptop_only{laptop};
    const core::WindowPlacement on_outside{2100, 100, 1200, 800, 96, false};
    expect(!core::fullscreen_return(on_outside, both, outside).has_value() &&
               !core::fullscreen_return(core::WindowPlacement{100, 100, 800, 600, 96, true}, both,
                                        laptop)
                    .has_value(),
           "a window whose screen is still there goes back where it was (normal and maximized)");
    const auto centre = core::default_window_bounds(laptop);
    expect(same_fitted(core::fullscreen_return(on_outside, laptop_only, laptop), centre, 96, false),
           "a window whose monitor was unplugged comes back to the default place on its screen");
    expect(
        same_fitted(core::fullscreen_return(core::WindowPlacement{2100, 100, 1200, 800, 96, true},
                                            laptop_only, laptop),
                    centre, 96, true),
        "a maximized window whose monitor was unplugged comes back maximized on its screen");
    const core::ScreenArea smaller{core::LayoutRect{0, 0, 1024, 728}, 96};
    const std::array<core::ScreenArea, 1> smaller_only{smaller};
    expect(
        same_fitted(core::fullscreen_return(core::WindowPlacement{300, 200, 1200, 700, 96, false},
                                            smaller_only, smaller),
                    core::default_window_bounds(smaller), 96, false),
        "a window larger than the lowered resolution comes back to the default place");
    expect(
        same_fitted(core::fullscreen_return(core::WindowPlacement{100, 100, 1200, 900, 144, false},
                                            std::array<core::ScreenArea, 1>{laptop}, laptop),
                    core::LayoutRect{100, 100, 900, 700}, 96, false),
        "a window entered at another DPI comes back with the startup rule's scaled size");
}
} // namespace

void verify_window_placement_contracts()
{
    verify_fit_basics();
    verify_fit_edges();
    verify_fit_screens();
    verify_fit_maximized_exception();
    verify_fit_straddled();
    verify_fit_same_dpi_overlap();
    verify_fit_stacked();
    verify_fit_extremes();
    verify_start_reads_once();
    verify_close_records();
    verify_close_follows_file();
    verify_switching();
    verify_switching_follows_file();
    verify_fullscreen_return();
}
} // namespace nenenib::tests
