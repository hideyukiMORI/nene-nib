// 起動画面を放置したときの遊びの演出（ADR 0203 の段 1・#2205）。
// --idle-play-gate: 始めない条件の畳み方・放置の数え方・経過 → frame・種（core の純関数）。
// --idle-play-scene: B「ペン先が走る」と入口の純関数（同じ引数は同じ絵・格子の中・上限・濃くなりと
// 戻り・全角・幅 0 の字）。
// --idle-play: controller の数え・始め・止め（使う人の操作は止めて今の道へ流す・合図は止めない・
// タイマーの頼みは場面が変わったときだけ・動きの合図の番号・設定でオフ）。
#include "AutosaveTick.hpp"
#include "BeginFind.hpp"
#include "CaretMotion.hpp"
#include "CaretMotionTick.hpp"
#include "CommandText.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorDelivery.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorIntent.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FirstFramePresented.hpp"
#include "IdlePlay.hpp"
#include "IdlePlayGate.hpp"
#include "IdlePlayGrid.hpp"
#include "IdlePlayKind.hpp"
#include "IdlePlayLine.hpp"
#include "IdlePlayScene.hpp"
#include "IdlePlayScenes.hpp"
#include "IdlePlayTick.hpp"
#include "IdlePlayTimer.hpp"
#include "IdlePlayView.hpp"
#include "IdleSurroundings.hpp"
#include "IdleTint.hpp"
#include "IdleWait.hpp"
#include "IdleWatch.hpp"
#include "InsertText.hpp"
#include "IntegerHash.hpp"
#include "MoveCaret.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenContextMenu.hpp"
#include "OpenSettings.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "TestSupport.hpp"
#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "WorkCompleted.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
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

// ---- --idle-play-scene ----

constexpr std::array<core::IdlePlayLine, 3> lines{{
    {"NeNe Nib", {}},
    {"notes.md", {}},
    {"日本語.txt", {}},
}};
constexpr core::IdlePlayGrid wide_grid{80, 24};

[[nodiscard]] bool same_scene(const core::IdlePlayScene &left, const core::IdlePlayScene &right)
{
    if (left.glyphs.size() != right.glyphs.size() || left.strokes.size() != right.strokes.size() ||
        left.nib.has_value() != right.nib.has_value() || left.veil != right.veil)
    {
        return false;
    }
    for (std::size_t index = 0; index < left.glyphs.size(); ++index)
    {
        const auto &a = left.glyphs.at(index);
        const auto &b = right.glyphs.at(index);
        if (a.text != b.text || a.at.x != b.at.x || a.at.y != b.at.y || a.opacity != b.opacity)
        {
            return false;
        }
    }
    return true;
}

// 字と線が格子の中にあり、上限を越えない。
[[nodiscard]] bool inside(const core::IdlePlayScene &scene, core::IdlePlayGrid grid)
{
    const std::int32_t right = std::int32_t{grid.columns} * 256;
    const std::int32_t bottom = std::int32_t{grid.rows} * 256;
    if (scene.glyphs.size() > std::size_t{grid.columns} * std::size_t{grid.rows} ||
        scene.strokes.size() > core::idle_play_stroke_limit)
    {
        return false;
    }
    for (const auto &glyph : scene.glyphs)
    {
        if (glyph.at.x < 0 || glyph.at.x >= right || glyph.at.y < 0 || glyph.at.y >= bottom ||
            glyph.tint != core::IdleTint::text)
        {
            return false;
        }
    }
    for (const auto &stroke : scene.strokes)
    {
        if (stroke.from.x < 0 || stroke.to.x > right || stroke.from.y > bottom ||
            stroke.from.x > stroke.to.x || stroke.tint != core::IdleTint::accent)
        {
            return false;
        }
    }
    return true;
}

