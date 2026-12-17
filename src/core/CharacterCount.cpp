#include "CharacterCount.hpp"

#include <cstdint>

namespace nenenib::core
{
std::size_t character_count(std::string_view text) noexcept
{
    std::size_t count = 0;
    for (const char byte : text)
    {
        const auto unit = static_cast<std::uint8_t>(byte);
        const bool continuation = (unit & 0xC0U) == 0x80U;
        const bool line_break = unit == '\n' || unit == '\r';
        count += (continuation || line_break) ? 0U : 1U;
    }
    return count;
}

std::optional<std::size_t> document_character_count(const TextBuffer &text)
{
    if (text.size_bytes() > character_count_limit_bytes)
    {
        return std::nullopt;
    }
    std::size_t count = 0;
    for (const std::string_view segment : text.segments())
    {
        count += character_count(segment);
    }
    return count;
}
} // namespace nenenib::core
