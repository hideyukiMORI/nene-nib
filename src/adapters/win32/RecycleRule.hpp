#pragma once

#include <windows.h>

namespace nenenib::adapters::win32
{
// ごみ箱へ送れるかの決め（ADR 0204 の決定 5）。IFileOperationProgressSink::PreDeleteItem の
// TRANSFER_SOURCE_FLAGS を受け、送ってよければ true。製品は recycle_allowed、試験は「いつも断る」を
// 渡して本物のごみ箱を汚さずに断る道を通す。
using RecycleRule = bool (*)(DWORD flags) noexcept;

// TSF_DELETE_RECYCLE_IF_POSSIBLE が立っていれば true（ごみ箱へ送れない場所では立たない）。
[[nodiscard]] bool recycle_allowed(DWORD flags) noexcept;
} // namespace nenenib::adapters::win32
