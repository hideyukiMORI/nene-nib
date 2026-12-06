#include "Win32WindowPlacementAdapter.hpp"

#include "LocalSettingsPath.hpp"
#include "ParentDirectory.hpp"
#include "Utf16.hpp"
#include "WindowPlacementCodec.hpp"

#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
using Failure = application::WindowPlacementFailure;
} // namespace

std::expected<core::FilePath, Failure> local_window_placement_path()
{
    auto path = beside_local_settings("window.v1");
    if (!path.has_value())
    {
        return std::unexpected(Failure::location_unavailable);
    }
    return std::move(path).value();
}

Win32WindowPlacementAdapter::Win32WindowPlacementAdapter(
    application::FilePort &files, std::expected<core::FilePath, Failure> path)
    : files_(files), path_(std::move(path))
{
}

std::expected<application::WindowMemory, Failure> Win32WindowPlacementAdapter::read()
{
    if (!path_)
    {
        return std::unexpected(path_.error());
    }
    const auto bytes = files_.read(path_.value(), maximum_window_placement_bytes);
    if (!bytes)
    {
        if (bytes.error() == application::FileFailure::not_found)
        {
            return application::WindowMemory{};
        }
        if (bytes.error() == application::FileFailure::too_large)
        {
            return std::unexpected(Failure::too_large);
        }
        return std::unexpected(Failure::unreadable);
    }
    return decode_window_memory(bytes.value().view());
}

std::expected<void, Failure>
Win32WindowPlacementAdapter::write(const application::WindowMemory &memory)
{
    if (!path_)
    {
        return std::unexpected(path_.error());
    }
    const auto wide = core::to_utf16(path_.value().text());
    if (!wide || !ensure_parent_directory(wide.value()))
    {
        return std::unexpected(Failure::unwritable);
    }
    if (!files_.write(path_.value(), encode_window_memory(memory)))
    {
        return std::unexpected(Failure::unwritable);
    }
    return {};
}
} // namespace nenenib::adapters::win32
