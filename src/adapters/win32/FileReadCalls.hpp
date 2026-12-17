#pragma once

#include "FileFailure.hpp"
#include "FileHandle.hpp"
#include "SealedBytes.hpp"

#include <windows.h>

#include <cstddef>
#include <expected>
#include <string>

namespace nenenib::adapters::win32
{
// ファイルを読む道の部品（Win32FileAdapter::read と外の変更の比べの読み OutsideDocumentRead が共有
// する 1 本・ADR 0202 の追補 4）。

// 開く・属性を読む失敗の写し。無い・名前が不正は not_found、拒否と共有違反は access_denied、
// ほかは fallback。
[[nodiscard]] application::FileFailure failure_of(DWORD error,
                                                  application::FileFailure fallback) noexcept;
// 経路がフォルダか（CreateFileW の access_denied を「読めない」に直すため）。
[[nodiscard]] bool directory(const std::wstring &path);
// 開いたハンドルの全部を読む。大きさを見てから読み、上限を超えれば 1 バイトも抱えずに too_large
// （ADR 0010 の決定 12）。
[[nodiscard]] std::expected<core::SealedBytes, application::FileFailure>
read_all(const FileHandle &file, std::size_t maximum_bytes);
} // namespace nenenib::adapters::win32
