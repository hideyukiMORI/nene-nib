#include "FontValueCandidates.hpp"

#include "AsciiCase.hpp"
#include "FontSize.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{
namespace
{
void append_families(std::vector<std::string> &candidates, std::string_view typed,
                     const FontFamilies &fonts)
{
    for (const auto &name : fonts.names())
    {
        if (ascii_prefix_ignoring_case(name, typed))
        {
            candidates.push_back(std::string(guifont_command) + name);
        }
    }
}

void append_sizes(std::vector<std::string> &candidates, std::string_view typed)
{
    for (const auto size : font_size_steps())
    {
        auto value = font_size_text(size);
        if (value.starts_with(typed))
        {
            candidates.push_back(std::string(fontsize_command) + value);
        }
    }
}
} // namespace

std::vector<std::string> font_value_candidates(std::string_view prefix, const FontFamilies &fonts)
{
    std::vector<std::string> candidates;
    if (prefix.starts_with(guifont_command))
    {
        append_families(candidates, prefix.substr(guifont_command.size()), fonts);
    }
    if (prefix.starts_with(fontsize_command))
    {
        append_sizes(candidates, prefix.substr(fontsize_command.size()));
    }
    return candidates;
}

bool font_value_command(std::string_view command) noexcept
{
    return command.starts_with(fontsize_command) || command.starts_with(guifont_command);
}

bool listed_font_value(std::string_view command, const FontFamilies &fonts)
{
    const auto listed = font_value_candidates(command, fonts);
    return std::ranges::find(listed, command) != listed.end();
}
} // namespace nenenib::core
