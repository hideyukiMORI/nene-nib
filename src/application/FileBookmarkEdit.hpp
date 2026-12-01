#pragma once

#include "FileBookmarks.hpp"
#include "FileBookmarksFailure.hpp"
#include "FilePort.hpp"
#include "FolderBookmarks.hpp"

#include <cstddef>
#include <expected>
#include <vector>

namespace nenenib::application
{
// 登録の上限。ファイル（bookmarks.v1）とフォルダ（folders.v1）で同じ（ADR 0198 の決定 1）。
inline constexpr std::size_t bookmark_limit = 1024;

// 登録の列の照合と付け外しの 1 本（ADR 0063）。ファイルもフォルダもここを通る（ADR 0198 の
// 決定 1・3）。比べ方は FilePort が OS の規則で決める。
[[nodiscard]] bool paths_contain(const std::vector<core::FilePath> &paths,
                                 const core::FilePath &path, const FilePort &files);
// 既にあれば同じ経路をすべて外し、無ければ末尾へ足す。満杯で古い登録を捨てない。
[[nodiscard]] std::expected<std::vector<core::FilePath>, FileBookmarksFailure>
paths_toggled(std::vector<core::FilePath> paths, const core::FilePath &path, const FilePort &files);

[[nodiscard]] bool bookmarks_contain(const FileBookmarks &bookmarks, const core::FilePath &path,
                                     const FilePort &files);
[[nodiscard]] std::expected<FileBookmarks, FileBookmarksFailure>
bookmarks_toggled(FileBookmarks bookmarks, const core::FilePath &path, const FilePort &files);
[[nodiscard]] bool bookmarks_contain(const FolderBookmarks &bookmarks, const core::FilePath &folder,
                                     const FilePort &files);
[[nodiscard]] std::expected<FolderBookmarks, FileBookmarksFailure>
bookmarks_toggled(FolderBookmarks bookmarks, const core::FilePath &folder, const FilePort &files);
} // namespace nenenib::application
