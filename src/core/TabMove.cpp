#include "TabMove.hpp"

#include "ExTabMoveBy.hpp"

#include <cstddef>
#include <optional>
#include <utility>

namespace nenenib::core
{
namespace
{
// N 番目のタブの後ろ（N は動かす前に数える）。
[[nodiscard]] std::optional<std::size_t> after(std::size_t number, std::size_t active,
                                               std::size_t tab_count) noexcept
{
    if (number > tab_count)
    {
        return std::nullopt;
    }
    return number <= active ? number : number - 1;
}

// 右へ N 個（0 と帯の外は失敗）。
[[nodiscard]] std::optional<std::size_t> right(std::size_t number, std::size_t active,
                                               std::size_t tab_count) noexcept
{
    if (number == 0 || number >= tab_count - active)
    {
        return std::nullopt;
    }
    return active + number;
}

// 左へ N 個（0 と帯の外は失敗）。
[[nodiscard]] std::optional<std::size_t> left(std::size_t number, std::size_t active) noexcept
{
    if (number == 0 || number > active)
    {
        return std::nullopt;
    }
    return active - number;
}
} // namespace

std::optional<std::size_t> tab_moved_to(const ExTabMove &move, std::size_t active,
                                        std::size_t tab_count) noexcept
{
    switch (move.by)
    {
    case ExTabMoveBy::after:
        return after(move.number, active, tab_count);
    case ExTabMoveBy::right:
        return right(move.number, active, tab_count);
    case ExTabMoveBy::left:
        return left(move.number, active);
    case ExTabMoveBy::last:
        return tab_count - 1;
    }
    std::unreachable();
}
} // namespace nenenib::core
