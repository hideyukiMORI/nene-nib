#include "VimMatchCycle.hpp"

namespace nenenib::core
{
std::size_t vim_cycled_step(std::optional<VimMatchCycle> &cycle, Offset at, std::size_t step,
                            std::size_t count) noexcept
{
    if (!cycle.has_value())
    {
        cycle = VimMatchCycle{at, at, step};
        return step;
    }
    VimMatchCycle &seen = cycle.value();
    if (seen.anchor == at || seen.first == at)
    {
        const std::size_t length = seen.anchor == at ? step - seen.anchored : step;
        const std::size_t remaining = count - 1U - step;
        return step + (remaining / length) * length;
    }
    if (step >= seen.anchored * 2U)
    {
        seen.anchor = at;
        seen.anchored = step;
    }
    return step;
}
} // namespace nenenib::core
