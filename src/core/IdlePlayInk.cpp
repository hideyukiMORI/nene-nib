// A「インクの雫」の絵（ADR 0203 の決定 4・段
// 2）。ペン先が上の行を左から右へなぞり、題と一覧の名前の 字が 1
// 字ずつ雫になって格子を落ち、底の行に溜まる。行が埋まると溜まった行が 1 行ずつ上がり、古い
// 行から薄れる。どれも frame の番号の閉じた式（雫 i の生まれは i × 間隔・落ちた所は経過の 2 乗・
// 溜まる行は雫の番号 ÷ 行の幅・薄れは溜まった行の数）で、過去の frame を覚えない。時計・乱数・libm
// に触れない（ARC-003 / ARC-007）。
#include "IdlePlayScenes.hpp"

#include "IdlePlayParts.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
constexpr std::int32_t unit = idle_unit;
constexpr std::uint32_t opaque = idle_opaque;
// 時の表（frame・1 秒に 60）。雫の生まれる間隔・落ちるのに掛かる frame・溜まってから accent が
// text へ替わる frame。動く案のページ（D:/NeNeNib/outputs/20261207/idle-play/）の A の値。
constexpr std::uint32_t ink_drop_every = 5;
constexpr std::uint32_t ink_fall = 46;
constexpr std::uint32_t ink_settle = 26;
// 行の幅: 左右に 2 升以上を残し、長くても 44 升。名前の間は 2 升。
constexpr std::int32_t ink_side_cells = 2;
constexpr std::int32_t ink_line_most = 44;
constexpr std::int32_t ink_gap_cells = 2;
// 行が埋まる手前の 3 滴の間に、溜まった行が 1 行ぶん上がる。
constexpr std::int32_t ink_shift_drops = 3;
// 溜まった行が消えるまでの上がり（5.5 行）。それより上の行は描かない（6 行で打ち切る）。
constexpr std::int64_t ink_fade_rise = (unit * 11) / 2;
constexpr std::int64_t ink_rows_kept = 6;
// ペン先の行（上から 2.2 行・6 行より低い格子では最上段）と、底の行（下から 2 行目・3 行より低い
// 格子では最下段）。
constexpr std::int32_t ink_top = (unit * 11) / 5;
constexpr std::int32_t ink_tall_rows = 6;
constexpr std::int32_t ink_low_rows = 3;
// 雫の尾（accent の線）の長さ（0.25 行 ＋ 落ちた割合 × 1.6 行）と濃さ（約 0.44）。
constexpr std::int32_t ink_trail_least = unit / 4;
constexpr std::int32_t ink_trail_grow = (unit * 8) / 5;
constexpr std::uint8_t ink_trail_opacity = 112;
// 底の線の下がり（行の下端から約 0.14 行）と、描く最短の長さ（升の 1/64）。
constexpr std::int32_t ink_line_below = 36;
constexpr std::int32_t ink_line_least = 4;
// ペン先が行の終わりから戻り始める所（終わりの 2.5 升手前）。
constexpr std::int32_t ink_return = (unit * 5) / 2;
// ペン先の向き（真下）。
constexpr IdlePoint ink_heading{0, unit};

// 行の幅（升）と左の余白（升）。
using InkShape = std::pair<std::int32_t, std::int32_t>;
// 名前ごとの字の列（空の名前は入れない）。
using InkWords = std::vector<IdleCells>;
// 行 0 から順に、行の始まりの名前の番号と、繰り返しの始まる行（行の始まりの番号は名前の数のどれか
// なので、名前の数 ＋ 1 行のうちに繰り返す）。
using InkCycle = std::pair<std::vector<std::uint32_t>, std::size_t>;
// 1 行の字（升は行の始まりから）と、次の行の始まりの名前の番号。
using InkRow = std::pair<std::vector<IdleCell>, std::uint32_t>;
// frame の番号と、溜まった行の上がり（升の固定小数・行が埋まると 256 ずつ進む）。
using InkMoment = std::pair<std::uint32_t, std::int64_t>;
// 格子・行の形・今。
using InkContext = std::tuple<IdlePlayGrid, InkShape, InkMoment>;

