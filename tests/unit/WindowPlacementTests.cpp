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
#include "WindowFit.hpp"
#include "WindowMemory.hpp"
#include "WindowPlacement.hpp"
#include "WindowPlacementFailure.hpp"

#include <array>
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
                         windows},
        core::Distribution::unpackaged);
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
} // namespace

void verify_window_placement_contracts()
{
    verify_fit_basics();
    verify_fit_edges();
    verify_fit_screens();
    verify_start_reads_once();
    verify_close_records();
    verify_switching();
}
} // namespace nenenib::tests
