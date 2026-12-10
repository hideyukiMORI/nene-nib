#include "TrashProgressSink.hpp"

#include "RecycleRule.hpp"

#include <shobjidl_core.h>
#include <windows.h>

namespace nenenib::adapters::win32
{
TrashProgressSink::TrashProgressSink(RecycleRule rule) noexcept : rule_(rule) {}

bool TrashProgressSink::refused() const noexcept
{
    return refused_;
}

bool TrashProgressSink::vanished() const noexcept
{
    return vanished_;
}

HRESULT TrashProgressSink::deleted() const noexcept
{
    return deleted_;
}

HRESULT STDMETHODCALLTYPE TrashProgressSink::StartOperations() noexcept
{
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TrashProgressSink::FinishOperations(HRESULT) noexcept
{
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TrashProgressSink::PreRenameItem(DWORD, IShellItem *, LPCWSTR) noexcept
{
    return S_OK;
}

// SDK-ABI: IFileOperationProgressSink::PostRenameItem
// NOLINTNEXTLINE(readability-function-size)
HRESULT STDMETHODCALLTYPE TrashProgressSink::PostRenameItem(DWORD, IShellItem *, LPCWSTR, HRESULT,
                                                            IShellItem *) noexcept
{
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TrashProgressSink::PreMoveItem(DWORD, IShellItem *, IShellItem *,
                                                         LPCWSTR) noexcept
{
    return S_OK;
}

// SDK-ABI: IFileOperationProgressSink::PostMoveItem
// NOLINTNEXTLINE(readability-function-size)
HRESULT STDMETHODCALLTYPE TrashProgressSink::PostMoveItem(DWORD, IShellItem *, IShellItem *,
                                                          LPCWSTR, HRESULT, IShellItem *) noexcept
{
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TrashProgressSink::PreCopyItem(DWORD, IShellItem *, IShellItem *,
                                                         LPCWSTR) noexcept
{
    return S_OK;
}

// SDK-ABI: IFileOperationProgressSink::PostCopyItem
// NOLINTNEXTLINE(readability-function-size)
HRESULT STDMETHODCALLTYPE TrashProgressSink::PostCopyItem(DWORD, IShellItem *, IShellItem *,
                                                          LPCWSTR, HRESULT, IShellItem *) noexcept
{
    return S_OK;
}

// 誤りを返すと、この削除と後に控えた操作が全部取りやめになる。
HRESULT STDMETHODCALLTYPE TrashProgressSink::PreDeleteItem(DWORD flags, IShellItem *) noexcept
{
    if (rule_(flags))
    {
        return S_OK;
    }
    refused_ = true;
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

// recycled はごみ箱の中の項目。消せたのに無ければ完全に消えた。
HRESULT STDMETHODCALLTYPE TrashProgressSink::PostDeleteItem(DWORD, IShellItem *, HRESULT result,
                                                            IShellItem *recycled) noexcept
{
    deleted_ = result;
    vanished_ = vanished_ || (SUCCEEDED(result) && recycled == nullptr);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TrashProgressSink::PreNewItem(DWORD, IShellItem *, LPCWSTR) noexcept
{
    return S_OK;
}

// SDK-ABI: IFileOperationProgressSink::PostNewItem
// NOLINTNEXTLINE(readability-function-size)
HRESULT STDMETHODCALLTYPE TrashProgressSink::PostNewItem(DWORD, IShellItem *, LPCWSTR, LPCWSTR,
                                                         DWORD, HRESULT, IShellItem *) noexcept
{
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TrashProgressSink::UpdateProgress(UINT, UINT) noexcept
{
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TrashProgressSink::ResetTimer() noexcept
{
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TrashProgressSink::PauseTimer() noexcept
{
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TrashProgressSink::ResumeTimer() noexcept
{
    return S_OK;
}
} // namespace nenenib::adapters::win32
