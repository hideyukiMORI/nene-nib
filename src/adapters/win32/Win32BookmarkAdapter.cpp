#include "Win32BookmarkAdapter.hpp"

#include "BookmarkFile.hpp"

#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
using Failure = application::FileBookmarksFailure;
} // namespace

std::expected<core::FilePath, Failure> local_bookmark_path()
{
    return beside_settings_bookmark_file("bookmarks.v1");
}

Win32BookmarkAdapter::Win32BookmarkAdapter(application::FilePort &files,
                                           std::expected<core::FilePath, Failure> path)
    : files_(files), path_(std::move(path))
{
}

std::expected<application::FileBookmarks, Failure> Win32BookmarkAdapter::read()
{
    auto paths = read_bookmark_file(files_, path_);
    if (!paths)
    {
        return std::unexpected(paths.error());
    }
    return application::FileBookmarks{std::move(paths).value()};
}

std::expected<void, Failure>
Win32BookmarkAdapter::write(const application::FileBookmarks &bookmarks)
{
    return write_bookmark_file(files_, path_, bookmarks.files);
}
} // namespace nenenib::adapters::win32
