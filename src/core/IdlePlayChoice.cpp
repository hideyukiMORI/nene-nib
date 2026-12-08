// どの案を出すかの選び（ADR 0203 の決定 3・7.1・段 2）。時計・乱数に触れない（ARC-007）。
#include "IdlePlayChoice.hpp"

#include "FeatureCosts.hpp"
#include "IntegerHash.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace nenenib::core
{
std::vector<IdlePlayKind> idle_play_kinds(const EditorSettings &settings)
{
    std::vector<IdlePlayKind> kinds;
    for (const IdlePlayKind kind : idle_play_kind_order)
    {
        if (feature_enabled(settings, idle_play_feature(kind)))
        {
            kinds.push_back(kind);
        }
    }
    return kinds;
}

bool idle_play_any_kind(const EditorSettings &settings) noexcept
{
    return std::ranges::any_of(idle_play_kind_order, [&settings](IdlePlayKind kind)
                               { return feature_enabled(settings, idle_play_feature(kind)); });
}

std::optional<IdlePlayKind> idle_play_kind_chosen(std::span<const IdlePlayKind> kinds,
                                                  std::uint32_t seed,
                                                  std::optional<IdlePlayKind> last)
{
    std::vector<IdlePlayKind> choices(kinds.begin(), kinds.end());
    if (choices.size() > 1 && last.has_value())
    {
        std::erase(choices, last.value());
    }
    if (choices.empty())
    {
        return std::nullopt;
    }
    return choices.at(mixed32(seed) % choices.size());
}
} // namespace nenenib::core