[[nodiscard]] InkShape ink_shape(IdlePlayGrid grid) noexcept
{
    const std::int32_t columns = grid.columns;
    const std::int32_t room =
        columns > 2 * ink_side_cells ? columns - (2 * ink_side_cells) : columns;
    const std::int32_t width = std::min(room, ink_line_most);
    return {width, (columns - width) / 2};
}

[[nodiscard]] std::int32_t ink_top_of(IdlePlayGrid grid) noexcept
{
    return grid.rows >= ink_tall_rows ? ink_top : 0;
}

[[nodiscard]] std::int32_t ink_bottom_of(IdlePlayGrid grid) noexcept
{
    const std::int32_t rows = grid.rows;
    return (rows >= ink_low_rows ? rows - 2 : rows - 1) * unit;
}

// 名前を種で決めた所から順に並べる（字は行の幅まで・空の名前は外す）。
[[nodiscard]] InkWords ink_words(std::uint32_t seed, std::span<const IdlePlayLine> lines,
                                 std::int32_t width)
{
    InkWords words;
    const std::uint32_t first = idle_random(seed, 0);
    for (std::size_t index = 0; index < lines.size(); ++index)
    {
        auto cells = idle_cells(lines[(first + index) % lines.size()].text, width);
        if (!cells.first.empty())
        {
            words.push_back(std::move(cells));
        }
    }
    return words;
}

// start 番目の名前から、行の幅に入るだけ名前を詰める（最初の名前は必ず入る・間は 2 升）。
[[nodiscard]] InkRow ink_row(const InkWords &words, std::int32_t width, std::uint32_t start)
{
    InkRow row;
    std::int32_t used = 0;
    auto index = start;
    while (true)
    {
        const auto &word = words.at(index % words.size());
        const std::int32_t at = used == 0 ? 0 : used + ink_gap_cells;
        if (used > 0 && at + word.second > width)
        {
            break;
        }
        for (const auto &[text, offset] : word.first)
        {
            row.first.emplace_back(text, at + offset);
        }
        used = at + word.second;
        ++index;
    }
    row.second = static_cast<std::uint32_t>(index % words.size());
    return row;
}

[[nodiscard]] InkCycle ink_cycle(const InkWords &words, std::int32_t width)
{
    InkCycle cycle;
    std::vector<std::size_t> seen(words.size(), words.size() + 1);
    std::uint32_t start = 0;
    while (seen.at(start) > words.size())
    {
        seen.at(start) = cycle.first.size();
        cycle.first.push_back(start);
        start = ink_row(words, width, start).second;
    }
    cycle.second = seen.at(start);
    return cycle;
}

// 行 line の始まりの名前の番号（繰り返しを割り算で畳む）。
[[nodiscard]] std::uint32_t ink_start_of(const InkCycle &cycle, std::uint64_t line) noexcept
{
    const auto &[starts, repeat] = cycle;
    if (line < starts.size())
    {
        return starts.at(static_cast<std::size_t>(line));
    }
    const std::uint64_t period = starts.size() - repeat;
    return starts.at(repeat + static_cast<std::size_t>((line - repeat) % period));
}

// 溜まった行の上がり。行が埋まる手前の 3 滴の間に緩んで 1 行ぶん上がる。
[[nodiscard]] std::int64_t ink_stack(std::uint32_t frame, std::int32_t width) noexcept
{
    if (frame < ink_fall)
    {
        return 0;
    }
    const std::int64_t row = std::int64_t{width} * unit;
    const std::int64_t landed = (std::int64_t{frame - ink_fall} * unit) / ink_drop_every;
    const std::int64_t within = landed % row;
    const std::int32_t shift = std::min(ink_shift_drops, width);
    const auto moving = static_cast<std::int32_t>((within - (std::int64_t{width - shift} * unit)) /
                                                  std::int64_t{shift});
    return ((landed / row) * unit) + idle_smoothed(moving);
}

