#include "EditsFit.hpp"

#include <cstddef>

namespace nenenib::core
{
bool edits_fit(const TextBuffer &text, std::span<const VimBlockEdit> edits,
               std::size_t limit) noexcept
{
    std::size_t added = 0;
    std::size_t removed = 0;
    for (const VimBlockEdit &edit : edits)
    {
        added += edit.utf8.size();
        removed += edit.range.end.value - edit.range.begin.value;
    }
    const std::size_t kept = text.size_bytes() - removed;
    return kept <= limit && added <= limit - kept;
}
} // namespace nenenib::core
