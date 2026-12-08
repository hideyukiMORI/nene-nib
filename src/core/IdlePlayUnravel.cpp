// C「ほどけて組み直る」の絵（ADR 0203 の決定 4・段 3）。起動画面の題と一覧の名前の字が、行の home
// から格子の升へほどけて漂い、左から「解読」されるように乱れた字を経て home へ戻る。どれも frame の
// 番号の閉じた式（周 = frame ÷ 760・離れる時は上からの順と字ごとの乱数・戻る時は左からの順の閾値
// decode_reveal_delay と字ごとの乱数・漂いは表の波 idle_wave）で、過去の frame を覚えない。時計・
// 乱数・libm に触れない（ARC-003 / ARC-007）。
#include "IdlePlayScenes.hpp"

#include "DecodeNoise.hpp"
#include "IdlePlayParts.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
constexpr std::int32_t unit = idle_unit;
constexpr std::uint32_t opaque = idle_opaque;
// 時の表（frame・1 秒に 60）。動く案のページ（D:/NeNeNib/outputs/20261207/idle-play/）の C の値。
// 1 周・起動画面が隠れるまで・起動画面が戻り始める所と戻るまで。
constexpr std::uint32_t unravel_cycle = 760;
constexpr std::uint32_t unravel_cover_in = 60;
constexpr std::uint32_t unravel_cover_out_at = 650;
constexpr std::uint32_t unravel_cover_out = 50;
// 離れ始め（20 frame ＋ 字ごとの乱数 0〜70 ＋ 上の端から下の端まで 0〜60）と、離れるのに掛かる時。
constexpr std::uint32_t unravel_leave_at = 20;
constexpr std::uint32_t unravel_leave_jitter = 71;
constexpr std::uint32_t unravel_leave_by_row = 60;
constexpr std::uint32_t unravel_leave = 100;
// 戻り始め（450 frame ＋ 左の端から右の端まで 0〜110 ＋ 字ごとの乱数 0〜26）と、戻るのに掛かる時。
constexpr std::uint32_t unravel_return_at = 450;
constexpr std::uint32_t unravel_return_by_column = 110;
constexpr std::uint32_t unravel_return_jitter = 27;
constexpr std::uint32_t unravel_return = 76;
// 戻った先頭の字が accent から text へ替わる時。
constexpr std::uint32_t unravel_settle = 22;
// 戻りが 1/4 を過ぎてから着くまでは乱れた字（4 frame ごとに替わる・濃さ約 55%・「解読」と同じ）。
constexpr std::int32_t unravel_noise_from = unit / 4;
constexpr std::uint32_t unravel_noise_every = 4;
constexpr std::uint32_t unravel_noise_opacity = 140;
// 離れた字の濃さの下がり（離れ切って約 0.86）。
constexpr std::uint32_t unravel_away_fade = 36;
// 漂いの揺れ（横 0.9 升・縦 0.5 行）と周期（横 約 327 frame・縦 約 421 frame）。
constexpr std::int32_t unravel_sway_x = (unit * 9) / 10;
constexpr std::int32_t unravel_sway_y = unit / 2;
constexpr std::uint64_t unravel_sway_x_period = 327;
constexpr std::uint64_t unravel_sway_y_period = 421;
constexpr std::uint64_t full_turn = 0x10000U;
// 字ごとの乱数の引き方（字 index の salt 番目）。
constexpr std::uint32_t salts = 16;
constexpr std::uint32_t salt_leave = 1;
constexpr std::uint32_t salt_return = 2;
constexpr std::uint32_t salt_column = 3;
constexpr std::uint32_t salt_row = 4;
constexpr std::uint32_t salt_sway_x = 5;
constexpr std::uint32_t salt_sway_y = 6;
constexpr std::uint32_t noise_mix = 0x85EB'CA77U;

// 1 字の home: 字（Vim の 1 文字）・home の升の左上・升の数。
using UnravelHome = std::tuple<std::string_view, IdlePoint, std::int32_t>;
// 種・格子・起動画面を隠す濃さ（0〜256）。
using UnravelDrawing = std::tuple<std::uint32_t, IdlePlayGrid, std::int32_t>;
// 字の番号・周の中の frame・周の番号・frame の番号。
using UnravelMoment = std::tuple<std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t>;

