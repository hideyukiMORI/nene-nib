// 起動画面を放置したときの遊びの演出（ADR 0203 の段 1・#2205）。
// --idle-play-gate: 始めない条件の畳み方・放置の数え方・経過 → frame・種（core の純関数）。
// --idle-play: controller の数え・始め・止め（使う人の操作は止めて今の道へ流す・合図は止めない・
// タイマーの頼みは場面が変わったときだけ・動きの合図の番号・設定でオフ）。
#include "AutosaveTick.hpp"
#include "CaretMotion.hpp"
#include "CaretMotionTick.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorDelivery.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FirstFramePresented.hpp"
#include "IdlePlay.hpp"
#include "IdlePlayGate.hpp"
#include "IdlePlayKind.hpp"
#include "IdlePlayTick.hpp"
#include "IdlePlayTimer.hpp"
#include "IdlePlayView.hpp"
#include "IdleSurroundings.hpp"
#include "IdleWait.hpp"
#include "IdleWatch.hpp"
#include "InsertText.hpp"
#include "IntegerHash.hpp"
#include "MoveCaret.hpp"
#include "OpenCommandPalette.hpp"
#include "Scopes.hpp"
#include "SelectionAnchoring.hpp"
#include "TestSupport.hpp"
#include "WorkCompleted.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;

constexpr core::IdleSurroundings calm{};
constexpr std::uint32_t input = 5;

// ---- --idle-play-gate ----

void verify_gate_order()
{
    expect(core::idle_play_gate(calm, true, true) == core::IdlePlayGate::open,
           "a visible, animated window on AC power is open");
    expect(core::idle_play_gate({true, true, true}, false, false) == core::IdlePlayGate::hidden,
           "a hidden window is hidden before every other condition");
    expect(core::idle_play_gate({true, true, true}, true, false) == core::IdlePlayGate::still,
           "animation off comes before the surroundings");
    expect(core::idle_play_gate({true, true, true}, true, true) == core::IdlePlayGate::remote,
           "a remote session comes before full screen and battery");
    expect(core::idle_play_gate({true, true, false}, true, true) == core::IdlePlayGate::fullscreen,
           "a full screen app comes before battery");
    expect(core::idle_play_gate({true, false, false}, true, true) == core::IdlePlayGate::battery,
           "battery alone closes the gate");
}

void verify_wait_counting()
{
    core::IdleWait wait{};
    auto step = core::idle_wait_followed(wait, {input, core::IdlePlayGate::open, true});
    expect(step.wait.input == input && step.wait.quiet == 0 && !step.reached,
           "a new input number starts the count from zero");
    for (std::uint16_t tick = 1; tick < core::idle_play_quiet_ticks; ++tick)
    {
        step = core::idle_wait_followed(step.wait, {input, core::IdlePlayGate::open, true});
        expect(step.wait.quiet == tick && !step.reached, "fewer than 10 quiet checks do not reach");
    }
    step = core::idle_wait_followed(step.wait, {input, core::IdlePlayGate::open, true});
    expect(step.reached && step.wait.quiet == core::idle_play_quiet_ticks,
           "the 10th unchanged check reaches the wait");
    const auto kept = core::idle_wait_followed(step.wait, {input, core::IdlePlayGate::open, true});
    expect(kept.reached && kept.wait.quiet == core::idle_play_quiet_ticks,
           "the count stays at its top after reaching");
    expect(core::idle_wait_followed(step.wait, {input + 1, core::IdlePlayGate::open, true})
                   .wait.quiet == 0,
           "a changed input number starts over");
    expect(core::idle_wait_followed(step.wait, {input, core::IdlePlayGate::battery, true})
                   .wait.quiet == 0,
           "a closed gate starts over");
    expect(
        core::idle_wait_followed(step.wait, {input, core::IdlePlayGate::open, false}).wait.quiet ==
            0,
        "off the start screen the count starts over");
    static_assert(core::idle_play_quiet_ticks * core::idle_play_tick_seconds ==
                  core::idle_play_wait_seconds);
}