// 行 line の字が溜まっている y（底の行から、上がった行の数だけ上）。
[[nodiscard]] std::int64_t ink_row_y(IdlePlayGrid grid, std::int64_t stack,
                                     std::uint64_t line) noexcept
{
    const std::int64_t risen =
        std::max<std::int64_t>(stack - (static_cast<std::int64_t>(line) * unit), 0);
    return ink_bottom_of(grid) - risen;
}

void add_glyph(IdlePlayScene &scene, IdlePlayGrid grid, IdleGlyph glyph)
{
    if (glyph.opacity > 0 && glyph.at.y >= 0 && glyph.at.y < std::int32_t{grid.rows} * unit &&
        scene.glyphs.size() < std::size_t{grid.columns} * std::size_t{grid.rows})
    {
        scene.glyphs.push_back(std::move(glyph));
    }
}

// 落ちている雫（字は accent・上に accent の尾）。t は生まれてからの frame。
void add_falling(IdlePlayScene &scene, const InkContext &context, IdleGlyph glyph, std::uint32_t t)
{
    const auto &[grid, shape, moment] = context;
    const std::int64_t top = ink_top_of(grid);
    const std::int64_t q = idle_progress(t, ink_fall);
    const std::int64_t y = top + (((std::int64_t{glyph.at.y} - top) * q * q) / (unit * unit));
    glyph.at.y = static_cast<std::int32_t>(y);
    const std::int32_t length =
        ink_trail_least + static_cast<std::int32_t>((ink_trail_grow * q) / unit);
    const std::int32_t x = glyph.at.x + (unit / 2);
    if (scene.strokes.size() < idle_play_stroke_limit && glyph.at.y > 0)
    {
        scene.strokes.push_back(IdleStroke{{x, std::max(glyph.at.y - length, 0)},
                                           {x, glyph.at.y},
                                           IdleTint::accent,
                                           ink_trail_opacity});
    }
    add_glyph(scene, grid, std::move(glyph));
}

// 溜まった雫。溜まった直後の ink_settle frame は accent から text へ替わり、行が上がるほど薄い。
void add_landed(IdlePlayScene &scene, IdlePlayGrid grid, IdleGlyph glyph, InkMoment since)
{
    const auto [settled, risen] = since;
    const std::int64_t left = ink_fade_rise - std::max<std::int64_t>(risen, 0);
    if (left <= 0)
    {
        return;
    }
    const auto strength = static_cast<std::uint32_t>((left * opaque) / ink_fade_rise);
    if (settled >= ink_settle)
    {
        glyph.opacity = static_cast<std::uint8_t>(strength);
        add_glyph(scene, grid, std::move(glyph));
        return;
    }
    const auto turned = static_cast<std::uint32_t>(idle_progress(settled, ink_settle));
    auto head = glyph;
    head.tint = IdleTint::accent;
    head.opacity = static_cast<std::uint8_t>((strength * (unit - turned)) / unit);
    glyph.opacity = static_cast<std::uint8_t>((strength * turned) / unit);
    add_glyph(scene, grid, std::move(head));
    add_glyph(scene, grid, std::move(glyph));
}

// 行 line の字の雫（まだ生まれていない雫は描かない）。
void add_row(IdlePlayScene &scene, const InkContext &context, const std::vector<IdleCell> &cells,
             std::uint64_t line)
{
    const auto &[grid, shape, moment] = context;
    const auto [width, left] = shape;
    const auto [frame, stack] = moment;
    const std::int64_t y = ink_row_y(grid, stack, line);
    for (const auto &[text, slot] : cells)
    {
        const std::uint64_t drop =
            (line * static_cast<std::uint64_t>(width)) + static_cast<std::uint64_t>(slot);
        const std::uint64_t born = drop * ink_drop_every;
        if (born > frame)
        {
            return;
        }
        if (text == " ")
        {
            continue;
        }
        const auto t = static_cast<std::uint32_t>(frame - born);
        IdleGlyph glyph{std::string{text},
                        {(left + slot) * unit, static_cast<std::int32_t>(y)},
                        t < ink_fall ? IdleTint::accent : IdleTint::text,
                        static_cast<std::uint8_t>(opaque)};
        if (t < ink_fall)
        {
            add_falling(scene, context, std::move(glyph), t);
            continue;
        }
        const std::int64_t risen = stack - (static_cast<std::int64_t>(line) * unit);
        add_landed(scene, grid, std::move(glyph), {t - ink_fall, risen});
    }
}

