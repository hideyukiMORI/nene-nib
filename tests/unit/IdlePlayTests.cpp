// 起動画面を放置したときの遊びの演出（ADR 0203 の段 1・2・#2205）。
// --idle-play-gate: 始めない条件の畳み方・放置の数え方・経過 → frame・種・案の選び（core
// の純関数）。
// --idle-play-scene: B「ペン先が走る」と
// A「インクの雫」と入口の純関数（同じ引数は同じ絵・格子の中・ 上限・濃くなりと戻り・全角・幅 0
// の字・溜まった行の薄れ・格子の大きさ）。
// --idle-play: controller の数え・始め・止め（使う人の操作は止めて今の道へ流す・合図は止めない・
// タイマーの頼みは場面が変わったときだけ・動きの合図の番号・設定でオフ・オンの案から選ぶ）。
#include "AutosaveTick.hpp"
#include "BeginFind.hpp"
#include "CaretMotion.hpp"
#include "CaretMotionTick.hpp"
#include "CommandText.hpp"
#include "DecodeNoise.hpp"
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
#include "IdlePlayChoice.hpp"
#include "IdlePlayGate.hpp"
#include "IdlePlayGrid.hpp"
#include "IdlePlayKind.hpp"
#include "IdlePlayLine.hpp"
#include "IdlePlayParts.hpp"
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
#include "PointTitleBar.hpp"
#include "Scopes.hpp"
#include "ScriptedSettings.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "TabTipTick.hpp"
#include "TestSupport.hpp"
#include "TitleBarHit.hpp"
#include "TitleBarTarget.hpp"
#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimKeysChoice.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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

using Kinds = std::vector<core::IdlePlayKind>;

// 案ごとの名前を置いた設定（全体の idleplay はオンのまま）。
[[nodiscard]] core::EditorSettings kinds_set(bool ink, bool pen, bool unravel)
{
    auto settings = core::default_editor_settings();
    settings = core::feature_set(settings, core::EditorFeature::idle_play_ink, ink);
    settings = core::feature_set(settings, core::EditorFeature::idle_play_pen, pen);
    return core::feature_set(settings, core::EditorFeature::idle_play_unravel, unravel);
}

// オンの案の集合（段 2・決定 7.1 の甲）。段 3 で C も集合に入る。
void verify_kind_sets()
{
    expect(core::idle_play_kinds(core::default_editor_settings()) ==
               Kinds{core::IdlePlayKind::ink, core::IdlePlayKind::pen, core::IdlePlayKind::unravel},
           "by default A, B and C are on");
    expect(core::idle_play_kinds(kinds_set(false, true, true)) ==
                   Kinds{core::IdlePlayKind::pen, core::IdlePlayKind::unravel} &&
               core::idle_play_kinds(kinds_set(true, false, true)) ==
                   Kinds{core::IdlePlayKind::ink, core::IdlePlayKind::unravel} &&
               core::idle_play_kinds(kinds_set(true, true, false)) ==
                   Kinds{core::IdlePlayKind::ink, core::IdlePlayKind::pen},
           "turning a kind off leaves the others");
    expect(core::idle_play_kinds(kinds_set(false, false, false)).empty() &&
               !core::idle_play_any_kind(kinds_set(false, false, false)) &&
               core::idle_play_any_kind(core::default_editor_settings()),
           "all three off is the empty set");
    expect(core::idle_play_kinds(kinds_set(false, false, true)) ==
                   Kinds{core::IdlePlayKind::unravel} &&
               core::idle_play_any_kind(kinds_set(false, false, true)),
           "C alone is the set of C (its scene exists from stage 3)");
    expect(core::idle_play_feature(core::IdlePlayKind::ink) == core::EditorFeature::idle_play_ink &&
               core::idle_play_feature(core::IdlePlayKind::pen) ==
                   core::EditorFeature::idle_play_pen &&
               core::idle_play_feature(core::IdlePlayKind::unravel) ==
                   core::EditorFeature::idle_play_unravel,
           "each kind reads its own features= name");
}

// オンの案の集合 → 選ぶ案（1 つならその案・2 つ以上なら前と違う案・0 なら無い・種で決まる）。
void verify_kind_choice()
{
    const Kinds both{core::IdlePlayKind::ink, core::IdlePlayKind::pen};
    const Kinds pen{core::IdlePlayKind::pen};
    expect(!core::idle_play_kind_chosen({}, 3, std::nullopt).has_value(),
           "no kind on chooses nothing");
    expect(core::idle_play_kind_chosen(pen, 3, std::nullopt) == pen.front() &&
               core::idle_play_kind_chosen(pen, 3, core::IdlePlayKind::pen) == pen.front() &&
               core::idle_play_kind_chosen(pen, 4, core::IdlePlayKind::ink) == pen.front(),
           "one kind on is chosen every time, even after itself");
    expect(core::idle_play_kind_chosen(both, 3, core::IdlePlayKind::pen) ==
                   std::optional{core::IdlePlayKind::ink} &&
               core::idle_play_kind_chosen(both, 3, core::IdlePlayKind::ink) ==
                   std::optional{core::IdlePlayKind::pen},
           "with two kinds on the same kind does not come twice in a row");
    // 前の回が無いとき、種 0 は A・種 2 は B（mixed32(0) は 0・mixed32(2) は奇数）。
    expect(core::idle_play_kind_chosen(both, 0, std::nullopt) ==
                   std::optional{core::IdlePlayKind::ink} &&
               core::idle_play_kind_chosen(both, 2, std::nullopt) ==
                   std::optional{core::IdlePlayKind::pen},
           "another seed chooses another kind");
    bool same = true;
    for (std::uint32_t seed = 0; seed < 64; ++seed)
    {
        same = same && core::idle_play_kind_chosen(both, seed, std::nullopt) ==
                           core::idle_play_kind_chosen(both, seed, std::nullopt);
    }
    expect(same, "the same seed chooses the same kind");
}

