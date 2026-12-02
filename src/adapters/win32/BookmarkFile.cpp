#include "BookmarkFile.hpp"

#include "BookmarkCodec.hpp"
#include "LocalSettingsPath.hpp"
#include "ParentDirectory.hpp"
#include "Utf16.hpp"

#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
using Failure = application::FileBookmarksFailure;
} // namespace

BookmarkFilePath beside_settings_bookmark_file(std::string_view name)
{
    auto path = beside_local_settings(name);
    if (!path.has_value())
    {
        return std::unexpected(Failure::location_unavailable);
    }
    return std::move(path).value();
}

std::expected<std::vector<core::FilePath>, Failure> read_bookmark_file(application::FilePort &files,
                                                                       const BookmarkFilePath &path)
{
    if (!path)
    {
        return std::unexpected(path.error());
    }
    const auto bytes = files.read(path.value(), maximum_bookmark_bytes);
    if (!bytes)
    {
        if (bytes.error() == application::FileFailure::not_found)
        {
            return std::vector<core::FilePath>{};
        }
        if (bytes.error() == application::FileFailure::too_large)
        {
            return std::unexpected(Failure::too_large);
        }
        return std::unexpected(Failure::unreadable);
    }
    return decode_bookmark_paths(bytes.value().view());
}

std::expected<void, Failure> write_bookmark_file(application::FilePort &files,
                                                 const BookmarkFilePath &path,
                                                 const std::vector<core::FilePath> &paths)
{
    if (!path)
    {
        return std::unexpected(path.error());
    }
    const auto bytes = encode_bookmark_paths(paths);
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    const auto wide = core::to_utf16(path.value().text());
    if (!wide || !ensure_parent_directory(wide.value()))
    {
        return std::unexpected(Failure::unwritable);
    }
    if (!files.write(path.value(), bytes.value()))
    {
        return std::unexpected(Failure::unwritable);
    }
    return {};
}
} // namespace nenenib::adapters::win32