void verify_pen_bounds()
{
    for (const auto grid : {wide_grid, core::IdlePlayGrid{6, 3}, core::IdlePlayGrid{1, 1}})
    {
        bool ok = true;
        bool drew = false;
        for (std::uint32_t frame = 0; frame < 3'000; frame += 7)
        {
            const auto scene = core::idle_pen_scene(0xC0FFEEU, frame, grid, lines);
            ok = ok && inside(scene, grid);
            drew = drew || (!scene.glyphs.empty() && !scene.strokes.empty());
        }
        expect(ok, "the pen scene stays inside the grid and under its limits");
        expect(drew || grid.columns < 2, "the pen scene writes glyphs and strokes");
    }
    expect(core::idle_pen_scene(1, 100, {0, 24}, lines).glyphs.empty() &&
               core::idle_pen_scene(1, 100, wide_grid, {}).glyphs.empty(),
           "an empty grid or no lines draws nothing");
}

void verify_pen_motion()
{
    const auto first = core::idle_pen_scene(7, 0, wide_grid, lines);
    expect(first.glyphs.empty() && first.nib.has_value() && first.nib.value().opacity == 0,
           "the first frame has only the arriving nib, still transparent");
    // 飛んで来た後は書き始め、ペン先は線の頭に乗る。
    const auto writing = core::idle_pen_scene(7, 40, wide_grid, lines);
    expect(writing.nib.has_value() && writing.nib.value().opacity == 255 &&
               writing.strokes.size() == 1 &&
               writing.nib.value().at.x == writing.strokes.front().to.x,
           "while writing the nib rides on the stroke's head");
    expect(same_scene(core::idle_pen_scene(7, 500, wide_grid, lines),
                      core::idle_pen_scene(7, 500, wide_grid, lines)),
           "the same seed and frame draw the same scene");
    expect(!same_scene(core::idle_pen_scene(7, 500, wide_grid, lines),
                       core::idle_pen_scene(8, 500, wide_grid, lines)),
           "another seed draws another scene");
}

// 字を書いた順につないだ文字列（1 行だけの絵）。
[[nodiscard]] std::string joined(const core::IdlePlayScene &scene)
{
    std::string text;
    for (const auto &glyph : scene.glyphs)
    {
        text += glyph.text;
    }
    return text;
}

// 1 行だけの絵（frame 60 は飛んで来て 8 字までを書いた所）。
[[nodiscard]] core::IdlePlayScene written(std::string_view text)
{
    const std::array<core::IdlePlayLine, 1> line{{{text, {}}}};
    return core::idle_pen_scene(3, 60, wide_grid, line);
}

// 全角は 2 升進み、幅 0 の字は前の字に付いて升を取らない（Vim の 1 文字・ADR 0203 の 2026-12-07 の
// 追補）。NFD の名前（macOS から来たファイル）と絵文字の並びの字を落とさない。
void verify_pen_cells()
{
    const auto scene = written("日本");
    expect(scene.glyphs.size() == 2 && scene.glyphs.at(1).at.x - scene.glyphs.at(0).at.x == 512,
           "a wide character takes two cells");
    const auto marks = written("e\xCC\x81x");
    expect(marks.glyphs.size() == 2 && marks.glyphs.at(0).text == "e\xCC\x81" &&
               marks.glyphs.at(1).text == "x" &&
               marks.glyphs.at(1).at.x - marks.glyphs.at(0).at.x == 256,
           "a combining mark goes with the character before it and takes no cell");
    // NFD の「データ.txt」（テ ＋ U+3099 の濁点）。
    constexpr std::string_view nfd = "\xE3\x83\x86\xE3\x82\x99\xE3\x83\xBC\xE3\x82\xBF.txt";
    const auto data = written(nfd);
    expect(data.glyphs.size() == 7 && data.glyphs.at(0).text == "\xE3\x83\x86\xE3\x82\x99" &&
               data.glyphs.at(1).at.x - data.glyphs.at(0).at.x == 512 && joined(data) == nfd,
           "a decomposed voiced mark stays on its kana and nothing is dropped");
    // 異体字の選び（U+FE0F）は前の絵文字に付く。
    const auto heart = written("\xE2\x9D\xA4\xEF\xB8\x8Fx");
    expect(heart.glyphs.size() == 2 && heart.glyphs.at(0).text == "\xE2\x9D\xA4\xEF\xB8\x8F",
           "a variation selector goes with its emoji");
    // 家族の絵文字（ZWJ の並び）は Vim の 1 文字ずつ書き、どのバイトも落とさない。ZWJ（U+200D）は
    // 仮想桁の表で幅 0 ではなく表示できない字（Vim は <200d> と出す）なので、前に付かず 1
    // 字になる。
    constexpr std::string_view family =
        "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7";
    const auto people = written(family);
    expect(people.glyphs.size() == 5 && people.glyphs.at(0).text == "\xF0\x9F\x91\xA8" &&
               people.glyphs.at(1).text == "\xE2\x80\x8D" && joined(people) == family,
           "a zero width joiner is a character of its own as in Vim and nothing is dropped");
}

void verify_scene_fades()
{
    const core::IdlePlayView start{core::IdlePlayKind::pen, 7, 1, 0, std::nullopt};
    const auto none = core::idle_play_scene(start, wide_grid, lines);
    expect(none.veil == 0 && none.glyphs.empty() && !none.nib.has_value(),
           "the first frame is fully transparent");
    auto shown = start;
    shown.frame = 200;
    const auto full = core::idle_play_scene(shown, wide_grid, lines);
    expect(full.veil == (255 * core::idle_play_veil_percent) / 100 && !full.glyphs.empty(),
           "after the fade the veil is the provisional 75 percent");
    auto half = start;
    half.frame = 30;
    const auto rising = core::idle_play_scene(half, wide_grid, lines);
    expect(rising.veil > 0 && rising.veil < full.veil, "the veil rises during the first second");
    auto leaving = shown;
    leaving.left_frame = 200;
    leaving.frame = 204;
    const auto going = core::idle_play_scene(leaving, wide_grid, lines);
    expect(going.veil > 0 && going.veil < full.veil, "the veil falls after the stop");
    leaving.frame = 200 + core::idle_play_leave_frames;
    const auto gone = core::idle_play_scene(leaving, wide_grid, lines);
    expect(gone.veil == 0 && gone.glyphs.empty() && gone.strokes.empty() && !gone.nib.has_value(),
           "about 0.15 seconds after the stop nothing is left");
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

// 起動画面で intents を流してから静かな合図を 11 回送り、演出が始まったか。
[[nodiscard]] bool plays_after(std::initializer_list<app::EditorIntent> intents)
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::FirstFramePresented{});
    for (const auto &intent : intents)
    {
        static_cast<void>(controller.apply(intent));
    }
    reach(controller);
    return controller.idle_play_running();
}

