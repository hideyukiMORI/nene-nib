// B「ペン先が走る」の絵（ADR 0203 の決定 4・段 1）。行の番号 = frame ÷ 1 行の周期、書いた字数 =
// 余り ÷ 1 字の frame 数、の閉じた式で、過去の frame を覚えない。時計・乱数・libm に触れない
// （ARC-003 / ARC-007）。
#include "IdlePlayScenes.hpp"

#include "DisplayWidth.hpp"
#include "IntegerHash.hpp"
#include "Offset.hpp"
#include "Utf8.hpp"
#include "VimCharacterBoundary.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
// 升の固定小数の 1（ADR 0203 の決定 4）。
constexpr std::int32_t unit = 256;
constexpr std::uint32_t opaque = 255;
// 時の表（frame・1 秒に 60）。1 行の周期・飛んで来る・1 字を書く・去る・書き終えてから消し始める
// まで・1 字を消す。動く案のページ（D:/NeNeNib/outputs/20261207/idle-play/）の B の値。
constexpr std::uint32_t pen_period = 118;
constexpr std::uint32_t pen_arrive = 34;
constexpr std::uint32_t pen_per_glyph = 3;
constexpr std::uint32_t pen_leave = 34;
constexpr std::uint32_t pen_hold = 78;
constexpr std::uint32_t pen_erase_per_glyph = 2;
// 同時に生きている行の数（今の行と前の 3 行）。
constexpr std::uint32_t pen_words_alive = 4;
// 行の位置: 上の余白の行・縦の帯の数・左右の余白の升。
constexpr std::int32_t pen_top_rows = 2;
constexpr std::int32_t pen_bands = 3;
constexpr std::int32_t pen_side_cells = 2;
// 線の始まりと終わりの字からのはみ出し（升の 0.4 と 0.3）と、行の下端からの線の下がり（約 0.14）。
constexpr std::int32_t pen_start_before = 102;
constexpr std::int32_t pen_end_after = 77;
constexpr std::int32_t pen_line_below = 36;
// 線の長さがこれより短ければ描かない（升の 1/64）。
constexpr std::int32_t pen_line_least = 4;
// ペン先が飛んで来る所（線の始まりから左へ 11 升・上へ 4 行）と去る先（線の終わりから右へ 16 升・
// 上へ 2.7 行・右へは加速する）。
constexpr IdlePoint pen_arrive_from{-11 * unit, -4 * unit};
constexpr IdlePoint pen_leave_to{16 * unit, -((unit * 27) / 10)};
// ペン先の向き（真下から右回りに 0.62 rad・先端は左下を向く・長さ 256）。
constexpr IdlePoint pen_heading{-149, 208};
// 乱数の欄（行・列・最初の行の選び）。
constexpr std::uint32_t pick_row = 1;
constexpr std::uint32_t pick_column = 2;
constexpr std::uint32_t picks_per_word = 4;

// 1 字（Vim の 1 文字の UTF-8・行の文字列を指す）と、行の始まりからの升（全角は 2 升）。
using PenCell = std::pair<std::string_view, std::int32_t>;
// 字の列と、全部の升の幅。
using PenCells = std::pair<std::vector<PenCell>, std::int32_t>;
// 1 行の線の始まりと終わりの x（升の固定小数）。
using PenSpan = std::pair<std::int32_t, std::int32_t>;
// 行の番号と、その行が始まってからの frame。
using PenTurn = std::pair<std::uint32_t, std::uint32_t>;
// 行が始まってからの frame と、線の尾の x。
using PenMoment = std::pair<std::uint32_t, std::int32_t>;

// 種 seed の i 番目の乱数（ADR 0203 の決定 4 の形）。
[[nodiscard]] std::uint32_t random_of(std::uint32_t seed, std::uint32_t index) noexcept
{
    constexpr std::uint32_t golden = 0x9E3779B9U;
    return mixed32(seed ^ (index * golden));
}

[[nodiscard]] std::int32_t cells_of(char32_t character) noexcept
{
    switch (display_width(character))
    {
    case DisplayWidth::zero:
        return 0;
    case DisplayWidth::wide:
        return 2;
    case DisplayWidth::single:
    case DisplayWidth::unprintable:
    case DisplayWidth::hex:
        return 1;
    }
    std::unreachable();
}

// text の字を limit 升まで並べる。1 字は Vim の 1 文字（幅 0 の字は前の字に付く・ADR 0053 の
// vim_character_end の 1 本・結合文字の表を別に持たない）で、升は先頭の code point の幅。行頭の
// 孤立した幅 0 の字は 1 升に置く（重ねない）。
[[nodiscard]] PenCells pen_cells(std::string_view text, std::int32_t limit)
{
    PenCells cells;
    for (Offset at{0}; at.value < text.size();)
    {
        const Offset end = vim_character_end(text, at);
        const std::int32_t width = std::max(cells_of(code_point_at(text, at)), 1);
        if (cells.second + width > limit)
        {
            break;
        }
        cells.first.emplace_back(text.substr(at.value, end.value - at.value), cells.second);
        cells.second += width;
        at = end;
    }
    return cells;
}

