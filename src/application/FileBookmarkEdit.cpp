#include "FileBookmarkEdit.hpp"

#include "FileFolder.hpp"

#include <algorithm>
#include <utility>

namespace nenenib::application
{
namespace
{
// 照合と付け外しの本体。同じかの比べ（same）だけがファイルとフォルダで違う。
template <typename Same>
[[nodiscard]] bool listed_alike(const std::vector<core::FilePath> &paths,
                                const core::FilePath &path, const Same &same)
{
    return std::ranges::any_of(paths, [&path, &same](const core::FilePath &kept)
                               { return same(kept, path); });
}

template <typename Same>
[[nodiscard]] std::expected<std::vector<core::FilePath>, FileBookmarksFailure>
toggled_alike(std::vector<core::FilePath> paths, const core::FilePath &path, const Same &same)
{
    if (listed_alike(paths, path, same))
    {
        std::erase_if(paths,
                      [&path, &same](const core::FilePath &kept) { return same(kept, path); });
        return paths;
    }
    if (paths.size() >= bookmark_limit)
    {
        return std::unexpected(FileBookmarksFailure::too_large);
    }
    paths.push_back(path);
    return paths;
}

[[nodiscard]] bool folders_alike(const core::FilePath &left, const core::FilePath &right) noexcept
{
    return core::same_folder(left, right);
}
} // namespace

bool paths_contain(const std::vector<core::FilePath> &paths, const core::FilePath &path,
                   const FilePort &files)
{
    return listed_alike(paths, path,
                        [&files](const core::FilePath &left, const core::FilePath &right)
                        { return files.same_file(left, right); });
}

std::expected<std::vector<core::FilePath>, FileBookmarksFailure>
paths_toggled(std::vector<core::FilePath> paths, const core::FilePath &path, const FilePort &files)
{
    return toggled_alike(std::move(paths), path,
                         [&files](const core::FilePath &left, const core::FilePath &right)
                         { return files.same_file(left, right); });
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

bool bookmarks_contain(const FolderBookmarks &bookmarks, const core::FilePath &folder)
{
    return listed_alike(bookmarks.folders, folder, folders_alike);
}

std::expected<FolderBookmarks, FileBookmarksFailure> bookmarks_toggled(FolderBookmarks bookmarks,
                                                                       const core::FilePath &folder)
{
    auto toggled = toggled_alike(std::move(bookmarks.folders), folder, folders_alike);
    if (!toggled)
    {
        return std::unexpected(toggled.error());
    }
    return FolderBookmarks{std::move(toggled).value()};
}
} // namespace nenenib::application