void verify_frame_and_seed()
{
    expect(core::idle_play_frame(0) == 0 && core::idle_play_frame(16) == 0 &&
               core::idle_play_frame(17) == 1 && core::idle_play_frame(1'000) == 60,
           "elapsed milliseconds map to 60 frames per second");
    expect(core::idle_play_frame(0xFFFF'FFFFU) == 257'698'037U,
           "the frame number does not overflow on a long elapsed span");
    expect(core::mixed32(0) == 0 && core::mixed32(1) == 0x6889'90C0U &&
               core::mixed32(0x1234'5678U) == 0xF5E7'1C96U,
           "mixed32 is the lowbias32 mix");
    expect(core::idle_play_seed(input, 1) != core::idle_play_seed(input, 2),
           "each run of the same input gets another seed");
}

// ---- --idle-play ----

[[nodiscard]] app::IdlePlayTick tick_of(std::uint32_t number,
                                        core::IdlePlayGate gate = core::IdlePlayGate::open)
{
    return app::IdlePlayTick{number, gate};
}

// 起動画面を出して、放置の数えを 10 回まで進める（演出が始まる）。
void reach(app::EditorController &controller)
{
    for (std::uint16_t tick = 0; tick <= core::idle_play_quiet_ticks; ++tick)
    {
        static_cast<void>(controller.apply(tick_of(input)));
    }
}

void verify_timer_requests()
{
    Editing editing;
    auto &controller = editing.controller();
    const auto presented = controller.apply(app::FirstFramePresented{});
    expect(presented.idle_play_timer == std::optional{app::IdlePlayTimer::start},
           "the start screen appearing asks for the idle timer");
    const auto again = controller.apply(tick_of(input));
    expect(!again.idle_play_timer.has_value() && !again.repaint,
           "a tick that changes nothing asks no timer and no repaint");
    const auto typed = controller.apply(app::InsertText{"a"});
    expect(typed.idle_play_timer == std::optional{app::IdlePlayTimer::stop},
           "leaving the start screen stops the idle timer");
}

void verify_start_and_signal()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::FirstFramePresented{});
    for (std::uint16_t tick = 0; tick < core::idle_play_quiet_ticks; ++tick)
    {
        static_cast<void>(controller.apply(tick_of(input)));
    }
    expect(!controller.frame().idle_play.has_value() && !controller.idle_play_running(),
           "nine quiet checks after the first do not start the play");
    const auto started = controller.apply(tick_of(input));
    const auto view = controller.frame().idle_play;
    expect(started.repaint && view.has_value() && controller.idle_play_running() &&
               view.value().kind == core::IdlePlayKind::pen && view.value().frame == 0 &&
               !view.value().left_frame.has_value(),
           "the tenth quiet check starts the pen play");
    const auto serial = view.value_or(core::IdlePlayView{}).serial;
    applied(controller, app::CaretMotionTick{{}, {}, {serial, 1'000}});
    expect(controller.frame().idle_play.value_or(core::IdlePlayView{}).frame == 60,
           "the motion signal carries the elapsed milliseconds of the play");
    applied(controller, app::CaretMotionTick{{}, {}, {serial + 1, 5'000}});
    expect(controller.frame().idle_play.value_or(core::IdlePlayView{}).frame == 60,
           "a motion signal of another run is ignored");
    static_cast<void>(controller.apply(tick_of(input)));
    expect(!controller.frame().idle_play.value_or(core::IdlePlayView{}).left_frame.has_value(),
           "a further quiet tick is a signal and does not stop the play");
}

void verify_key_stops_and_passes()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::FirstFramePresented{});
    reach(controller);
    const auto serial = controller.frame().idle_play.value_or(core::IdlePlayView{}).serial;
    applied(controller, app::CaretMotionTick{{}, {}, {serial, 1'000}});
    const auto before = controller.frame().start_screen.value_or(app::StartScreenView{}).selected;
    applied(controller,
            app::MoveCaret{core::CaretMotion::next_line, core::SelectionAnchoring::collapse});
    const auto frame = controller.frame();
    expect(frame.idle_play.has_value() &&
               frame.idle_play.value().left_frame == std::optional<std::uint32_t>{60},
           "a key stops the play at the current frame");
    expect(frame.start_screen.has_value() && frame.start_screen.value().selected != before,
           "the key still moves the start screen selection");
    applied(controller, app::CaretMotionTick{{}, {}, {serial, 1'100}});
    expect(controller.idle_play_running(), "the return takes about 0.15 seconds");
    applied(controller, app::CaretMotionTick{{}, {}, {serial, 1'150}});
    expect(!controller.idle_play_running() && !controller.frame().idle_play.has_value(),
           "after the return the play is gone");
    for (std::uint16_t tick = 0; tick < core::idle_play_quiet_ticks; ++tick)
    {
        static_cast<void>(controller.apply(tick_of(input)));
    }
    expect(!controller.idle_play_running(), "after a stop the count starts over from zero");
    static_cast<void>(controller.apply(tick_of(input)));
    expect(controller.idle_play_running() &&
               controller.frame().idle_play.value_or(core::IdlePlayView{}).serial == serial + 1,
           "five more quiet minutes start a new run with a new serial");
}

void verify_ticks_stop()
{
    Editing moved;
    applied(moved.controller(), app::FirstFramePresented{});
    reach(moved.controller());
    static_cast<void>(moved.controller().apply(tick_of(input + 1)));
    expect(
        moved.controller().frame().idle_play.value_or(core::IdlePlayView{}).left_frame.has_value(),
        "a changed input number (the mouse moved) starts the return");
    Editing battery;
    applied(battery.controller(), app::FirstFramePresented{});
    reach(battery.controller());
    static_cast<void>(battery.controller().apply(tick_of(input, core::IdlePlayGate::battery)));
    expect(!battery.controller().idle_play_running(),
           "a closed gate (battery) removes the play at once");
    Editing hidden;
    applied(hidden.controller(), app::FirstFramePresented{});
    reach(hidden.controller());
    static_cast<void>(hidden.controller().apply(tick_of(input, core::IdlePlayGate::hidden)));
    expect(!hidden.controller().idle_play_running(), "a hidden window removes the play at once");
    Editing left;
    applied(left.controller(), app::FirstFramePresented{});
    reach(left.controller());
    const auto typed = left.controller().apply(app::InsertText{"a"});
    expect(!left.controller().idle_play_running() &&
               typed.idle_play_timer == std::optional{app::IdlePlayTimer::stop},
           "leaving the start screen removes the play and stops the timer");
}

// 本文の在るタブ・Ctrl+P の面では頼みを立てず、始まらない。合図（WorkCompleted・AutosaveTick）は
// 止めない。止めた字は無題の文書に入る。
void verify_grounds_and_keys()
{
    Editing written;
    applied(written.controller(), app::InsertText{"a"});
    const auto touched = written.controller().apply(app::FirstFramePresented{});
    reach(written.controller());
    expect(!touched.idle_play_timer.has_value() && !written.controller().idle_play_running(),
           "a tab with text asks no timer and never plays");
    Editing palette;
    applied(palette.controller(), app::FirstFramePresented{});
    const auto opened = palette.controller().apply(app::OpenCommandPalette{});
    reach(palette.controller());
    expect(opened.idle_play_timer == std::optional{app::IdlePlayTimer::stop} &&
               !palette.controller().idle_play_running(),
           "the Ctrl+P face stops the timer and the play does not start under it");
    Editing signals;
    applied(signals.controller(), app::FirstFramePresented{});
    reach(signals.controller());
    applied(signals.controller(), app::WorkCompleted{});
    applied(signals.controller(), app::AutosaveTick{});
    expect(!signals.controller()
                .frame()
                .idle_play.value_or(core::IdlePlayView{})
                .left_frame.has_value(),
           "WorkCompleted and AutosaveTick do not stop the play");
    applied(signals.controller(), app::InsertText{"x"});
    const auto typed = signals.controller().frame();
    expect(!typed.lines.empty() && typed.lines.front().text == "x" &&
               !typed.start_screen.has_value(),
           "a character that stops the play goes into the untitled document");
}

void verify_feature_off()
{
    expect(
        core::feature_cost(core::EditorFeature::idle_play).default_on &&
            core::feature_enabled(core::default_editor_settings(), core::EditorFeature::idle_play),
        "idleplay is on by default");
    Editing editing(SettingsReading{std::optional<core::EditorSettings>{core::feature_set(
        core::default_editor_settings(), core::EditorFeature::idle_play, false)}});
    auto &controller = editing.controller();
    const auto presented = controller.apply(app::FirstFramePresented{});
    reach(controller);
    expect(!presented.idle_play_timer.has_value() && !controller.idle_play_running(),
           "with idleplay off the start screen asks no timer and never plays");
}
} // namespace

void verify_idle_play_gate_scope()
{
    verify_gate_order();
    verify_wait_counting();
    verify_frame_and_seed();
}

void verify_idle_play_scope()
{
    verify_timer_requests();
    verify_start_and_signal();
    verify_key_stops_and_passes();
    verify_ticks_stop();
    verify_grounds_and_keys();
    verify_feature_off();
}
} // namespace nenenib::tests
