#pragma once

#include "FileBookmarksFailure.hpp"
#include "FolderBookmarks.hpp"

#include <expected>

namespace nenenib::application
{
// フォルダの明示登録（folders.v1）を読み書きする口（ADR 0198 の決定 1）。形・上限・失敗は
// BookmarkPort と同じで、ファイルなしだけ空、読込失敗は上書きしない（ADR 0063）。読むのは Ctrl+P
// の面を開くときと付け外しのときだけ、書くのは付け外しのときだけ。
class FolderBookmarkPort
{
  public:
    FolderBookmarkPort() = default;
    virtual ~FolderBookmarkPort() = default;
    FolderBookmarkPort(const FolderBookmarkPort &) = delete;
    FolderBookmarkPort(FolderBookmarkPort &&) = delete;
    FolderBookmarkPort &operator=(const FolderBookmarkPort &) = delete;
    FolderBookmarkPort &operator=(FolderBookmarkPort &&) = delete;

    [[nodiscard]] virtual std::expected<FolderBookmarks, FileBookmarksFailure> read() = 0;
    [[nodiscard]] virtual std::expected<void, FileBookmarksFailure>
    write(const FolderBookmarks &bookmarks) = 0;
};
} // namespace nenenib::application