// k 番目の行の位置（升・x は列・y は行）。格子が 5 行以上なら上の 2 行を空け、縦を 3 つの帯に分けて
// 順に使う。列は左右に 2 升以上を残す。入らない格子では寄せる。
[[nodiscard]] IdlePoint pen_place(std::uint32_t seed, std::uint32_t k, IdlePlayGrid grid,
                                  std::int32_t width) noexcept
{
    const std::int32_t rows = grid.rows;
    const std::int32_t room = grid.columns - width;
    const std::uint32_t base = k * picks_per_word;
    std::int32_t row = static_cast<std::int32_t>(k % static_cast<std::uint32_t>(rows));
    if (rows > pen_top_rows + pen_bands)
    {
        const std::int32_t band = std::max(1, (rows - (2 * pen_top_rows)) / pen_bands);
        const auto lane = static_cast<std::int32_t>(k % static_cast<std::uint32_t>(pen_bands));
        const auto inside = static_cast<std::int32_t>(random_of(seed, base + pick_row) %
                                                      static_cast<std::uint32_t>(band));
        row = std::min(pen_top_rows + (lane * band) + inside, rows - 1);
    }
    std::int32_t column = std::max(room / 2, 0);
    if (room > 2 * pen_side_cells)
    {
        const auto spread = static_cast<std::uint32_t>(room - (2 * pen_side_cells));
        column = pen_side_cells +
                 static_cast<std::int32_t>(random_of(seed, base + pick_column) % spread);
    }
    return IdlePoint{column, row};
}

// 線の始まりと終わり（格子の中に収める）。
[[nodiscard]] PenSpan pen_span(IdlePoint place, std::int32_t width, IdlePlayGrid grid) noexcept
{
    const std::int32_t right = std::int32_t{grid.columns} * unit;
    return {std::clamp((place.x * unit) - pen_start_before, 0, right),
            std::clamp(((place.x + width) * unit) + pen_end_after, 0, right)};
}

// 0〜256 の進み（t / span・span が 0 なら 256）。
[[nodiscard]] std::int32_t progress_of(std::uint32_t t, std::uint32_t span) noexcept
{
    if (span == 0 || t >= span)
    {
        return unit;
    }
    return static_cast<std::int32_t>((t * static_cast<std::uint32_t>(unit)) / span);
}

// 出だしが速く着く手前で緩む進み（1 − (1 − u)³・0〜256）。
[[nodiscard]] std::int32_t eased_of(std::int32_t progress) noexcept
{
    const std::int32_t rest = unit - progress;
    return unit - ((rest * rest * rest) / (unit * unit));
}

// 線の始まりから終わりへ progress（0〜256）だけ進んだ x。
[[nodiscard]] std::int32_t between(PenSpan span, std::int32_t progress) noexcept
{
    const std::int64_t length = std::int64_t{span.second} - std::int64_t{span.first};
    return span.first + static_cast<std::int32_t>((length * progress) / unit);
}

// 線の頭（書いている所）と尾（消している所）。
[[nodiscard]] std::int32_t pen_head(std::uint32_t t, std::uint32_t count, PenSpan span) noexcept
{
    if (t < pen_arrive)
    {
        return span.first;
    }
    return between(span, progress_of(t - pen_arrive, count * pen_per_glyph));
}

[[nodiscard]] std::int32_t pen_tail(std::uint32_t t, std::uint32_t count, PenSpan span) noexcept
{
    const std::uint32_t erasing = pen_arrive + (count * pen_per_glyph) + pen_hold;
    if (t < erasing)
    {
        return span.first;
    }
    return between(span, progress_of(t - erasing, count * pen_erase_per_glyph));
}

// ペン先（飛んで来る・書いている・去る）。去り終えたら値なし。
[[nodiscard]] std::optional<IdleNib> pen_nib(std::uint32_t t, std::uint32_t count, PenSpan span,
                                             std::int32_t line) noexcept
{
    if (t < pen_arrive)
    {
        const auto eased = eased_of(progress_of(t, pen_arrive));
        const std::int32_t away = unit - eased;
        return IdleNib{
            {span.first + ((pen_arrive_from.x * away) / unit),
             line + ((pen_arrive_from.y * away) / unit)},
            pen_heading,
            static_cast<std::uint8_t>((eased * static_cast<std::int32_t>(opaque)) / unit)};
    }
    const std::uint32_t written = pen_arrive + (count * pen_per_glyph);
    if (t < written)
    {
        return IdleNib{{pen_head(t, count, span), line}, pen_heading, opaque};
    }
    if (t >= written + pen_leave)
    {
        return std::nullopt;
    }
    const auto gone = progress_of(t - written, pen_leave);
    return IdleNib{
        {span.second + ((pen_leave_to.x * gone * gone) / (unit * unit)),
         line + ((pen_leave_to.y * gone) / unit)},
        pen_heading,
        static_cast<std::uint8_t>(opaque - static_cast<std::uint32_t>(
                                               std::min(gone, static_cast<std::int32_t>(opaque))))};
}

