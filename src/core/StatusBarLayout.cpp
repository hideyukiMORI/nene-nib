#include "StatusBarLayout.hpp"

#include "CommandLayout.hpp"
#include "DevicePixels.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace nenenib::core
{
namespace
{
constexpr std::int32_t band_height_dips = 28;
constexpr std::int32_t side_padding_dips = 12;
constexpr std::int32_t item_gap_dips = 16;
constexpr std::int32_t toggle_padding_dips = 2;
constexpr std::int32_t segment_width_dips = 44;
constexpr std::int32_t segment_height_dips = 20;
constexpr std::int32_t mode_width_dips = 72;
constexpr std::int32_t corner_radius_dips = 6;
constexpr std::int32_t segment_radius_dips = 4;
// 右の 4 項目の幅（行と桁・文字コード・改行・言語）。左から右へ並べた順に対応する。
// 文字コードは「UTF-8 BOM」「Shift_JIS」まで入る幅が要る（ADR 0010 の決定 14 で 44 → 72）。
// 言語は最も長い名前「javascript」「typescript」まで入る幅（ADR 0154 の決定 6）。
constexpr std::array<std::int32_t, status_item_count> item_width_dips{96, 72, 36, 72};
// 診断の件数の幅（ADR 0161 の決定 4）。E と W の和は上限の 1,000 件なので「E500 W500+」まで入る幅。
constexpr std::int32_t diagnostics_width_dips = 96;
// 言語サーバーの受けている文書の欄の幅（ADR 0160 の 2026-11-22 の追補）。件数と進み具合を並べ、
// 「cpp: indexing 12/345 3%」ほどまで入る幅で、長い文は renderer が欄の右で切る（件数は前にあり
// 切れない）。進み具合の有無で変えない（#1950 のレビュー R3）。
constexpr std::int32_t server_width_dips = 168;
// 表示形式の印（ADR 0140 の決定 3）。最初の項目の左 2 DIP から 24 DIP。案内は最初の項目の左
// 28 DIP で終わるので重ならない。
constexpr std::int32_t display_gap_dips = 2;
constexpr std::int32_t display_width_dips = 24;
// showcmd の欄と右の文（行と桁の文か表示形式の印）の間（#2356・採用案の絵の 10 px）。
constexpr std::int32_t command_gap_dips = 10;

[[nodiscard]] LayoutRect toggle_box(std::int32_t band_top, std::int32_t band_height,
                                    std::uint32_t dpi) noexcept
{
    const std::int32_t padding = to_pixels(toggle_padding_dips, dpi);
    const std::int32_t width = to_pixels(segment_width_dips, dpi) * 2 + padding * 3;
    const std::int32_t height = to_pixels(segment_height_dips, dpi) + padding * 2;
    const std::int32_t left = to_pixels(side_padding_dips, dpi);
    const std::int32_t top = band_top + (band_height - height) / 2;
    return LayoutRect{left, top, left + width, top + height};
}

// 言語の欄（右端・ADR 0154 の決定 6）の添字。
constexpr std::size_t language_item = status_item_count - 1;
// 文字コードと改行の欄の添字（status_items_for の順・ADR 0010 の追補 #1049 の決定 2 の (a)）。
constexpr std::size_t encoding_item = 1;
constexpr std::size_t line_ending_item = 2;

// 右から並べる。right は右端の項目（言語）の右端。folded なら言語の欄は右端の幅 0 の矩形で、ほかの
// 3 項目は言語が無いときの位置。
[[nodiscard]] std::array<LayoutRect, status_item_count>
item_rects(std::int32_t right, const LayoutRect &band, std::uint32_t dpi, bool folded) noexcept
{
    std::array<LayoutRect, status_item_count> rectangles{};
    for (std::size_t step = 0; step < status_item_count; ++step)
    {
        const std::size_t index = status_item_count - 1 - step;
        if (folded && index == language_item)
        {
            rectangles.at(index) = LayoutRect{right, band.top, right, band.bottom};
            continue;
        }
        const std::int32_t item = to_pixels(item_width_dips.at(index), dpi);
        rectangles.at(index) = LayoutRect{right - item, band.top, right, band.bottom};
        right -= item + to_pixels(item_gap_dips, dpi);
    }
    return rectangles;
}

// `:` の入力欄の右端（最初の項目の左から間の余白）が command_input_minimum_dip に届くか
// （ADR 0154 の決定 6）。言語と件数を畳むかの判断はこの式の 1 つ。
[[nodiscard]] bool reaches(const std::array<LayoutRect, status_item_count> &items,
                           std::uint32_t dpi) noexcept
{
    return items.front().left - to_pixels(item_gap_dips, dpi) >=
           to_pixels(command_input_minimum_dip, dpi);
}

// 右の 4 項目で入力欄が届かなければ言語の欄を畳む（ADR 0154 の決定 6・案内を消す ADR 0079 の
// 決定 9 より先）。
[[nodiscard]] std::array<LayoutRect, status_item_count>
fitted_item_rects(std::int32_t right, const LayoutRect &band, std::uint32_t dpi) noexcept
{
    const auto items = item_rects(right, band, dpi, false);
    return reaches(items, dpi) ? items : item_rects(right, band, dpi, true);
}

// 欄の幅の候補（広い順・0 は候補なし）。server は入らなければ件数の幅で試す（窓の幅だけで決まり、
// 進み具合の有無では変わらない）。
[[nodiscard]] std::array<std::int32_t, 2> server_item_dips(StatusServerItem item) noexcept
{
    switch (item)
    {
    case StatusServerItem::none:
        return {0, 0};
    case StatusServerItem::counts:
        return {diagnostics_width_dips, 0};
    case StatusServerItem::server:
        return {server_width_dips, diagnostics_width_dips};
    }
    return {0, 0};
}

// 件数の矩形と右の 4 項目（ADR 0161 の決定 4 の追補・R3-1）。件数はいちばん右で、出さないときは
// 右端 edge の幅 0 の矩形で間の余白も取らない。畳む順は言語 → 件数で、件数を置いて言語を畳んでも
// 入力欄が届かなければ件数も幅 0 にする。
[[nodiscard]] std::pair<LayoutRect, std::array<LayoutRect, status_item_count>>
counted_item_rects(std::int32_t edge, const LayoutRect &band, std::uint32_t dpi,
                   StatusServerItem item) noexcept
{
    for (const std::int32_t item_dips : server_item_dips(item))
    {
        if (item_dips <= 0)
        {
            break;
        }
        const LayoutRect diagnostics{edge - to_pixels(item_dips, dpi), band.top, edge, band.bottom};
        const auto items =
            fitted_item_rects(diagnostics.left - to_pixels(item_gap_dips, dpi), band, dpi);
        if (reaches(items, dpi))
        {
            return {diagnostics, items};
        }
    }
    return {LayoutRect{edge, band.top, edge, band.bottom}, fitted_item_rects(edge, band, dpi)};
}
} // namespace

StatusServerItem status_server_item(const DiagnosticCounts &counts, bool served) noexcept
{
    if (served)
    {
        return StatusServerItem::server;
    }
    return counted(counts) ? StatusServerItem::counts : StatusServerItem::none;
}

StatusBarLayout status_bar_layout(std::int32_t width, std::int32_t height, std::uint32_t dpi,
                                  const DiagnosticCounts &counts) noexcept
{
    return status_bar_layout(width, height, dpi, status_server_item(counts, false));
}

StatusBarLayout status_bar_layout(std::int32_t width, std::int32_t height, std::uint32_t dpi,
                                  StatusServerItem item) noexcept
{
    const std::int32_t band_height = to_pixels(band_height_dips, dpi);
    const std::int32_t top = std::max(height - band_height, 0);
    const LayoutRect band{0, top, width, height};
    const LayoutRect toggle = toggle_box(top, height - top, dpi);
    const std::int32_t padding = to_pixels(toggle_padding_dips, dpi);
    const std::int32_t segment = to_pixels(segment_width_dips, dpi);
    const LayoutRect ordinary{toggle.left + padding, toggle.top + padding,
                              toggle.left + padding + segment, toggle.bottom - padding};
    const std::int32_t vim_left = ordinary.right + padding;
    const std::int32_t mode_left = toggle.right + to_pixels(item_gap_dips, dpi);
    const auto [diagnostics, items] =
        counted_item_rects(width - to_pixels(side_padding_dips, dpi), band, dpi, item);
    return StatusBarLayout{
        .band = band,
        .toggle = toggle,
        .toggle_ordinary = ordinary,
        .toggle_vim = LayoutRect{vim_left, ordinary.top, vim_left + segment, ordinary.bottom},
        .mode = LayoutRect{mode_left, band.top, mode_left + to_pixels(mode_width_dips, dpi),
                           band.bottom},
        .items = items,
        .diagnostics = diagnostics,
        .display =
            LayoutRect{items.front().left - to_pixels(display_gap_dips + display_width_dips, dpi),
                       band.top, items.front().left - to_pixels(display_gap_dips, dpi),
                       band.bottom},
        .corner_radius = to_pixels(corner_radius_dips, dpi),
        .segment_radius = to_pixels(segment_radius_dips, dpi)};
}

StatusBarLayout status_bar_layout(std::int32_t width, std::int32_t height,
                                  std::uint32_t dpi) noexcept
{
    return status_bar_layout(width, height, dpi, StatusServerItem::none);
}

namespace
{
// 最初の項目の左端 left の左隣の表示形式の印の欄（status_bar_layout と同じ式）。
[[nodiscard]] LayoutRect display_beside(std::int32_t left, const LayoutRect &band,
                                        std::uint32_t dpi) noexcept
{
    return LayoutRect{left - to_pixels(display_gap_dips + display_width_dips, dpi), band.top,
                      left - to_pixels(display_gap_dips, dpi), band.bottom};
}
} // namespace

StatusBarLayout status_bar_fitted(const StatusBarLayout &layout, std::uint32_t dpi,
                                  std::int32_t mode_width, std::int32_t position_width) noexcept
{
    auto fitted = layout;
    auto &position = fitted.items.front();
    const auto limit = layout.mode.left + mode_width + to_pixels(status_text_gap_dips, dpi);
    // 文は枠の右端に揃う（右寄せ）。文の左端がモードの文から間を空けて入らなければ落とす。
    const auto text_left = position.right - position_width;
    position.left = text_left < limit ? position.right : std::min(position.left, text_left);
    fitted.display = display_beside(position.left, layout.band, dpi);
    if (fitted.display.left < limit)
    {
        fitted.display =
            LayoutRect{position.left, layout.band.top, position.left, layout.band.bottom};
    }
    return fitted;
}

LayoutRect status_command_area(const StatusBarLayout &fitted, std::uint32_t dpi,
                               StatusTextWidths widths, bool marked) noexcept
{
    const auto &position = fitted.items.front();
    const auto right = (marked && width_of(fitted.display) > 0 ? fitted.display.left
                                                               : position.right - widths.position) -
                       to_pixels(command_gap_dips, dpi);
    const auto left = right - to_pixels(status_command_width_dips, dpi);
    const auto limit = fitted.mode.left + widths.mode + to_pixels(status_text_gap_dips, dpi);
    if (width_of(position) <= 0 || left < limit)
    {
        return LayoutRect{position.left, fitted.band.top, position.left, fitted.band.bottom};
    }
    return LayoutRect{left, fitted.band.top, right, fitted.band.bottom};
}

LayoutRect status_after_mode(const StatusBarLayout &fitted, std::int32_t left, bool marked,
                             const LayoutRect &command) noexcept
{
    const auto beside = marked ? fitted.display.left : fitted.items.at(0).left;
    const auto right = width_of(command) > 0 ? std::min(beside, command.left) : beside;
    return LayoutRect{left, fitted.band.top, std::max(left, right), fitted.band.bottom};
}

StatusBarHit status_bar_hit(const StatusBarLayout &layout, std::int32_t x, std::int32_t y) noexcept
{
    if (contains(layout.toggle_ordinary, x, y))
    {
        return StatusBarHit::toggle_ordinary;
    }
    if (contains(layout.toggle_vim, x, y))
    {
        return StatusBarHit::toggle_vim;
    }
    if (contains(layout.items.at(encoding_item), x, y))
    {
        return StatusBarHit::encoding;
    }
    if (contains(layout.items.at(line_ending_item), x, y))
    {
        return StatusBarHit::line_ending;
    }
    return StatusBarHit::none;
}
} // namespace nenenib::core
