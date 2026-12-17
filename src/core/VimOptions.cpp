#include "VimOptions.hpp"

#include "FeatureCosts.hpp"
#include "VimOptionTable.hpp"

#include <algorithm>

namespace nenenib::core
{
namespace
{
[[nodiscard]] bool listed_feature(std::string_view name) noexcept
{
    return std::ranges::any_of(
        feature_costs, [name](const FeatureCost &row)
        { return row.storage == FeatureStorage::listed && row.name == name; });
}

[[nodiscard]] bool suggested(const VimOptionRow &row) noexcept
{
    return row.treatment == VimOptionTreatment::active ||
           row.treatment == VimOptionTreatment::reserved;
}

void append_spellings(std::vector<std::string> &names, std::string_view name, bool flag)
{
    names.emplace_back(name);
    if (flag)
    {
        names.push_back("no" + std::string(name));
    }
}
} // namespace

std::optional<VimOptionRow> vim_option_named(std::string_view name) noexcept
{
    if (name.empty())
    {
        return std::nullopt;
    }
    const auto found = std::ranges::find_if(vim_option_table, [name](const VimOptionRow &row)
                                            { return row.name == name || row.short_name == name; });
    return found == vim_option_table.end() ? std::nullopt : std::optional{*found};
}

bool vim_option_known(std::string_view name) noexcept
{
    return vim_option_named(name).has_value() || listed_feature(name);
}

std::vector<std::string> vim_option_suggestions()
{
    std::vector<std::string> names;
    for (const VimOptionRow &row : vim_option_table)
    {
        if (!suggested(row))
        {
            continue;
        }
        const bool flag = row.type == VimOptionType::flag;
        append_spellings(names, row.name, flag);
        if (!row.short_name.empty())
        {
            append_spellings(names, row.short_name, flag);
        }
    }
    for (const FeatureCost &row : feature_costs)
    {
        if (row.storage == FeatureStorage::listed && !vim_option_named(row.name).has_value())
        {
            append_spellings(names, row.name, true);
        }
    }
    return names;
}
} // namespace nenenib::core