// 格子の中に home が在る行の字を、home から升に並べる（格子の右に入らない字と、升の数を越える字は
// 描かない）。
[[nodiscard]] std::vector<UnravelHome> unravel_homes(IdlePlayGrid grid,
                                                     std::span<const IdlePlayLine> lines)
{
    std::vector<UnravelHome> homes;
    const std::int32_t right = std::int32_t{grid.columns} * unit;
    const std::int32_t bottom = (std::int32_t{grid.rows} - 1) * unit;
    const std::size_t most = std::size_t{grid.columns} * std::size_t{grid.rows};
    for (const auto &line : lines)
    {
        const auto home = line.home;
        if (home.x < 0 || home.y < 0 || home.x >= right || home.y > bottom)
        {
            continue;
        }
        const auto [cells, width] = idle_cells(line.text, (right - home.x) / unit);
        for (std::size_t index = 0; index < cells.size() && homes.size() < most; ++index)
        {
            const auto &[text, offset] = cells.at(index);
            const std::int32_t next = index + 1 < cells.size() ? cells.at(index + 1).second : width;
            homes.emplace_back(text, IdlePoint{home.x + (offset * unit), home.y}, next - offset);
        }
    }
    return homes;
}

// 起動画面を隠す濃さ（0〜256）。周の始めに濃くなり、650 frame から薄れ、700 frame で 0。
[[nodiscard]] std::int32_t unravel_cover(std::uint32_t t) noexcept
{
    const std::int32_t rising = idle_smoothed(idle_progress(t, unravel_cover_in));
    const std::uint32_t after = t > unravel_cover_out_at ? t - unravel_cover_out_at : 0;
    const std::int32_t falling =
        t > unravel_cover_out_at ? idle_smoothed(idle_progress(after, unravel_cover_out)) : 0;
    return (rising * (unit - falling)) / unit;
}

[[nodiscard]] std::uint32_t pick(std::uint32_t seed, std::uint32_t index,
                                 std::uint32_t salt) noexcept
{
    return idle_random(seed, (index * salts) + salt);
}

// 戻り始める frame（左から順・字ごとの乱数）。
[[nodiscard]] std::uint32_t unravel_return_start(std::uint32_t seed, IdlePlayGrid grid,
                                                 std::uint32_t index, IdlePoint home) noexcept
{
    return unravel_return_at +
           decode_reveal_delay(home.x, std::int64_t{grid.columns} * unit,
                               unravel_return_by_column) +
           (pick(seed, index, salt_return) % unravel_return_jitter);
}

// 離れた割合（0〜256）と、戻りの進み（0〜256）。
[[nodiscard]] std::pair<std::int32_t, std::int32_t>
unravel_away(std::uint32_t seed, IdlePlayGrid grid, UnravelMoment moment, IdlePoint home) noexcept
{
    const auto [index, t, cycle, frame] = moment;
    const std::uint32_t leave_start =
        unravel_leave_at + (pick(seed, index, salt_leave) % unravel_leave_jitter) +
        decode_reveal_delay(home.y, std::int64_t{grid.rows} * unit, unravel_leave_by_row);
    const std::int32_t out =
        t > leave_start ? idle_smoothed(idle_progress(t - leave_start, unravel_leave)) : 0;
    const std::uint32_t back_start = unravel_return_start(seed, grid, index, home);
    const std::int32_t back =
        t > back_start ? idle_smoothed(idle_progress(t - back_start, unravel_return)) : 0;
    return {(out * (unit - back)) / unit, back};
}

// 漂う先（周ごとに替わる升と、表の波の揺れ）。格子の中（字の幅の分を右に残す）に留める。
[[nodiscard]] IdlePoint unravel_target(std::uint32_t seed, IdlePlayGrid grid, UnravelMoment moment,
                                       std::int32_t width) noexcept
{
    const auto [index, t, cycle, frame] = moment;
    const std::int32_t columns = std::max<std::int32_t>(std::int32_t{grid.columns} - width + 1, 1);
    const std::uint32_t turned = seed + (cycle * salts);
    const auto column = static_cast<std::int32_t>(pick(turned, index, salt_column) %
                                                  static_cast<std::uint32_t>(columns));
    const auto row = static_cast<std::int32_t>(pick(turned, index, salt_row) % grid.rows);
    const auto sway_x =
        static_cast<std::uint32_t>((std::uint64_t{frame} * full_turn) / unravel_sway_x_period) +
        pick(seed, index, salt_sway_x);
    const auto sway_y =
        static_cast<std::uint32_t>((std::uint64_t{frame} * full_turn) / unravel_sway_y_period) +
        pick(seed, index, salt_sway_y);
    const std::int32_t x = (column * unit) + ((idle_wave(sway_x) * unravel_sway_x) / unit);
    const std::int32_t y = (row * unit) + ((idle_wave(sway_y) * unravel_sway_y) / unit);
    return IdlePoint{std::clamp(x, 0, (columns - 1) * unit),
                     std::clamp(y, 0, (std::int32_t{grid.rows} - 1) * unit)};
}