// 底の線: 今の行が埋まった分だけ左から伸びる。
void add_bottom_line(IdlePlayScene &scene, const InkContext &context)
{
    const auto &[grid, shape, moment] = context;
    const auto [width, left] = shape;
    const auto [frame, stack] = moment;
    if (frame < ink_fall)
    {
        return;
    }
    const std::int64_t row = std::int64_t{width} * unit;
    const auto within =
        static_cast<std::int32_t>(((std::int64_t{frame - ink_fall} * unit) / ink_drop_every) % row);
    const std::int32_t from = left * unit;
    const std::int32_t y =
        std::min(ink_bottom_of(grid) + unit + ink_line_below, std::int32_t{grid.rows} * unit);
    if (within > ink_line_least)
    {
        scene.strokes.push_back(IdleStroke{
            {from, y}, {from + within, y}, IdleTint::accent, static_cast<std::uint8_t>(opaque)});
    }
}

// ペン先: 上の行を左から右へなぞり（1 滴ごとに 1 升）、行の終わりの 2.5 升で緩んで左へ戻る。
[[nodiscard]] IdleNib ink_nib(std::uint32_t frame, IdlePlayGrid grid, InkShape shape) noexcept
{
    const auto [width, left] = shape;
    const std::int64_t row = std::int64_t{width} * unit;
    std::int64_t at = ((std::int64_t{frame} * unit) / ink_drop_every) % row;
    const std::int64_t back = row - ink_return;
    if (back > 0 && at > back)
    {
        const auto going = static_cast<std::int32_t>(((at - back) * unit) / ink_return);
        at = back - ((back * idle_smoothed(going)) / unit);
    }
    // 行の幅が 2.5 升より狭い格子では戻らずに右の端まで行くので、格子の右の端で止める。
    const std::int32_t x = std::min((left * unit) + static_cast<std::int32_t>(at) + (unit / 2),
                                    std::int32_t{grid.columns} * unit);
    return IdleNib{{x, ink_top_of(grid)}, ink_heading, static_cast<std::uint8_t>(opaque)};
}
} // namespace

IdlePlayScene idle_ink_scene(std::uint32_t seed, std::uint32_t frame, IdlePlayGrid grid,
                             std::span<const IdlePlayLine> lines)
{
    IdlePlayScene scene;
    const auto shape = ink_shape(grid);
    if (grid.columns == 0 || grid.rows == 0 || shape.first <= 0)
    {
        return scene;
    }
    const auto words = ink_words(seed, lines, shape.first);
    if (words.empty())
    {
        return scene;
    }
    const auto cycle = ink_cycle(words, shape.first);
    const auto stack = ink_stack(frame, shape.first);
    const InkContext context{grid, shape, {frame, stack}};
    const std::uint64_t newest =
        (std::uint64_t{frame} / ink_drop_every) / static_cast<std::uint64_t>(shape.first);
    const auto risen = static_cast<std::uint64_t>(stack / unit);
    const std::uint64_t oldest = risen > ink_rows_kept ? risen - ink_rows_kept : 0;
    for (std::uint64_t line = oldest; line <= newest; ++line)
    {
        const auto row = ink_row(words, shape.first, ink_start_of(cycle, line));
        add_row(scene, context, row.first, line);
    }
    add_bottom_line(scene, context);
    scene.nib = ink_nib(frame, grid, shape);
    return scene;
}
} // namespace nenenib::core
