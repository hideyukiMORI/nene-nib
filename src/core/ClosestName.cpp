#include "ClosestName.hpp"

#include <algorithm>
#include <vector>

namespace nenenib::core
{
namespace
{
// 2 つの字の列の編集の距離（行を 1 本だけ持つ動的計画法）。
[[nodiscard]] std::size_t edit_distance(std::string_view left, std::string_view right)
{
    std::vector<std::size_t> row(right.size() + 1);
    for (std::size_t column = 0; column < row.size(); ++column)
    {
        row[column] = column;
    }
    for (std::size_t line = 1; line <= left.size(); ++line)
    {
        std::size_t diagonal = row[0];
        row[0] = line;
        for (std::size_t column = 1; column <= right.size(); ++column)
        {
            const std::size_t above = row[column];
            const std::size_t replaced = diagonal + (left[line - 1] == right[column - 1] ? 0 : 1);
            row[column] = std::min({above + 1, row[column - 1] + 1, replaced});
            diagonal = above;
        }
    }
    return row.back();
}

// 長さの差だけで上限を超えるか（距離を数えずに外す）。
[[nodiscard]] bool too_far_in_length(std::string_view left, std::string_view right) noexcept
{
    const std::size_t longer = std::max(left.size(), right.size());
    const std::size_t shorter = std::min(left.size(), right.size());
    return longer - shorter > closest_name_distance;
}
} // namespace

std::optional<std::string_view> closest_name(std::string_view typed,
                                             std::span<const std::string_view> names)
{
    std::optional<std::string_view> best;
    std::size_t best_distance = closest_name_distance + 1;
    for (const std::string_view name : names)
    {
        if (name == typed || too_far_in_length(typed, name))
        {
            continue;
        }
        const std::size_t distance = edit_distance(typed, name);
        if (distance < best_distance)
        {
            best = name;
            best_distance = distance;
        }
    }
    return best;
}
} // namespace nenenib::core
