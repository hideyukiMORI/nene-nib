#pragma once

#include "FileEntryFailure.hpp"
#include "RecycleRule.hpp"

#include <shellapi.h>
#include <shobjidl_core.h>
#include <windows.h>

#include <expected>
#include <string>

namespace nenenib::adapters::win32
{
// ごみ箱へ送る IFileOperation の呼び出し（ADR 0204 の決定 5）。worker の仕事の中で呼ぶ。仕事ごとに
// STA を作って壊す（RevealCall と同じ形・IFileOperation は STA だけ）。箱は出さない。完全に消す道は
// 作らない: rule が断れば消さずに not_recyclable、すり抜けて完全に消えたら recycled_permanently。

// 箱を出さず、ごみ箱へ送り、使う人の操作として OS の undo の列に載せ、最初の誤りで止める。
// FOF_WANTNUKEWARNING は、ごみ箱へ送れずに完全に消える寸前だけ OS の箱で聞く（FOF_NOCONFIRMATION
// より強い・ADR 0204 の決定 5 の (iii)・レビュー m-1）。持ち主の窓は渡さない。
inline constexpr DWORD trash_flags =
    static_cast<DWORD>(FOF_ALLOWUNDO | FOF_SILENT | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING |
                       FOF_NOERRORUI | FOF_NOCONFIRMMKDIR) |
    static_cast<DWORD>(FOFX_ADDUNDORECORD | FOFX_RECYCLEONDELETE | FOFX_EARLYFAILURE);

// HRESULT → 失敗の理由（Win32 の誤りは entry_failure_of へ・取りやめは cancelled）。
[[nodiscard]] application::FileEntryFailure trash_failure_of(HRESULT result) noexcept;

// path（Win32 の経路・\\?\ を付けない）をごみ箱へ送る。
[[nodiscard]] std::expected<void, application::FileEntryFailure>
trash_in_shell(const std::wstring &path, RecycleRule rule);
} // namespace nenenib::adapters::win32
