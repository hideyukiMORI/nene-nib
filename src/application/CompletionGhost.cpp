#include "CompletionGhost.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::application
{
std::optional<std::string> ghost_remainder(std::string_view typed, std::string_view inserted)
{
    if (!inserted.starts_with(typed))
    {
        return std::nullopt;
    }
    const std::string_view rest = inserted.substr(typed.size());
    // 改行の探しは find_if（find_first_of は MSVC STL で memchr を引き、ARC-003 の許可の外）。
    const auto end =
        std::ranges::find_if(rest, [](char byte) { return byte == '\r' || byte == '\n'; });
    const std::string_view line(rest.begin(), end);
    if (line.empty())
    {
        return std::nullopt;
    }
    return std::string(line);
}
} // namespace nenenib::application
