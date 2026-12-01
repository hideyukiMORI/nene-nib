#include "Win32FolderBookmarkAdapter.hpp"

#include "BookmarkFile.hpp"

#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
using Failure = application::FileBookmarksFailure;
} // namespace

std::expected<core::FilePath, Failure> local_folder_bookmark_path()
{
    return beside_settings_bookmark_file("folders.v1");
}

Win32FolderBookmarkAdapter::Win32FolderBookmarkAdapter(application::FilePort &files,
                                                       std::expected<core::FilePath, Failure> path)
    : files_(files), path_(std::move(path))
{
}

std::expected<application::FolderBookmarks, Failure> Win32FolderBookmarkAdapter::read()
{
    auto paths = read_bookmark_file(files_, path_);
    if (!paths)
    {
        return std::unexpected(paths.error());
    }
    return application::FolderBookmarks{std::move(paths).value()};
}

std::expected<void, Failure>
Win32FolderBookmarkAdapter::write(const application::FolderBookmarks &bookmarks)
{
    return write_bookmark_file(files_, path_, bookmarks.folders);
}
} // namespace nenenib::adapters::win32
