#pragma once

#include "FileBookmarkEdit.hpp"
#include "FileBookmarks.hpp"
#include "FileBookmarksFailure.hpp"

#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::adapters::win32
{
// bookmarks.v1 の上限（ADR 0063 の決定 4）。越えたものは書かず、読むときも全体を拒む。行の上限も
// 登録の上限と同じ。上限を超えるものを一部だけ採用して書き戻さない。
inline constexpr std::size_t maximum_bookmark_bytes = 1024U * 1024U;
inline constexpr std::size_t maximum_bookmark_lines = application::bookmark_limit;

// 形式（UTF-8・書きは LF・読みは CRLF と BOM も受ける）:
//   version=1
//   <パス>   ← 1 行 1 つ・登録順
// 空行・絶対でないパス・FilePath が拒むものは、一部だけ返さず全体を拒む。
// bookmarks.v1（ファイル）と folders.v1（フォルダ・ADR 0198 の決定 1）は同じ形で、読み書きは
// この経路の列の 1 本。
[[nodiscard]] std::expected<std::vector<core::FilePath>, application::FileBookmarksFailure>
decode_bookmark_paths(std::string_view bytes);
[[nodiscard]] std::expected<std::string, application::FileBookmarksFailure>
encode_bookmark_paths(const std::vector<core::FilePath> &paths);
[[nodiscard]] std::expected<application::FileBookmarks, application::FileBookmarksFailure>
decode_bookmarks(std::string_view bytes);
[[nodiscard]] std::expected<std::string, application::FileBookmarksFailure>
encode_bookmarks(const application::FileBookmarks &bookmarks);
} // namespace nenenib::adapters::win32
