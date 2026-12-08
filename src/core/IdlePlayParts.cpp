// 案の絵が分け合う部品（ADR 0203 の決定 4）。時計・乱数・libm に触れない（ARC-003 / ARC-007）。
#include "IdlePlayParts.hpp"

#include "DisplayWidth.hpp"
#include "IntegerHash.hpp"
#include "Offset.hpp"
#include "Utf8.hpp"
#include "VimCharacterBoundary.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

namespace nenenib::core
{
namespace
{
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

// 4 分の 1 周の正弦 × 256（0〜90 度を 16 等分した 17 点）。
constexpr std::array<std::int32_t, 17> quarter_wave{0,   25,  50,  74,  98,  121, 142, 162, 181,
                                                    198, 213, 226, 237, 245, 251, 255, 256};
} // namespace

std::uint32_t idle_random(std::uint32_t seed, std::uint32_t index) noexcept
{
    constexpr std::uint32_t golden = 0x9E3779B9U;
    return mixed32(seed ^ (index * golden));
}

IdleCells idle_cells(std::string_view text, std::int32_t limit)
{
    IdleCells cells;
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

std::int32_t idle_progress(std::uint32_t t, std::uint32_t span) noexcept
{
    if (span == 0 || t >= span)
    {
        return idle_unit;
    }
    return static_cast<std::int32_t>((t * static_cast<std::uint32_t>(idle_unit)) / span);
}

std::int32_t idle_smoothed(std::int32_t progress) noexcept
{
    const std::int64_t u = std::clamp(progress, 0, idle_unit);
    const std::int64_t unit = idle_unit;
    return static_cast<std::int32_t>(((3 * u * u * unit) - (2 * u * u * u)) / (unit * unit));
}

std::int32_t idle_wave(std::uint32_t turn) noexcept
{
    constexpr std::uint32_t quarter = 0x4000U;
    constexpr std::uint32_t step = quarter / 16U;
    const std::uint32_t angle = turn & 0xFFFFU;
    const std::uint32_t part = angle / quarter;
    const std::uint32_t within = angle % quarter;
    // 2 つ目と 4 つ目の 4 分の 1 は鏡に映し、後ろの半周は符号を返す。
    const std::uint32_t along = (part % 2U) == 0U ? within : quarter - within;
    const std::uint32_t index = along / step;
    const std::uint32_t rest = along % step;
    const std::int32_t low = quarter_wave.at(index);
    const std::int32_t high = quarter_wave.at(std::min<std::uint32_t>(index + 1U, 16U));
    const std::int32_t value =
        low + static_cast<std::int32_t>((std::int64_t{high - low} * rest) / step);
    return part >= 2U ? -value : value;
}
} // namespace nenenib::core
