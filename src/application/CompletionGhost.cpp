#include "CompletionGhost.hpp"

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
    const std::string_view line = rest.substr(0, rest.find_first_of("\r\n"));
    if (line.empty())
    {
        return std::nullopt;
    }
    return std::string(line);
}
} // namespace nenenib::application
