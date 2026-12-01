#pragma once

#include "FileBookmarksFailure.hpp"
#include "FilePath.hpp"
#include "FilePort.hpp"

#include <expected>
#include <string_view>
#include <vector>

namespace nenenib::adapters::win32
{
using BookmarkFilePath = std::expected<core::FilePath, application::FileBookmarksFailure>;

// 設定と同じ親の name（bookmarks.v1 / folders.v1・ADR 0063 の決定 4・ADR 0198 の決定 1）。
[[nodiscard]] BookmarkFilePath beside_settings_bookmark_file(std::string_view name);

// 登録のファイルを FilePort で読み書きする 1 本（bookmarks.v1 と folders.v1 が共用する）。
// ファイルなしだけ空で、読込失敗は値にしない（上書きしない）。lock も「外で変わっていたら
// 上書きしない」も持たない（ほかの窓の分は、書く側が読んでから記録して書くことで残す）。
[[nodiscard]] std::expected<std::vector<core::FilePath>, application::FileBookmarksFailure>
read_bookmark_file(application::FilePort &files, const BookmarkFilePath &path);
[[nodiscard]] std::expected<void, application::FileBookmarksFailure>
write_bookmark_file(application::FilePort &files, const BookmarkFilePath &path,
                    const std::vector<core::FilePath> &paths);
} // namespace nenenib::adapters::win32
