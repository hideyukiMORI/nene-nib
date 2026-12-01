#include "FileBookmarkEdit.hpp"

#include <algorithm>
#include <utility>

namespace nenenib::application
{
bool paths_contain(const std::vector<core::FilePath> &paths, const core::FilePath &path,
                   const FilePort &files)
{
    return std::ranges::any_of(paths, [&path, &files](const core::FilePath &kept)
                               { return files.same_file(kept, path); });
}

std::expected<std::vector<core::FilePath>, FileBookmarksFailure>
paths_toggled(std::vector<core::FilePath> paths, const core::FilePath &path, const FilePort &files)
{
    if (paths_contain(paths, path, files))
    {
        std::erase_if(paths, [&path, &files](const core::FilePath &kept)
                      { return files.same_file(kept, path); });
        return paths;
    }
    if (paths.size() >= bookmark_limit)
    {
        return std::unexpected(FileBookmarksFailure::too_large);
    }
    paths.push_back(path);
    return paths;
}

bool bookmarks_contain(const FileBookmarks &bookmarks, const core::FilePath &path,
                       const FilePort &files)
{
    return paths_contain(bookmarks.files, path, files);
}

std::expected<FileBookmarks, FileBookmarksFailure>
bookmarks_toggled(FileBookmarks bookmarks, const core::FilePath &path, const FilePort &files)
{
    auto toggled = paths_toggled(std::move(bookmarks.files), path, files);
    if (!toggled)
    {
        return std::unexpected(toggled.error());
    }
    return FileBookmarks{std::move(toggled).value()};
}

bool bookmarks_contain(const FolderBookmarks &bookmarks, const core::FilePath &folder,
                       const FilePort &files)
{
    return paths_contain(bookmarks.folders, folder, files);
}

std::expected<FolderBookmarks, FileBookmarksFailure>
bookmarks_toggled(FolderBookmarks bookmarks, const core::FilePath &folder, const FilePort &files)
{
    auto toggled = paths_toggled(std::move(bookmarks.folders), folder, files);
    if (!toggled)
    {
        return std::unexpected(toggled.error());
    }
    return FolderBookmarks{std::move(toggled).value()};
}
} // namespace nenenib::application