void add_glyph(IdlePlayScene &scene, IdlePlayGrid grid, IdleGlyph glyph)
{
    if (glyph.opacity > 0 &&
        scene.glyphs.size() < std::size_t{grid.columns} * std::size_t{grid.rows})
    {
        scene.glyphs.push_back(std::move(glyph));
    }
}

// 着いた字。着いてからの unravel_settle は accent から text へ替わる（2 字を重ねた濃さの交差）。
void add_settled(IdlePlayScene &scene, IdlePlayGrid grid, IdleGlyph glyph, std::uint32_t settled)
{
    if (settled >= unravel_settle)
    {
        add_glyph(scene, grid, std::move(glyph));
        return;
    }
    const auto turned = static_cast<std::uint32_t>(idle_progress(settled, unravel_settle));
    const std::uint32_t strength = glyph.opacity;
    auto head = glyph;
    head.tint = IdleTint::accent;
    head.opacity = static_cast<std::uint8_t>((strength * (unit - turned)) / unit);
    glyph.opacity = static_cast<std::uint8_t>((strength * turned) / unit);
    add_glyph(scene, grid, std::move(head));
    add_glyph(scene, grid, std::move(glyph));
}

// 1 字。cover は起動画面を隠す濃さ（字の濃さにも掛ける・home の字と起動画面が入れ替わる）。
void add_unravelled(IdlePlayScene &scene, UnravelDrawing drawing, UnravelMoment moment,
                    const UnravelHome &home)
{
    const auto [seed, grid, cover] = drawing;
    const auto [index, t, cycle, frame] = moment;
    const auto &[text, at, width] = home;
    const auto [away, back] = unravel_away(seed, grid, moment, at);
    const auto target = unravel_target(seed, grid, moment, width);
    const IdlePoint shown{
        at.x + static_cast<std::int32_t>((std::int64_t{target.x - at.x} * away) / unit),
        at.y + static_cast<std::int32_t>((std::int64_t{target.y - at.y} * away) / unit)};
    const auto coverage = static_cast<std::uint32_t>(cover);
    const std::uint32_t arrive = unravel_return_start(seed, grid, index, at) + unravel_return;
    if (back > unravel_noise_from && t < arrive)
    {
        const auto noise = decode_noise_glyph(
            idle_random(seed ^ ((frame / unravel_noise_every) * noise_mix), index));
        add_glyph(scene, grid,
                  IdleGlyph{std::string{noise}, shown, IdleTint::text,
                            static_cast<std::uint8_t>((unravel_noise_opacity * coverage) / unit)});
        return;
    }
    const std::uint32_t strength =
        opaque - ((unravel_away_fade * static_cast<std::uint32_t>(away)) / unit);
    IdleGlyph glyph{std::string{text}, shown, IdleTint::text,
                    static_cast<std::uint8_t>((strength * coverage) / unit)};
    if (back > 0 && t >= arrive)
    {
        add_settled(scene, grid, std::move(glyph), t - arrive);
        return;
    }
    add_glyph(scene, grid, std::move(glyph));
}
} // namespace

IdlePlayScene idle_unravel_scene(std::uint32_t seed, std::uint32_t frame, IdlePlayGrid grid,
                                 std::span<const IdlePlayLine> lines)
{
    IdlePlayScene scene;
    if (grid.columns == 0 || grid.rows == 0)
    {
        return scene;
    }
    const auto homes = unravel_homes(grid, lines);
    const std::uint32_t t = frame % unravel_cycle;
    const std::int32_t cover = unravel_cover(t);
    if (homes.empty() || cover == 0)
    {
        return scene;
    }
    const std::uint32_t cycle = frame / unravel_cycle;
    for (std::size_t index = 0; index < homes.size(); ++index)
    {
        add_unravelled(scene, {seed, grid, cover},
                       {static_cast<std::uint32_t>(index), t, cycle, frame}, homes.at(index));
    }
    scene.veil = static_cast<std::uint8_t>((opaque * static_cast<std::uint32_t>(cover)) / unit);
    return scene;
}
} // namespace nenenib::core
