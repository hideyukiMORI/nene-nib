#include "SettingsPaths.hpp"

#include <cstddef>
#include <expected>
#include <string>
#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
using ParsedPath = std::expected<core::FilePath, core::TextFailure>;

[[nodiscard]] ParsedPath named_path(std::string_view folder, std::size_t index)
{
    const auto version = static_cast<SettingsVersion>(index);
    return core::FilePath::parse(std::string(folder) + "settings.v" +
                                 std::string(settings_version_text(version)));
}

template <std::size_t... Index>
[[nodiscard]] std::expected<SettingsPaths, core::TextFailure>
paths_of(std::string_view folder, std::index_sequence<Index...> /*versions*/)
{
    std::array<ParsedPath, settings_version_count> parsed{named_path(folder, Index)...};
    for (const auto &path : parsed)
    {
        if (!path)
        {
            return std::unexpected(path.error());
        }
    }
    return SettingsPaths{{std::move(parsed.at(Index)).value()...}};
}
} // namespace

const core::FilePath &settings_path(const SettingsPaths &paths, SettingsVersion version)
{
    return paths.files.at(static_cast<std::size_t>(std::to_underlying(version)));
}

std::expected<SettingsPaths, core::TextFailure> settings_paths_in(std::string_view folder)
{
    return paths_of(folder, std::make_index_sequence<settings_version_count>{});
}
} // namespace nenenib::adapters::win32
