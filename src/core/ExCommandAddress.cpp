#include "ExCommandAddress.hpp"

#include <algorithm>

namespace nenenib::core
{
namespace
{
[[nodiscard]] bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}
} // namespace

ExAddressKind ex_address_kind(std::string_view command) noexcept
{
    const auto end = std::ranges::find_if_not(command, is_letter);
    const std::string_view name =
        command.substr(0, static_cast<std::size_t>(end - command.begin()));
    const auto row = std::ranges::find_if(
        ex_command_addresses, [name](const ExCommandAddress &entry)
        { return name.size() >= entry.shortest && entry.name.starts_with(name); });
    return row == ex_command_addresses.end() ? ExAddressKind::lines : row->kind;
}
} // namespace nenenib::core
