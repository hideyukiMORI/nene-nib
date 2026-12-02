#pragma once

#include "BookmarkPlace.hpp"
#include "FilePath.hpp"

namespace nenenib::application
{
// Ctrl+D / Ctrl+Shift+D が付け外しする対象（ADR 0063・ADR 0198 の決定 3）。本文では今の文書の
// ファイル、Ctrl+P の面では選んだ候補のファイルかフォルダ。
struct BookmarkTarget
{
    core::FilePath path;
    BookmarkPlace place;
};
} // namespace nenenib::application