// 書いた字（線の尾が過ぎた字は薄れて消える）。
void add_glyphs(IdlePlayScene &scene, const PenCells &cells, PenMoment moment, IdlePoint place)
{
    const auto [t, tail] = moment;
    for (std::size_t index = 0; index < cells.first.size(); ++index)
    {
        const auto &[character, offset] = cells.first.at(index);
        const auto shown = pen_arrive + (static_cast<std::uint32_t>(index + 1U) * pen_per_glyph);
        const std::int32_t x = (place.x + offset) * unit;
        const std::int32_t gone =
            tail > x ? (std::min(tail - x, unit) * static_cast<std::int32_t>(opaque)) / unit : 0;
        if (t < shown || character == " " || gone >= static_cast<std::int32_t>(opaque))
        {
            continue;
        }
        scene.glyphs.push_back(
            IdleGlyph{std::string{character},
                      {x, place.y * unit},
                      IdleTint::text,
                      static_cast<std::uint8_t>(opaque - static_cast<std::uint32_t>(gone))});
    }
}

// 1 行の字の枠（左右に 2 升を残す・入らない格子では全幅）。
[[nodiscard]] std::int32_t pen_room(IdlePlayGrid grid) noexcept
{
    const std::int32_t columns = grid.columns;
    return columns > 2 * pen_side_cells ? columns - (2 * pen_side_cells) : columns;
}

// 行の番号 k の行を、その行が始まってから t frame の姿で描く（線・字・ペン先）。消え終えた行は空。
[[nodiscard]] IdlePlayScene pen_word(std::uint32_t seed, PenTurn turn, IdlePlayGrid grid,
                                     std::string_view text)
{
    IdlePlayScene word;
    const auto [k, t] = turn;
    const auto cells = pen_cells(text, pen_room(grid));
    const auto count = static_cast<std::uint32_t>(cells.first.size());
    if (count == 0 || t > pen_arrive + (count * (pen_per_glyph + pen_erase_per_glyph)) + pen_hold)
    {
        return word;
    }
    const auto place = pen_place(seed, k, grid, cells.second);
    const auto span = pen_span(place, cells.second, grid);
    const std::int32_t line =
        std::min(((place.y + 1) * unit) + pen_line_below, std::int32_t{grid.rows} * unit);
    const auto head = pen_head(t, count, span);
    const auto tail = pen_tail(t, count, span);
    if (head > tail + pen_line_least)
    {
        word.strokes.push_back(IdleStroke{{tail, line}, {head, line}, IdleTint::accent, opaque});
    }
    add_glyphs(word, cells, {t, tail}, place);
    word.nib = pen_nib(t, count, span, line);
    return word;
}

// 1 行の絵を全体へ足す（字は格子の升の数まで・線は idle_play_stroke_limit
// まで・ペン先は新しい行）。
void merged(IdlePlayScene &scene, IdlePlayScene &&word, std::size_t glyph_limit)
{
    for (auto &glyph : word.glyphs)
    {
        if (scene.glyphs.size() < glyph_limit)
        {
            scene.glyphs.push_back(glyph);
        }
    }
    if (!word.strokes.empty() && scene.strokes.size() < idle_play_stroke_limit)
    {
        scene.strokes.push_back(word.strokes.front());
    }
    if (word.nib.has_value())
    {
        scene.nib = word.nib;
    }
}
} // namespace

IdlePlayScene idle_pen_scene(std::uint32_t seed, std::uint32_t frame, IdlePlayGrid grid,
                             std::span<const IdlePlayLine> lines)
{
    IdlePlayScene scene;
    if (grid.columns == 0 || grid.rows == 0 || lines.empty())
    {
        return scene;
    }
    const std::uint32_t newest = frame / pen_period;
    const std::uint32_t oldest = newest >= pen_words_alive - 1 ? newest - (pen_words_alive - 1) : 0;
    const std::uint32_t first_line = random_of(seed, 0);
    for (std::uint32_t k = oldest; k <= newest; ++k)
    {
        const auto &line = lines.subspan((first_line + k) % lines.size(), 1).front();
        merged(scene, pen_word(seed, {k, frame - (k * pen_period)}, grid, line.text),
               std::size_t{grid.columns} * std::size_t{grid.rows});
    }
    return scene;
}
} // namespace nenenib::core