void verify_three_kind_choice()
{
    // 3 つともオンなら、前の回の案を除いた 2 つから選び、種によって 3 つのどれもが出る。
    const Kinds all{core::IdlePlayKind::ink, core::IdlePlayKind::pen, core::IdlePlayKind::unravel};
    bool fresh = true;
    std::array<bool, 3> seen{};
    for (std::uint32_t seed = 0; seed < 64; ++seed)
    {
        for (const auto last : all)
        {
            const auto chosen = core::idle_play_kind_chosen(all, seed, last);
            fresh = fresh && chosen.has_value() && chosen != std::optional{last};
        }
        const auto first = core::idle_play_kind_chosen(all, seed, std::nullopt);
        if (first.has_value())
        {
            seen.at(static_cast<std::size_t>(first.value())) = true;
        }
    }
    expect(fresh && std::ranges::all_of(seen, [](bool shown) { return shown; }),
           "with three kinds on the last kind is never chosen again and every kind comes");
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

// ---- A「インクの雫」 ----

constexpr core::IdlePlayGrid tall_grid{120, 40};
// 80 × 24 の格子の A の形: 行の幅 44 升・左の余白 18 升・ペン先の行 2.2 行・底の行 22 行目。
constexpr std::int32_t ink_left = 18 * 256;
constexpr std::int32_t ink_top = 563;
constexpr std::int32_t ink_bottom = 22 * 256;

[[nodiscard]] bool point_in(core::IdlePoint point, core::IdlePlayGrid grid, bool edge)
{
    const std::int32_t right = std::int32_t{grid.columns} * 256;
    const std::int32_t bottom = std::int32_t{grid.rows} * 256;
    const bool before =
        edge ? point.x <= right && point.y <= bottom : point.x < right && point.y < bottom;
    return point.x >= 0 && point.y >= 0 && before;
}

// 字・尾と底の線・ペン先が格子の中にあり、上限を越えない（A のペン先は格子の外へ出ない）。
[[nodiscard]] bool ink_inside(const core::IdlePlayScene &scene, core::IdlePlayGrid grid)
{
    const bool glyphs = std::ranges::all_of(scene.glyphs, [grid](const core::IdleGlyph &glyph)
                                            { return point_in(glyph.at, grid, false); });
    const bool strokes = std::ranges::all_of(scene.strokes,
                                             [grid](const core::IdleStroke &stroke)
                                             {
                                                 return stroke.tint == core::IdleTint::accent &&
                                                        point_in(stroke.from, grid, true) &&
                                                        point_in(stroke.to, grid, true);
                                             });
    const bool nib = !scene.nib.has_value() || point_in(scene.nib.value().at, grid, true);
    return glyphs && strokes && nib &&
           scene.glyphs.size() <= std::size_t{grid.columns} * std::size_t{grid.rows} &&
           scene.strokes.size() <= core::idle_play_stroke_limit;
}

void verify_ink_bounds()
{
    for (const auto grid : {wide_grid, tall_grid, core::IdlePlayGrid{20, 8},
                            core::IdlePlayGrid{6, 3}, core::IdlePlayGrid{1, 1}})
    {
        bool ok = true;
        bool drew = false;
        for (std::uint32_t frame = 0; frame < 6'000; frame += 7)
        {
            const auto scene = core::idle_ink_scene(0xC0FFEEU, frame, grid, lines);
            ok = ok && ink_inside(scene, grid);
            drew = drew || (!scene.glyphs.empty() && scene.nib.has_value());
        }
        expect(ok, "the ink scene stays inside the grid and under its limits");
        expect(drew, "the ink scene draws drops and the nib");
    }
    // 10 時間（60 × 60 × 60 × 10 frame）たっても、名前の詰め方を割り算で畳んで同じに落ちる。
    const auto late = core::idle_ink_scene(0xC0FFEEU, 2'160'000, wide_grid, lines);
    expect(ink_inside(late, wide_grid) && !late.glyphs.empty() && late.nib.has_value(),
           "ten hours in the drops still fall inside the grid");
    constexpr std::array<core::IdlePlayLine, 1> blank{{{"", {}}}};
    expect(core::idle_ink_scene(1, 100, {0, 24}, lines).glyphs.empty() &&
               core::idle_ink_scene(1, 100, wide_grid, {}).glyphs.empty() &&
               !core::idle_ink_scene(1, 100, wide_grid, blank).nib.has_value(),
           "an empty grid, no lines or only empty names draw nothing");
}

// 始まり: ペン先が上の行の左の端で真下を向き、最初の雫がその下に生まれる。途中: 落ちている雫は
// accent で上に accent の尾、溜まると text に替わる。底の線は埋まった分だけ伸びる。
void verify_ink_motion()
{
    const auto first = core::idle_ink_scene(7, 0, wide_grid, lines);
    expect(first.nib.has_value() && first.nib.value().at.x == ink_left + 128 &&
               first.nib.value().at.y == ink_top && first.nib.value().heading.x == 0 &&
               first.nib.value().heading.y == 256 && first.nib.value().opacity == 255,
           "the nib starts at the left end of the top line and points down");
    expect(first.glyphs.size() == 1 && first.glyphs.front().text == "N" &&
               first.glyphs.front().tint == core::IdleTint::accent &&
               first.glyphs.front().at.x == ink_left && first.glyphs.front().at.y == ink_top,
           "the first drop is born under the nib");
    const auto falling = core::idle_ink_scene(7, 20, wide_grid, lines);
    const auto &drop = falling.glyphs.front();
    expect(drop.tint == core::IdleTint::accent && drop.at.y > ink_top && drop.at.y < ink_bottom &&
               std::ranges::any_of(
                   falling.strokes,
                   [&drop](const core::IdleStroke &stroke)
                   {
                       return stroke.from.x == drop.at.x + 128 && stroke.to.y == drop.at.y &&
                              stroke.from.y < stroke.to.y;
                   }),
           "a falling drop is accent with an accent trail above it");
    const auto landed = core::idle_ink_scene(7, 72, wide_grid, lines);
    expect(landed.glyphs.front().tint == core::IdleTint::text &&
               landed.glyphs.front().at.y == ink_bottom && landed.glyphs.front().opacity == 255,
           "a landed drop turns to text on the bottom row");
    const auto line = core::idle_ink_scene(7, 96, wide_grid, lines);
    expect(std::ranges::any_of(line.strokes,
                               [](const core::IdleStroke &stroke)
                               {
                                   return stroke.from.x == ink_left &&
                                          stroke.to.x == ink_left + 2'560 &&
                                          stroke.from.y == ink_bottom + 256 + 36;
                               }),
           "the bottom line grows by the landed drops of the current row");
    expect(same_scene(core::idle_ink_scene(7, 500, wide_grid, lines),
                      core::idle_ink_scene(7, 500, wide_grid, lines)),
           "the same seed and frame draw the same ink scene");
    expect(!same_scene(core::idle_ink_scene(7, 500, wide_grid, lines),
                       core::idle_ink_scene(8, 500, wide_grid, lines)),
           "another seed starts from another name");
}

// 溜まった行は上がるほど薄い（古い行から薄れる・底の行の上の行どうしで比べる）。
void verify_ink_rows_fade()
{
    const auto scene = core::idle_ink_scene(7, 3'000, wide_grid, lines);
    std::vector<std::pair<std::int32_t, std::uint8_t>> risen;
    for (const auto &glyph : scene.glyphs)
    {
        if (glyph.tint == core::IdleTint::text && glyph.at.y < ink_bottom)
        {
            risen.emplace_back(glyph.at.y, glyph.opacity);
        }
    }
    std::ranges::sort(risen);
    bool older_fainter = true;
    for (std::size_t index = 1; index < risen.size(); ++index)
    {
        const auto &[above, faint] = risen.at(index - 1);
        const auto &[below, strong] = risen.at(index);
        older_fainter = older_fainter && (above == below ? faint == strong : faint < strong);
    }
    const auto rows = std::ranges::unique(risen, {}, &std::pair<std::int32_t, std::uint8_t>::first);
    expect(older_fainter && risen.size() - rows.size() >= 3,
           "the gathered rows fade the higher (older) they are");
    expect(
        std::ranges::none_of(
            scene.glyphs, [](const core::IdleGlyph &glyph)
            { return glyph.tint == core::IdleTint::text && glyph.at.y < ink_bottom - (6 * 256); }),
        "rows that rose more than 5.5 rows are gone");
}

// 窓の大きさや DPI が替わると格子の大きさが替わり、同じ種と frame でも新しい格子の形で描く。
void verify_ink_grids()
{
    constexpr core::IdlePlayGrid narrow{30, 12};
    const auto wide = core::idle_ink_scene(7, 3'000, wide_grid, lines);
    const auto tall = core::idle_ink_scene(7, 3'000, tall_grid, lines);
    const auto small = core::idle_ink_scene(7, 3'000, narrow, lines);
    const auto within = [](const core::IdlePlayScene &scene, std::int32_t left, std::int32_t width)
    {
        return std::ranges::all_of(
            scene.glyphs, [left, width](const core::IdleGlyph &glyph)
            { return glyph.at.x >= left * 256 && glyph.at.x < (left + width) * 256; });
    };
    // 120 × 40 は幅 44 升・左 38 升・底 38 行目。30 × 12 は幅 26 升・左 2 升・底 10 行目。
    expect(within(wide, 18, 44) && within(tall, 38, 44) && within(small, 2, 26),
           "the row width and margin follow the grid");
    const auto on_bottom = [](const core::IdlePlayScene &scene, std::int32_t row)
    {
        return std::ranges::any_of(scene.glyphs, [row](const core::IdleGlyph &glyph)
                                   { return glyph.at.y == row * 256; });
    };
    expect(on_bottom(wide, 22) && on_bottom(tall, 38) && on_bottom(small, 10),
           "the drops gather on the row above the last one of each grid");
    expect(tall.nib.value_or(core::IdleNib{}).at.y == ink_top &&
               small.nib.value_or(core::IdleNib{}).at.y == ink_top && ink_inside(tall, tall_grid) &&
               ink_inside(small, narrow),
           "the nib keeps to the top line and everything stays inside");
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
    // A も同じ入口で濃くなり、止めた後に消える。
    const core::IdlePlayView ink{core::IdlePlayKind::ink, 7, 1, 0, std::nullopt};
    const auto ink_none = core::idle_play_scene(ink, wide_grid, lines);
    auto ink_shown = ink;
    ink_shown.frame = 200;
    const auto ink_full = core::idle_play_scene(ink_shown, wide_grid, lines);
    auto ink_left_view = ink_shown;
    ink_left_view.left_frame = 200;
    ink_left_view.frame = 200 + core::idle_play_leave_frames;
    const auto ink_gone = core::idle_play_scene(ink_left_view, wide_grid, lines);
    expect(ink_none.veil == 0 && ink_none.glyphs.empty() && !ink_none.nib.has_value() &&
               ink_full.veil == full.veil && !ink_full.glyphs.empty() && ink_full.nib.has_value() &&
               ink_gone.veil == 0 && ink_gone.glyphs.empty() && ink_gone.strokes.empty() &&
               !ink_gone.nib.has_value(),
           "the ink play fades in and out through the same entrance");
    expect(!same_scene(ink_full, core::idle_play_scene(shown, wide_grid, lines)),
           "the kind chooses the scene");
}

// ---- C「ほどけて組み直る」 ----

// 起動画面の行の home（題は 2 行目・一覧は 5 行目から・左は 10 升と 12 升・縦は行の 1/4 下がる）。
// 最後の行は左上の升（1 × 1 の格子にも入る）。
constexpr std::array<core::IdlePlayLine, 4> homed{{
    {"NeNe Nib", {10 * 256, 2 * 256}},
    {"notes.md", {12 * 256, (5 * 256) + 64}},
    {"日本語.txt", {12 * 256, (6 * 256) + 64}},
    {"N", {0, 0}},
}};
// 1 周の frame の数と、home の字だけが見える frame（離れ始める前）・漂う frame・全部が戻った
// frame・起動画面だけに戻った frame。
constexpr std::uint32_t unravel_cycle = 760;
constexpr std::uint32_t unravel_resting = 15;
constexpr std::uint32_t unravel_drifting = 300;
constexpr std::uint32_t unravel_returned = 690;
constexpr std::uint32_t unravel_cleared = 700;

// 40 字の 'a' の 1 行（home は 80 × 24 の格子の左の端・10 行目）。
constexpr std::string_view row_text = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
constexpr std::int32_t row_y = 10 * 256;
constexpr std::array<core::IdlePlayLine, 1> row{{{row_text, {0, row_y}}}};

[[nodiscard]] core::IdlePlayScene unravel_row(std::uint32_t frame)
{
    return core::idle_unravel_scene(7, frame, wide_grid, row);
}

// 'a' が home に着いている列（字の升の番号）。
[[nodiscard]] std::vector<std::int32_t> arrived_columns(const core::IdlePlayScene &scene)
{
    std::vector<std::int32_t> columns;
    for (const auto &glyph : scene.glyphs)
    {
        if (glyph.text == "a" && glyph.at.y == row_y && glyph.at.x % 256 == 0)
        {
            columns.push_back(glyph.at.x / 256);
        }
    }
    std::ranges::sort(columns);
    const auto repeated = std::ranges::unique(columns);
    columns.erase(repeated.begin(), repeated.end());
    return columns;
}

[[nodiscard]] bool empty_scene(const core::IdlePlayScene &scene)
{
    return scene.veil == 0 && scene.glyphs.empty() && scene.strokes.empty() &&
           !scene.nib.has_value();
}

void verify_unravel_bounds()
{
    for (const auto grid : {wide_grid, tall_grid, core::IdlePlayGrid{20, 8},
                            core::IdlePlayGrid{6, 3}, core::IdlePlayGrid{1, 1}})
    {
        bool ok = true;
        bool drew = false;
        for (std::uint32_t frame = 0; frame < 3'000; frame += 7)
        {
            const auto scene = core::idle_unravel_scene(0xC0FFEEU, frame, grid, homed);
            ok = ok && ink_inside(scene, grid) && scene.strokes.empty() && !scene.nib.has_value();
            drew = drew || !scene.glyphs.empty();
        }
        expect(ok, "the unravel scene stays inside the grid and under its limits");
        expect(drew, "the unravel scene draws the start screen letters");
    }
    const auto late =
        core::idle_unravel_scene(0xC0FFEEU, 2'160'000 + unravel_drifting, wide_grid, homed);
    expect(ink_inside(late, wide_grid) && !late.glyphs.empty() && late.veil == 255,
           "ten hours in the letters still drift inside the grid");
    constexpr std::array<core::IdlePlayLine, 1> blank{{{"", {}}}};
    constexpr std::array<core::IdlePlayLine, 1> away{{{"NeNe Nib", {-256, 30 * 256}}}};
    expect(empty_scene(core::idle_unravel_scene(1, unravel_drifting, {0, 24}, homed)) &&
               empty_scene(core::idle_unravel_scene(1, unravel_drifting, wide_grid, {})) &&
               empty_scene(core::idle_unravel_scene(1, unravel_drifting, wide_grid, blank)) &&
               empty_scene(core::idle_unravel_scene(1, unravel_drifting, wide_grid, away)),
           "an empty grid, no lines, only empty names or lines outside the grid draw nothing and "
           "keep the start screen");
}

// 始まり: 周の頭は何も描かず、離れ始める前は home の字だけ。途中: 起動画面を隠し切り、字は漂う。
// 終わり: 全部の字が home に戻り、周の終わりは演出の無い起動画面と同じ（veil 0・字 0）。
void verify_unravel_cycle()
{
    expect(empty_scene(unravel_row(0)), "the first frame of a cycle draws nothing");
    const auto resting = unravel_row(unravel_resting);
    bool at_home = resting.glyphs.size() == row_text.size() && resting.veil > 0;
    for (std::size_t index = 0; index < resting.glyphs.size(); ++index)
    {
        const auto &glyph = resting.glyphs.at(index);
        at_home = at_home && glyph.text == "a" && glyph.tint == core::IdleTint::text &&
                  glyph.at.x == static_cast<std::int32_t>(index) * 256 && glyph.at.y == row_y;
    }
    expect(at_home, "before they leave the letters sit at their home cells");
    const auto drifting = unravel_row(unravel_drifting);
    expect(drifting.veil == 255 && drifting.glyphs.size() == row_text.size() &&
               arrived_columns(drifting).size() < row_text.size() / 2,
           "in the middle the start screen is covered and the letters drift away");
    const auto returned = unravel_row(unravel_returned);
    bool back = returned.glyphs.size() == row_text.size();
    for (std::size_t index = 0; index < returned.glyphs.size(); ++index)
    {
        const auto &glyph = returned.glyphs.at(index);
        back = back && glyph.text == "a" && glyph.tint == core::IdleTint::text &&
               glyph.at.x == static_cast<std::int32_t>(index) * 256 && glyph.at.y == row_y;
    }
    expect(back, "every letter comes back exactly to its home cell");
    bool cleared = true;
    for (std::uint32_t frame = unravel_cleared; frame < unravel_cycle; ++frame)
    {
        cleared = cleared && empty_scene(unravel_row(frame)) &&
                  empty_scene(unravel_row(frame + (unravel_cycle * 3)));
    }
    expect(cleared, "the end of every cycle is the start screen without the play");
    expect(empty_scene(unravel_row(unravel_cycle)) &&
               same_scene(unravel_row(unravel_cycle + unravel_resting), resting),
           "the next cycle starts again from the home cells");
}

// 戻る順は左から（20 升より左の字は先に着く）・着いた先頭の字だけ accent・戻る途中は乱れた字。
// 着いた列があれば、その列より 20 升以上左の列は全部着いている。
[[nodiscard]] bool arrived_from_left(const std::vector<std::int32_t> &columns)
{
    // columns は昇順で重ならない。いちばん右の列の 20 升左までが 0 から欠けずに並んでいればよい
    // （その位置の値が位置と同じ）。
    if (columns.empty() || columns.back() < 20)
    {
        return true;
    }
    const auto needed = static_cast<std::size_t>(columns.back() - 20);
    return needed < columns.size() && columns.at(needed) == static_cast<std::int32_t>(needed);
}

// accent の字は home に着いた本物の 'a' だけ。
[[nodiscard]] bool accent_at_home(const core::IdleGlyph &glyph)
{
    return glyph.tint != core::IdleTint::accent ||
           (glyph.text == "a" && glyph.at.y == row_y && glyph.at.x % 256 == 0);
}

[[nodiscard]] bool accented(const core::IdleGlyph &glyph)
{
    return glyph.tint == core::IdleTint::accent;
}

[[nodiscard]] bool scrambled(const core::IdleGlyph &glyph)
{
    return std::ranges::find(core::decode_noise_glyphs, glyph.text) !=
           core::decode_noise_glyphs.end();
}

void verify_unravel_return()
{
    bool leftward = true;
    bool headed = false;
    bool accent_home = true;
    bool noisy = false;
    for (std::uint32_t frame = 440; frame < unravel_cleared; ++frame)
    {
        const auto scene = unravel_row(frame);
        leftward = leftward && arrived_from_left(arrived_columns(scene));
        headed = headed || std::ranges::any_of(scene.glyphs, accented);
        accent_home = accent_home && std::ranges::all_of(scene.glyphs, accent_at_home);
        noisy = noisy || std::ranges::any_of(scene.glyphs, scrambled);
    }
    expect(leftward, "the letters come back from the left");
    expect(headed && accent_home, "only the letters that just arrived home are accent");
    expect(noisy, "a returning letter is scrambled with the decode noise first");
}

// 幅 0 の字は前の字に付いたまま動き、全角は 2 升。同じ種と frame なら同じ絵、種が違えば違う絵。
// 格子が替わる（窓の大きさや DPI）と、入らなくなった行は描かず、残りは新しい格子の中。
void verify_unravel_cells_and_seeds()
{
    constexpr std::array<core::IdlePlayLine, 1> marked{{{"\xE6\x97\xA5"
                                                         "e\xCC\x81",
                                                         {0, 0}}}};
    const auto cells = core::idle_unravel_scene(3, unravel_resting, wide_grid, marked);
    expect(cells.glyphs.size() == 2 && cells.glyphs.at(0).text == "\xE6\x97\xA5" &&
               cells.glyphs.at(1).text == "e\xCC\x81" && cells.glyphs.at(1).at.x == 512,
           "a wide letter takes two cells and a combining mark moves with its letter");
    bool joined_marks = true;
    for (std::uint32_t frame = 0; frame < unravel_cycle; frame += 5)
    {
        for (const auto &glyph : core::idle_unravel_scene(3, frame, wide_grid, marked).glyphs)
        {
            joined_marks = joined_marks && glyph.text != "\xCC\x81";
        }
    }
    expect(joined_marks, "the combining mark never drifts alone");
    expect(same_scene(core::idle_unravel_scene(7, 500, wide_grid, homed),
                      core::idle_unravel_scene(7, 500, wide_grid, homed)),
           "the same seed and frame draw the same unravel scene");
    expect(!same_scene(core::idle_unravel_scene(7, unravel_drifting, wide_grid, homed),
                       core::idle_unravel_scene(8, unravel_drifting, wide_grid, homed)),
           "another seed sends the letters elsewhere");
    constexpr core::IdlePlayGrid shrunk{12, 4};
    const auto small = core::idle_unravel_scene(7, unravel_returned, shrunk, homed);
    expect(ink_inside(small, shrunk) && small.glyphs.size() == 3,
           "a smaller grid keeps the rows whose home still fits (NeNe Nib cut at the edge and N)");
}

// 1 周の veil の上がり下がりが折り返した回数。
[[nodiscard]] int unravel_veil_turns()
{
    int turns = 0;
    int last_step = 0;
    std::uint8_t last = 0;
    for (std::uint32_t frame = 0; frame < unravel_cycle; ++frame)
    {
        const auto veil = core::idle_unravel_scene(7, frame, wide_grid, homed).veil;
        const int step = static_cast<int>(veil > last) - static_cast<int>(veil < last);
        turns += (step != 0 && last_step != 0 && step != last_step) ? 1 : 0;
        last_step = step != 0 ? step : last_step;
        last = veil;
    }
    return turns;
}

// C は入口でも起動画面を隠し切る（veil 100%）。止めると同じ入口で薄れて消える。veil は 1 周に 1 回
// 上がって 1 回下がるだけ（20 frame より短い周期で折り返さない）。
void verify_unravel_entrance()
{
    const core::IdlePlayView view{core::IdlePlayKind::unravel, 7, 1, unravel_drifting,
                                  std::nullopt};
    const auto shown = core::idle_play_scene(view, wide_grid, homed);
    expect(shown.veil == 255 && !shown.glyphs.empty(), "C covers the start screen fully");
    auto left = view;
    left.left_frame = unravel_drifting;
    left.frame = unravel_drifting + core::idle_play_leave_frames;
    expect(empty_scene(core::idle_play_scene(left, wide_grid, homed)),
           "about 0.15 seconds after the stop C is gone");
    expect(unravel_veil_turns() == 1, "the veil of C rises once and falls once in a cycle");
}

// 3 つの案の端: 行の無い格子（rows 0）は描かない・格子の上・右・下の外に home がある行は描かない・
// 升の数（2 × 1）を越える字は描かない・止めたその frame はまだ止めた時の濃さ。部品の端: 行頭の孤立
// した幅 0 の字と C1 制御文字は 1 升・進みの幅 0 と終わりは 256。
void verify_idle_edges()
{
    constexpr core::IdlePlayGrid flat{80, 0};
    expect(core::idle_pen_scene(1, 100, flat, lines).glyphs.empty() &&
               core::idle_ink_scene(1, 100, flat, lines).glyphs.empty() &&
               empty_scene(core::idle_unravel_scene(1, unravel_drifting, flat, homed)),
           "a grid without rows draws nothing in any kind");
    constexpr std::array<core::IdlePlayLine, 3> outside{{
        {"above", {0, -256}},
        {"right", {80 * 256, 256}},
        {"below", {0, 24 * 256}},
    }};
    expect(empty_scene(core::idle_unravel_scene(1, unravel_drifting, wide_grid, outside)),
           "lines whose home is above, right of or below the grid draw nothing");
    constexpr std::array<core::IdlePlayLine, 2> crowded{{{"ab", {0, 0}}, {"cd", {0, 0}}}};
    const auto two = core::idle_unravel_scene(1, unravel_resting, {2, 1}, crowded);
    expect(two.glyphs.size() == 2 && two.glyphs.at(0).text == "a" && two.glyphs.at(1).text == "b",
           "letters beyond the number of cells are not drawn");
    core::IdlePlayView stopped{core::IdlePlayKind::pen, 7, 1, 200, std::nullopt};
    const auto full = core::idle_play_scene(stopped, wide_grid, lines);
    stopped.left_frame = 200;
    expect(core::idle_play_scene(stopped, wide_grid, lines).veil == full.veil,
           "on the frame of the stop the veil is still as strong as before");
    const auto cells = core::idle_cells("\xCC\x81x\xC2\x85y", 10);
    expect(cells.second == 4 && cells.first.size() == 4 && cells.first.at(0).first == "\xCC\x81",
           "a lone combining mark at the line start and a C1 control take one cell each");
    expect(core::idle_progress(5, 0) == core::idle_unit &&
               core::idle_progress(10, 10) == core::idle_unit && core::idle_progress(5, 10) == 128,
           "the progress is 256 for an empty span and at its end");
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
    // 案は既定でオンの 3 つ（ink・pen・unravel）から種で選ぶ。入力の番号 5・回 1 の種は
    // 0x0F8B8B36 で、mixed32(種) % 3 = 0 なので ink（段 3 で C が入り、段 1 の B ではなくなった・
    // 期待は実装を呼ばず値で書く・独立レビュー n1）。
    constexpr std::uint32_t seed_of_first_run = 0x0F8B'8B36U;
    expect(started.repaint && view.has_value() && controller.idle_play_running() &&
               view.value().seed == seed_of_first_run &&
               view.value().kind == core::IdlePlayKind::ink && view.value().frame == 0 &&
               !view.value().left_frame.has_value(),
           "the tenth quiet check starts the ink play chosen by its fixed seed");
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

// Vim のモードの鍵の問い（ADR
// 0210）に答えた後の設定（問いの面は演出を止めるので、ここでは出さない）。
[[nodiscard]] SettingsReading answered_vim_keys()
{
    auto settings = core::default_editor_settings();
    settings.vim_keys = core::VimKeysChoice::vim;
    return settings;
}

// 起動画面で intents を流してから静かな合図を 11 回送り、演出が始まったか。
[[nodiscard]] bool plays_after(std::initializer_list<app::EditorIntent> intents)
{
    Editing editing(answered_vim_keys());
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

// 設定 settings の窓で、演出を runs 回始めて、それぞれの案を返す（始まらなければ空）。回の間は
// 違う入力の番号の合図で止める。
[[nodiscard]] std::vector<std::optional<core::IdlePlayKind>>
kinds_played(const core::EditorSettings &settings, std::size_t runs)
{
    Editing editing(SettingsReading{std::optional<core::EditorSettings>{settings}});
    auto &controller = editing.controller();
    applied(controller, app::FirstFramePresented{});
    std::vector<std::optional<core::IdlePlayKind>> kinds;
    for (std::size_t run = 0; run < runs; ++run)
    {
        static_cast<void>(controller.apply(tick_of(input + 1)));
        reach(controller);
        kinds.push_back(controller.frame().idle_play.transform([](const core::IdlePlayView &view)
                                                               { return view.kind; }));
    }
    return kinds;
}

// 段 2 の受け入れの筋: オンの案が 1 つならその案・2 つ以上なら同じ案が 2 回続かない・0 なら始まら
// ない（idleplay がオンでも）。同じ合図の列なら同じ案。
void verify_kinds_played()
{
    const auto changing = [](const std::vector<std::optional<core::IdlePlayKind>> &played)
    {
        bool fresh = std::ranges::all_of(played, [](const auto &kind) { return kind.has_value(); });
        for (std::size_t index = 1; index < played.size(); ++index)
        {
            fresh = fresh && played.at(index) != played.at(index - 1);
        }
        return fresh;
    };
    const auto all = kinds_played(core::default_editor_settings(), 6);
    expect(changing(all), "with A, B and C on the same kind never plays twice in a row");
    expect(changing(kinds_played(kinds_set(true, true, false), 4)),
           "with A and B on the same kind never plays twice in a row");
    expect(all == kinds_played(core::default_editor_settings(), 6),
           "the same signals choose the same kinds");
    using Played = std::vector<std::optional<core::IdlePlayKind>>;
    expect(kinds_played(kinds_set(true, false, false), 3) == Played(3, core::IdlePlayKind::ink) &&
               kinds_played(kinds_set(false, true, false), 3) ==
                   Played(3, core::IdlePlayKind::pen) &&
               kinds_played(kinds_set(false, false, true), 3) ==
                   Played(3, core::IdlePlayKind::unravel),
           "with one kind on that kind plays every time");
    Editing editing(
        SettingsReading{std::optional<core::EditorSettings>{kinds_set(false, false, false)}});
    const auto presented = editing.controller().apply(app::FirstFramePresented{});
    reach(editing.controller());
    expect(!presented.idle_play_timer.has_value() && !editing.controller().idle_play_running(),
           "with no kind on no timer is asked and nothing plays");
}

// 演出のほかの欄のうち、起動画面の frame で描画に出る物（ADR 0203 の 2026-12-09 の追補の残る穴・
// #2205）。EditorFrame に比べは足さず、欄を選んで比べる。動きの合図が運ぶ経過そのもの（frame の
// caret_motion と caret_sparks の時計）は合図の中身なので選ばない（renderer は動きと粒が生きている
// 間しか読まず、写しを使う frame はどちらも生きていない）。
[[nodiscard]] bool same_text(const std::optional<core::DisplayText> &left,
                             const std::optional<core::DisplayText> &right)
{
    return left.has_value() == right.has_value() &&
           (!left.has_value() || left.value().text() == right.value().text());
}

[[nodiscard]] bool same_start_screen(const std::optional<app::StartScreenView> &left,
                                     const std::optional<app::StartScreenView> &right)
{
    if (!left.has_value() || !right.has_value())
    {
        return left.has_value() == right.has_value();
    }
    const auto &before = left.value();
    const auto &after = right.value();
    bool same = before.entries.size() == after.entries.size() &&
                before.selected == after.selected && before.lists_read == after.lists_read;
    for (std::size_t index = 0; same && index < before.entries.size(); ++index)
    {
        same =
            before.entries.at(index).kind == after.entries.at(index).kind &&
            before.entries.at(index).path.has_value() == after.entries.at(index).path.has_value();
    }
    for (std::size_t index = 0; same && index < before.keys.size(); ++index)
    {
        same = before.keys.at(index).key == after.keys.at(index).key &&
               before.keys.at(index).body_name == after.keys.at(index).body_name;
    }
    return same;
}

[[nodiscard]] bool same_window_parts(const app::EditorFrame &before, const app::EditorFrame &after)
{
    bool same = before.lines.size() == after.lines.size() && before.caret == after.caret &&
                before.first_visible == after.first_visible &&
                before.total_lines == after.total_lines && before.appearance == after.appearance &&
                before.palette.background == after.palette.background &&
                before.palette.text == after.palette.text &&
                before.palette.accent == after.palette.accent && before.mode == after.mode &&
                before.vim_mode == after.vim_mode && before.mode_label == after.mode_label &&
                before.recording == after.recording && before.language == after.language;
    for (std::size_t index = 0; same && index < before.lines.size(); ++index)
    {
        same = before.lines.at(index).text == after.lines.at(index).text;
    }
    for (std::size_t index = 0; same && index < before.status_items.size(); ++index)
    {
        same = before.status_items.at(index).text() == after.status_items.at(index).text();
    }
    for (std::size_t index = 0; same && index < before.guide.entries.size(); ++index)
    {
        same = before.guide.entries.at(index).key == after.guide.entries.at(index).key;
    }
    return same && before.guide.context == after.guide.context &&
           before.document.title.text() == after.document.title.text() &&
           before.document.save_state == after.document.save_state &&
           same_text(before.command_message, after.command_message) &&
           same_text(before.diagnostic_message, after.diagnostic_message) &&
           same_text(before.language_server_status, after.language_server_status) &&
           before.diagnostic_counts == after.diagnostic_counts;
}

[[nodiscard]] bool same_faces(const app::EditorFrame &before, const app::EditorFrame &after)
{
    bool same = before.tabs.size() == after.tabs.size() && before.active_tab == after.active_tab &&
                before.tab_scroll == after.tab_scroll && before.hovered == after.hovered &&
                before.tab_tip == after.tab_tip && before.hover == after.hover &&
                before.typed == after.typed && before.display == after.display &&
                before.display_pending == after.display_pending && before.layout == after.layout &&
                before.active_side == after.active_side && before.gutters == after.gutters &&
                before.layout_failure == after.layout_failure;
    for (std::size_t index = 0; same && index < before.tabs.size(); ++index)
    {
        same = before.tabs.at(index).title.text() == after.tabs.at(index).title.text();
    }
    return same && before.composition.has_value() == after.composition.has_value() &&
           before.command_line.has_value() == after.command_line.has_value() &&
           before.command_palette.has_value() == after.command_palette.has_value() &&
           before.explorer.has_value() == after.explorer.has_value() &&
           before.minimap.has_value() == after.minimap.has_value() &&
           before.context_menu.has_value() == after.context_menu.has_value() &&
           before.completion.has_value() == after.completion.has_value() &&
           before.signature.has_value() == after.signature.has_value() &&
           before.link_card.has_value() == after.link_card.has_value() &&
           before.settings_panel.has_value() == after.settings_panel.has_value() &&
           before.vim_keys_question.has_value() == after.vim_keys_question.has_value() &&
           before.ghost.has_value() == after.ghost.has_value() &&
           before.shown_command == after.shown_command &&
           before.text_drop.has_value() == after.text_drop.has_value() &&
           before.full_preview.has_value() == after.full_preview.has_value() &&
           before.other.has_value() == after.other.has_value() && before.zen == after.zen &&
           before.zen_characters == after.zen_characters &&
           same_start_screen(before.start_screen, after.start_screen);
}

// EditorFrame の欄の全部の名前（70）。下の比べ（same_window_parts と same_faces）は手で選んだ欄
// なので、欄が増えたらこの分解がコンパイルで落ちる（「decomposes into N elements」・#2205 の
// レビュー m3）。落ちたら: 足した欄を動きの合図（CaretMotionTick）が演出の間に変えうるかを見て、
// 変えないなら same_window_parts か same_faces に比べを足し、変えるなら写しの道
// （ADR 0203 の 2026-12-09 の追補）が古い絵を出さないかを設計席に上げる。その後でここに名前を足す。
// 比べない欄は演出（idle_play）と合図の中身（caret_motion・caret_sparks）と、起動画面の frame では
// 値を持たない数える口・一度だけの頼み（grid_scanned など）。
[[nodiscard]] bool frame_fields_reviewed(const app::EditorFrame &frame)
{
    const auto &[shown_lines, caret, first_visible, total_lines, appearance, palette, body, mode,
                 vim_mode, ime, mode_label, recording, composition, command_composition, document,
                 status_items, settings, settings_failure, command_line, command_message,
                 command_palette, tabs, active_tab, tab_scroll, hovered, closing, close_request,
                 operation_request, display_question, guide, layout_failure, horizontal, display,
                 display_pending, grid, grid_scanned, grid_searched, syntax_lexed, layout, share,
                 gutters, active_side, other, full_preview, explorer, minimap, diagnostic_counts,
                 diagnostic_message, language_server_status, language_server_served, start_screen,
                 language, hidden_line_break, context_menu, tab_tip, completion, hover, signature,
                 link_card, settings_panel, vim_keys_question, caret_motion, caret_sparks, typed,
                 ghost, idle_play, text_drop, zen, zen_characters, shown_command] = frame;
    return idle_play.has_value();
}

// 演出を始めて intents を流した窓で、動きの合図を経過を変えて送り、frame の演出のほかの欄が合図の
// 前と同じか（違った合図の数）と、演出の frame の番号が進んだか。
[[nodiscard]] std::pair<std::size_t, bool>
signal_changes(std::initializer_list<app::EditorIntent> intents)
{
    Editing editing(answered_vim_keys());
    auto &controller = editing.controller();
    applied(controller, app::FirstFramePresented{});
    for (const auto &intent : intents)
    {
        static_cast<void>(controller.apply(intent));
    }
    reach(controller);
    const auto before = controller.frame();
    expect(frame_fields_reviewed(before),
           "the play frame is compared after naming every EditorFrame field");
    const auto first = before.idle_play.value_or(core::IdlePlayView{});
    const auto serial = first.serial;
    std::size_t changed = 0;
    std::uint32_t last = 0;
    for (const std::uint32_t elapsed : {17U, 500U, 1'000U, 12'345U, 600'000U})
    {
        const auto delivery = controller.apply(app::CaretMotionTick{{}, {}, {serial, elapsed}});
        const auto after = controller.frame();
        const auto view = after.idle_play.value_or(core::IdlePlayView{});
        changed += delivery.repaint && same_window_parts(before, after) &&
                           same_faces(before, after) && after.idle_play.has_value() &&
                           view.serial == serial && view.kind == first.kind &&
                           view.seed == first.seed && !view.left_frame.has_value()
                       ? 0U
                       : 1U;
        last = view.frame;
    }
    return {changed, before.idle_play.has_value() && last == core::idle_play_frame(600'000U)};
}

// 演出の間の動きの合図は、演出のほかに frame の何も変えない（写しの古い絵が出ない・ADR 0203 の
// 2026-12-09 の追補の残る穴・#2205）。通常と
// Vim・タブの札を出したまま放置した窓（札は合図で消えず、 演出の上に描かれる）。
void verify_signal_keeps_frame()
{
    const auto plain = signal_changes({});
    expect(plain.first == 0 && plain.second,
           "during the play a motion signal changes nothing but the play frame (ordinary)");
    const auto vim = signal_changes({app::SelectEditMode{core::EditMode::vim}});
    expect(vim.first == 0 && vim.second,
           "during the play a motion signal changes nothing but the play frame (Vim)");
    const app::PointTitleBar pointed{core::TitleBarTarget{core::TitleBarHit::tab, 0}};
    const auto tipped = signal_changes({pointed, app::TabTipTick{true}});
    expect(tipped.first == 0 && tipped.second,
           "during the play a motion signal changes nothing but the play frame (tab tip shown)");
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::FirstFramePresented{});
    static_cast<void>(controller.apply(pointed));
    static_cast<void>(controller.apply(app::TabTipTick{true}));
    reach(controller);
    const auto frame = controller.frame();
    expect(frame.tab_tip.has_value() && frame.idle_play.has_value(),
           "a tab tip left shown stays on the frame while the play runs");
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
    verify_kind_sets();
    verify_kind_choice();
    verify_three_kind_choice();
}

void verify_idle_play_scene_scope()
{
    verify_pen_bounds();
    verify_pen_motion();
    verify_pen_cells();
    verify_ink_bounds();
    verify_ink_motion();
    verify_ink_rows_fade();
    verify_ink_grids();
    verify_scene_fades();
    verify_no_flashing();
    verify_unravel_bounds();
    verify_unravel_cycle();
    verify_unravel_return();
    verify_unravel_cells_and_seeds();
    verify_unravel_entrance();
    verify_idle_edges();
}

void verify_idle_play_scope()
{
    verify_timer_requests();
    verify_start_and_signal();
    verify_key_stops_and_passes();
    verify_ticks_stop();
    verify_grounds_and_keys();
    verify_not_grounds();
    verify_kinds_played();
    verify_feature_off();
    verify_signal_keeps_frame();
}
} // namespace nenenib::tests
