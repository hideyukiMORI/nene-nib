#pragma once

#include "FilePath.hpp"

#include <vector>

namespace nenenib::application
{
// 明示登録したフォルダ（root のブックマーク・ADR 0198 の決定 1）。登録順を保ち、使った順では
// 動かさない（ファイルのブックマークの FileBookmarks と同じ・ADR 0063）。
struct FolderBookmarks
{
    std::vector<core::FilePath> folders;
};
} // namespace nenenib::application
