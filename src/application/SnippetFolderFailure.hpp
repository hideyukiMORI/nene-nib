#pragma once

#include <cstdint>

namespace nenenib::application
{
// 「スニペットのフォルダを開く」が断られた理由（ADR 0205 の決定 2・期待される失敗なので例外に
// しない・CPP-005）。置き場が分からない（`%LOCALAPPDATA%` が読めない）か、フォルダを作れない・
// エクスプローラーへ渡せない。知らせの文はどちらも同じ 1 行。
enum class SnippetFolderFailure : std::uint8_t
{
    location_unavailable,
    failed
};
} // namespace nenenib::application
