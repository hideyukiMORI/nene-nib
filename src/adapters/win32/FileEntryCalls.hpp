#pragma once

#include "FileEntryFailure.hpp"
#include "FilePath.hpp"

#include <windows.h>

#include <expected>
#include <string>
#include <string_view>

namespace nenenib::adapters::win32
{
// エクスプローラーからファイルとフォルダを作る・名前を変える Win32 の呼び出し（ADR 0204 の決定
// 5）。 IFileOperation は使わない（名前が頼んだ名前と違うことがある・COM の費用・OS の undo の列は
// 要らない）。経路は native_path の 1 本を通す。name は経路の 1 段で、検査は core の
// entry_name_problem が先に済ませている（ここは OS の答えだけで決める）。UI スレッドで同期に呼ぶ。

// GetLastError の値 → 失敗の理由。
[[nodiscard]] application::FileEntryFailure entry_failure_of(DWORD error) noexcept;

// フォルダ folder（UTF-8）の直下の name の経路（UTF-8）。folder が区切りで終わっていれば足さない。
[[nodiscard]] std::string entry_child(std::string_view folder, std::string_view name);

// folder の直下に空のファイルを作る（CREATE_NEW・在れば already_exists で上書きしない）。
[[nodiscard]] std::expected<core::FilePath, application::FileEntryFailure>
create_file_in(const core::FilePath &folder, std::string_view name);

// folder の直下に空のフォルダを作る（在れば already_exists）。
[[nodiscard]] std::expected<core::FilePath, application::FileEntryFailure>
create_folder_in(const core::FilePath &folder, std::string_view name);

// path（ファイルかフォルダ）の名前を同じフォルダの中で name に替える（MoveFileExW・上書きしない）。
// 大小だけの違いは同じファイルの名前の変更として通る。
[[nodiscard]] std::expected<core::FilePath, application::FileEntryFailure>
rename_entry(const core::FilePath &path, std::string_view name);
} // namespace nenenib::adapters::win32
