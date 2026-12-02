#pragma once

#include "FilePort.hpp"
#include "FolderBookmarkPort.hpp"

#include <expected>

namespace nenenib::adapters::win32
{
// フォルダのブックマークの置き場（ADR 0198 の決定 1）。設定と同じ親の folders.v1。
[[nodiscard]] std::expected<core::FilePath, application::FileBookmarksFailure>
local_folder_bookmark_path();

// folders.v1 を FilePort で読み書きする。形・上限・読込失敗で上書きしないは bookmarks.v1 と同じ
// 1 本（BookmarkFile・BookmarkCodec）。1.0.0〜1.2.0 は bookmarks.v1 だけを読むので、フォルダの行を
// ファイルとして開こうとしない。
class Win32FolderBookmarkAdapter final : public application::FolderBookmarkPort
{
  public:
    Win32FolderBookmarkAdapter(
        application::FilePort &files,
        std::expected<core::FilePath, application::FileBookmarksFailure> path);
    [[nodiscard]] std::expected<application::FolderBookmarks, application::FileBookmarksFailure>
    read() override;
    [[nodiscard]] std::expected<void, application::FileBookmarksFailure>
    write(const application::FolderBookmarks &bookmarks) override;

  private:
    application::FilePort &files_;
    std::expected<core::FilePath, application::FileBookmarksFailure> path_;
};
} // namespace nenenib::adapters::win32