// 数える場面でない所では始まらない（ADR 0203 の決定 3・§9 の受け入れの筋・レビュー m5）。比べの
// 相手（何もしない・Vim の NORMAL・面を閉じた後）が始まることも確かめ、否定の行が空振りでないことを
// 縛る。
void verify_not_grounds()
{
    expect(plays_after({}) && plays_after({app::SelectEditMode{core::EditMode::vim}}),
           "the untouched start screen plays in the ordinary and the Vim mode");
    expect(!plays_after({app::SplitPane{core::SplitLayout::vertical}}) &&
               !plays_after({app::SplitPane{core::SplitLayout::horizontal}}),
           "a split body does not play");
    expect(!plays_after({app::OpenSettings{}}), "the settings face does not play");
    expect(!plays_after({app::OpenContextMenu{40, 40, std::nullopt}}),
           "the right-click menu does not play");
    expect(!plays_after({app::SelectEditMode{core::EditMode::vim},
                         app::VimKeyPress{core::VimKey{core::VimCharacter{U':'}}}}),
           "the : input line does not play");
    expect(!plays_after({app::SelectEditMode{core::EditMode::vim},
                         app::VimKeyPress{core::VimKey{core::VimCharacter{U'/'}}}}),
           "the / search line does not play");
    expect(!plays_after({app::BeginFind{}}), "the search line of the ordinary mode does not play");
    for (const std::string_view mark : {"", "#", "@", "/", ":", "?"})
    {
        expect(!plays_after({app::OpenCommandPalette{}, app::CommandText{std::string{mark}}}),
               "the Ctrl+P face does not play under any mark");
    }
}

// 濃さは始まりの 1 秒で増えるだけで、20 frame より短い周期で折り返さない（決定 4 の明滅）。
void verify_no_flashing()
{
    bool rising = true;
    std::uint8_t last = 0;
    for (std::uint32_t frame = 0; frame <= 120; ++frame)
    {
        const auto scene = core::idle_play_scene(
            core::IdlePlayView{core::IdlePlayKind::pen, 9, 1, frame, std::nullopt}, wide_grid,
            lines);
        rising = rising && scene.veil >= last;
        last = scene.veil;
    }
    expect(rising, "the veil only rises while the play goes on");
    constexpr std::array<core::IdlePlayLine, 1> title{{{"NeNe Nib", {}}}};
    bool titled = true;
    for (std::uint32_t frame = 0; frame < 600; frame += 11)
    {
        for (const auto &glyph : core::idle_pen_scene(4, frame, wide_grid, title).glyphs)
        {
            titled =
                titled && std::string_view{"NeNe Nib"}.find(glyph.text) != std::string_view::npos;
        }
    }
    expect(titled, "with an empty list only the title is written");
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

void verify_idle_play_scene_scope()
{
    verify_pen_bounds();
    verify_pen_motion();
    verify_pen_cells();
    verify_scene_fades();
    verify_no_flashing();
}

void verify_idle_play_scope()
{
    verify_timer_requests();
    verify_start_and_signal();
    verify_key_stops_and_passes();
    verify_ticks_stop();
    verify_grounds_and_keys();
    verify_not_grounds();
    verify_feature_off();
}
} // namespace nenenib::tests
