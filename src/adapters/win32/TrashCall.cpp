#include "TrashCall.hpp"

#include "FileEntryCalls.hpp"
#include "FileEntryFailure.hpp"
#include "RecycleRule.hpp"
#include "TrashProgressSink.hpp"

#include <objbase.h>
#include <shellapi.h>
#include <shobjidl_core.h>
#include <windows.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <expected>
#include <string>

namespace nenenib::adapters::win32
{
namespace
{
using application::FileEntryFailure;
using Microsoft::WRL::ComPtr;
using Trashed = std::expected<void, FileEntryFailure>;

// 箱を出さず、ごみ箱へ送り、使う人の操作として OS の undo の列に載せ、最初の誤りで止める。
constexpr DWORD trash_flags =
    static_cast<DWORD>(FOF_ALLOWUNDO | FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI |
                       FOF_NOCONFIRMMKDIR) |
    static_cast<DWORD>(FOFX_ADDUNDORECORD | FOFX_RECYCLEONDELETE | FOFX_EARLYFAILURE);

// 操作を終えた後の sink と結果から決める。断ったのが先（断ると PerformOperations も失敗する）。
[[nodiscard]] Trashed trash_verdict(const TrashProgressSink &sink, HRESULT performed, BOOL aborted)
{
    if (sink.refused())
    {
        return std::unexpected(FileEntryFailure::not_recyclable);
    }
    if (FAILED(performed) || FAILED(sink.deleted()))
    {
        return std::unexpected(
            trash_failure_of(FAILED(sink.deleted()) ? sink.deleted() : performed));
    }
    if (aborted != FALSE)
    {
        return std::unexpected(FileEntryFailure::cancelled);
    }
    if (sink.vanished())
    {
        return std::unexpected(FileEntryFailure::recycled_permanently);
    }
    return {};
}

// 項目を消す操作を 1 つ組んで走らせる。sink は操作の間だけ結ぶ。
[[nodiscard]] Trashed perform_trash(IFileOperation &operation, IShellItem &item, RecycleRule rule)
{
    const auto sink = Microsoft::WRL::Make<TrashProgressSink>(rule);
    DWORD cookie = 0;
    if (sink == nullptr || FAILED(operation.SetOperationFlags(trash_flags)) ||
        FAILED(operation.Advise(sink.Get(), &cookie)))
    {
        return std::unexpected(FileEntryFailure::failed);
    }
    const HRESULT queued = operation.DeleteItem(&item, nullptr);
    const HRESULT performed = SUCCEEDED(queued) ? operation.PerformOperations() : queued;
    BOOL aborted = FALSE;
    if (SUCCEEDED(queued) && FAILED(operation.GetAnyOperationsAborted(&aborted)))
    {
        aborted = FALSE;
    }
    static_cast<void>(operation.Unadvise(cookie));
    return trash_verdict(*sink.Get(), performed, aborted);
}

// STA の中で項目を解き、操作を作って走らせる。
[[nodiscard]] Trashed trash_in_apartment(const std::wstring &path, RecycleRule rule)
{
    ComPtr<IShellItem> item;
    const HRESULT parsed = SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item));
    if (FAILED(parsed) || item == nullptr)
    {
        return std::unexpected(trash_failure_of(parsed));
    }
    ComPtr<IFileOperation> operation;
    if (FAILED(CoCreateInstance(__uuidof(FileOperation), nullptr, CLSCTX_ALL,
                                IID_PPV_ARGS(&operation))) ||
        operation == nullptr)
    {
        return std::unexpected(FileEntryFailure::failed);
    }
    return perform_trash(*operation.Get(), *item.Get(), rule);
}
} // namespace

bool recycle_allowed(DWORD flags) noexcept
{
    return (flags & static_cast<DWORD>(TSF_DELETE_RECYCLE_IF_POSSIBLE)) != 0;
}

FileEntryFailure trash_failure_of(HRESULT result) noexcept
{
    if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED) || result == COPYENGINE_E_USER_CANCELLED)
    {
        return FileEntryFailure::cancelled;
    }
    if (HRESULT_FACILITY(result) == FACILITY_WIN32)
    {
        return entry_failure_of(static_cast<DWORD>(HRESULT_CODE(result)));
    }
    return FileEntryFailure::failed;
}

std::expected<void, FileEntryFailure> trash_in_shell(const std::wstring &path, RecycleRule rule)
{
    const HRESULT apartment =
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(apartment))
    {
        return std::unexpected(FileEntryFailure::failed);
    }
    auto trashed = trash_in_apartment(path, rule);
    CoUninitialize();
    return trashed;
}
} // namespace nenenib::adapters::win32
