#include "DeviceName.hpp"

#include "AsciiCase.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

namespace nenenib::core
{
namespace
{
// 装置の予約名（最初の `.` より前・ASCII の大小は畳む）。
// COM と LPT は後ろの 1 字を別に見る。
constexpr auto device_names =
    std::to_array<std::string_view>({"CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$"});
constexpr auto numbered_devices = std::to_array<std::string_view>({"COM", "LPT"});
// COM と LPT の後ろに付く上付きの ¹ ² ³（UTF-8）。
constexpr auto superscript_digits =
    std::to_array<std::string_view>({"\xC2\xB9", "\xC2\xB2", "\xC2\xB3"});

// 経路の最後の段 name の、最初の `.` か `:` より前（末尾の空白を落とす）。1 バイトずつ歩く（STL の
// 検索は Debug で memchr を core の外へ出す・ARC-003）。
[[nodiscard]] std::string_view device_stem(std::string_view name) noexcept
{
    std::size_t end = 0;
    while (end < name.size() && name[end] != '.' && name[end] != ':')
    {
        ++end;
    }
    std::string_view stem = name.substr(0U, end);
    while (!stem.empty() && stem.back() == ' ')
    {
        stem.remove_suffix(1U);
    }
    return stem;
}
} // namespace

bool device_name(std::string_view name) noexcept
{
    const std::string_view stem = device_stem(name);
    const auto named = [&stem](std::string_view listed)
    { return ascii_equal_ignoring_case(stem, listed); };
    if (std::ranges::any_of(device_names, named))
    {
        return true;
    }
    for (const std::string_view prefix : numbered_devices)
    {
        if (stem.size() <= prefix.size() || !ascii_prefix_ignoring_case(stem, prefix))
        {
            continue;
        }
        const std::string_view suffix = stem.substr(prefix.size());
        const bool digit = suffix.size() == 1U && suffix[0] >= '0' && suffix[0] <= '9';
        if (digit || std::ranges::contains(superscript_digits, suffix))
        {
            return true;
        }
    }
    return false;
}
} // namespace nenenib::core
