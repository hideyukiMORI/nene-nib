#pragma once

#include "FileHandle.hpp"
#include "FilePath.hpp"

namespace nenenib::adapters::win32
{
// 書き手どうしの lock のファイルを共有無し・待機無しで開く 1 本（ADR 0114・設定と `.nibrc` の
// 書き直しが使う）。置き場のフォルダが無ければ作る。ほかの書き手が持っている・作れないときは無効な
// ハンドル。ハンドルを閉じると外れ、ファイルは残す。
[[nodiscard]] FileHandle held_lock_file(const core::FilePath &lock);
} // namespace nenenib::adapters::win32
