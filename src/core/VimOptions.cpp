#include "VimOptions.hpp"

#include "FeatureCosts.hpp"
#include "VimOptionTable.hpp"

#include <algorithm>
#include <cstddef>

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

// Vim の端末の option の名前（`t_` と英数字 2 つ・`:h terminal-options`）。
[[nodiscard]] bool terminal_option(std::string_view name) noexcept
{
    constexpr std::size_t terminal_name_size = 4;
    return name.size() == terminal_name_size && name.starts_with("t_") &&
           std::ranges::all_of(name.substr(2),
                               [](char letter)
                               {
                                   return (letter >= 'a' && letter <= 'z') ||
                                          (letter >= 'A' && letter <= 'Z') ||
                                          (letter >= '0' && letter <= '9');
                               });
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
    if (terminal_option(name))
    {
        // 端末の option（`t_vb` など・Vim は `:set all`
        // に並べない）は名前の表に無く、どれも文字列の
        // 効き目の無い物（#2336）。行の名前は打った名前を指す。
        return VimOptionRow{.name = name,
                            .short_name = "",
                            .type = VimOptionType::text,
                            .treatment = VimOptionTreatment::inert,
                            .vim_default = "",
                            .vim_default_known = false,
                            .values = "",
                            .empty = true,
                            .nib_value = "",
                            .nib_value_known = false,
                            .nib_only = false,
                            .negative = false};
    }
    const auto found = std::ranges::find_if(vim_option_table, [name](const VimOptionRow &row)
                                            { return row.name == name || row.short_name == name; });
    return found == vim_option_table.end() ? std::nullopt : std::optional{*found};
}

bool vim_option_known(std::string_view name) noexcept
{
    return vim_option_named(name).has_value() || listed_feature(name);
}

std::vector<std::string> vim_option_suggestions(TypingSoundMaterial material)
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
        if (row.storage == FeatureStorage::listed && feature_offered(row.feature, material) &&
            !vim_option_named(row.name).has_value())
        {
            append_spellings(names, row.name, true);
        }
    }
    return names;
}
} // namespace nenenib::core
