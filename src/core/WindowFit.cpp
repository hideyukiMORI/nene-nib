// 起動の窓の位置の判定（ADR 0199 の決定 4）。
#include "WindowFit.hpp"

#include "DevicePixels.hpp"
#include "LayoutRect.hpp"
#include "TitleBarLayout.hpp"

#include <algorithm>
#include <cstdint>

namespace nenenib::core
{
namespace
{
constexpr std::int32_t coordinate_limit = 1'000'000;
constexpr std::int32_t size_limit = 100'000;
constexpr std::uint32_t dpi_minimum = 24;
constexpr std::uint32_t dpi_maximum = 2'400;
// つかめる帯の横の長さ（Folio ADR 0108 と同じ 160 DIP）。
constexpr std::int32_t grab_dips = 160;

// 大きさを記録の DPI から画面の DPI へ比で合わせる（64 bit で掛けてから割る・切り捨て）。
[[nodiscard]] std::int32_t scaled(std::int32_t pixels, std::uint32_t from,
                                  std::uint32_t to) noexcept
{
    return static_cast<std::int32_t>(static_cast<std::int64_t>(pixels) * to / from);
}

// 記録の上端の帯（title_bar_band_height）が縦にこの画面の作業領域へ入り、横に 160 DIP
// 以上重なるか。 width はこの画面の DPI に合わせた幅。
[[nodiscard]] bool band_grabbable(const WindowPlacement &recorded, std::int32_t width,
                                  const ScreenArea &screen) noexcept
{
    const LayoutRect &work = screen.work;
    const std::int32_t band = title_bar_band_height(screen.dpi);
    const bool band_inside = recorded.y >= work.top && recorded.y + band <= work.bottom;
    const std::int32_t overlap =
        std::min(recorded.x + width, work.right) - std::max(recorded.x, work.left);
    return band_inside && overlap >= to_pixels(grab_dips, screen.dpi);
}

// 記録をこの画面に置けるなら、その画面の DPI に合わせた矩形。
[[nodiscard]] std::optional<LayoutRect> placed_on(const WindowPlacement &recorded,
                                                  const ScreenArea &screen) noexcept
{
    if (screen.dpi == 0)
    {
        return std::nullopt;
    }
    const std::int32_t width = scaled(recorded.width, recorded.dpi, screen.dpi);
    const std::int32_t height = scaled(recorded.height, recorded.dpi, screen.dpi);
    const LayoutRect minimum = minimum_window(screen.dpi);
    const LayoutRect &work = screen.work;
    if (width < width_of(minimum) || height < height_of(minimum) || width > width_of(work) ||
        height > height_of(work) || !band_grabbable(recorded, width, screen))
    {
        return std::nullopt;
    }
    return LayoutRect{recorded.x, recorded.y, recorded.x + width, recorded.y + height};
}

// 記録をこの画面に置けるか（大きさも帯も見る）。
[[nodiscard]] bool fits_whole(const WindowPlacement &recorded, const ScreenArea &screen) noexcept
{
    return placed_on(recorded, screen).has_value();
}

// 最大化の記録の帯がこの画面に掛かるか（大きさは問わない・2026-12-06 の追補）。
[[nodiscard]] bool band_only(const WindowPlacement &recorded, const ScreenArea &screen) noexcept
{
    return screen.dpi != 0 &&
           band_grabbable(recorded, scaled(recorded.width, recorded.dpi, screen.dpi), screen);
}

// 記録の矩形（閉じたときの物理画素の矩形）がこの画面の作業領域に重なる面積。64 bit で掛ける。
[[nodiscard]] std::int64_t overlap_area(const WindowPlacement &recorded,
                                        const ScreenArea &screen) noexcept
{
    const LayoutRect &work = screen.work;
    const std::int64_t across = std::max<std::int64_t>(
        0, std::min(recorded.x + recorded.width, work.right) - std::max(recorded.x, work.left));
    const std::int64_t down = std::max<std::int64_t>(
        0, std::min(recorded.y + recorded.height, work.bottom) - std::max(recorded.y, work.top));
    return across * down;
}

// 置ける画面が 2 つ以上あるときの選び方の 1 本（#2207・ADR 0199 の 2026-12-07 の追補 3）:
// 置ける画面のうち、DPI が記録の DPI と同じ画面を先に採り（2 つ以上なら記録の矩形が最も広く
// 重なる画面）、無ければ記録の矩形が最も広く重なる画面。広さが同じなら列の順で先。無ければ空。
[[nodiscard]] std::optional<ScreenArea>
chosen_screen(const WindowPlacement &recorded, std::span<const ScreenArea> screens,
              bool (*fits)(const WindowPlacement &, const ScreenArea &) noexcept) noexcept
{
    std::optional<ScreenArea> best;
    bool best_same_dpi = false;
    std::int64_t best_area = 0;
    for (const ScreenArea &screen : screens)
    {
        if (!fits(recorded, screen))
        {
            continue;
        }
        const bool same_dpi = screen.dpi == recorded.dpi;
        const std::int64_t area = overlap_area(recorded, screen);
        const bool better = !best.has_value() || (same_dpi && !best_same_dpi) ||
                            (same_dpi == best_same_dpi && area > best_area);
        if (better)
        {
            best = screen;
            best_same_dpi = same_dpi;
            best_area = area;
        }
    }
    return best;
}
// 判定の答えが「記録どおり」ならその値（std::get_if で読む・例外の道を作らない）。
[[nodiscard]] std::optional<FittedWindow> fitted_of(const WindowFit &fit) noexcept
{
    const auto *const fitted = std::get_if<FittedWindow>(&fit);
    return fitted == nullptr ? std::nullopt : std::optional<FittedWindow>{*fitted};
}
} // namespace

bool window_placement_valid(const WindowPlacement &placement) noexcept
{
    const auto within = [](std::int32_t value, std::int32_t low, std::int32_t high) noexcept
    { return value >= low && value <= high; };
    return within(placement.x, -coordinate_limit, coordinate_limit) &&
           within(placement.y, -coordinate_limit, coordinate_limit) &&
           within(placement.width, 1, size_limit) && within(placement.height, 1, size_limit) &&
           placement.dpi >= dpi_minimum && placement.dpi <= dpi_maximum;
}

WindowFit window_fit(const std::optional<WindowPlacement> &recorded,
                     std::span<const ScreenArea> screens) noexcept
{
    if (!recorded.has_value())
    {
        return DefaultWindow{false};
    }
    const WindowPlacement &placement = recorded.value();
    if (!window_placement_valid(placement))
    {
        return DefaultWindow{false};
    }
    const auto screen = chosen_screen(placement, screens, fits_whole);
    const auto bounds = screen.has_value() ? placed_on(placement, screen.value()) : std::nullopt;
    if (screen.has_value() && bounds.has_value())
    {
        return FittedWindow{bounds.value(), screen.value().dpi, placement.maximized};
    }
    // 最大化の記録は、通常時の大きさが収まらなくても帯の掛かる画面で最大化する（通常時の矩形は
    // その画面の既定・ADR 0199 の 2026-12-06 の追補）。
    const auto zoomed =
        placement.maximized ? chosen_screen(placement, screens, band_only) : std::nullopt;
    if (zoomed.has_value())
    {
        return FittedWindow{default_window_bounds(zoomed.value()), zoomed.value().dpi, true};
    }
    return DefaultWindow{placement.maximized};
}

std::optional<FittedWindow> fullscreen_return(const WindowPlacement &entered,
                                              std::span<const ScreenArea> screens,
                                              const ScreenArea &current) noexcept
{
    const auto fitted = fitted_of(window_fit(entered, screens));
    const LayoutRect before{entered.x, entered.y, entered.x + entered.width,
                            entered.y + entered.height};
    if (fitted.has_value() && fitted.value().bounds == before &&
        fitted.value().maximized == entered.maximized)
    {
        return std::nullopt;
    }
    if (fitted.has_value())
    {
        return fitted;
    }
    return FittedWindow{default_window_bounds(current), current.dpi, entered.maximized};
}

LayoutRect default_window_bounds(const ScreenArea &screen) noexcept
{
    const std::int32_t width = to_pixels(default_window_width_dips, screen.dpi);
    const std::int32_t height = to_pixels(default_window_height_dips, screen.dpi);
    const LayoutRect &work = screen.work;
    const std::int32_t left = work.left + std::max(0, (width_of(work) - width) / 2);
    const std::int32_t top = work.top + std::max(0, (height_of(work) - height) / 2);
    return LayoutRect{left, top, left + width, top + height};
}
} // namespace nenenib::core
