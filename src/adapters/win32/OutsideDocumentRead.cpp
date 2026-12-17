#include "OutsideDocumentRead.hpp"

#include "DocumentDecoding.hpp"
#include "FileFailure.hpp"
#include "FileHandle.hpp"
#include "FileReadCalls.hpp"
#include "FileStampAt.hpp"
#include "NativePath.hpp"
#include "Utf16.hpp"

#include <windows.h>

#include <expected>
#include <functional>
#include <new>
#include <string>
#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
using Failure = application::FileFailure;
using Opened = std::expected<application::OpenedDocument, Failure>;

// 読みの全部。確保の失敗は呼び手が値に変える。
[[nodiscard]] Opened read_outside(const application::DocumentReadRequest &request,
                                  application::CodePagePort &code_pages,
                                  const std::function<void()> &between)
{
    const std::wstring wide = core::to_utf16(request.path.text()).value_or(std::wstring{});
    if (wide.empty())
    {
        return std::unexpected(Failure::not_found);
    }
    if (directory(wide))
    {
        return std::unexpected(Failure::unreadable);
    }
    const FileHandle file(CreateFileW(native_path(wide).c_str(), GENERIC_READ,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file.valid())
    {
        return std::unexpected(failure_of(GetLastError(), Failure::unreadable));
    }
    if (GetFileType(file.get()) != FILE_TYPE_DISK)
    {
        return std::unexpected(Failure::unreadable);
    }
    const auto before = file_stamp_of(file);
    auto bytes = read_all(file, request.maximum_bytes);
    if (between)
    {
        between();
    }
    const auto after = file_stamp_of(file);
    if (!before.has_value() || before != after)
    {
        return std::unexpected(Failure::changed_while_reading);
    }
    if (!bytes)
    {
        return std::unexpected(bytes.error());
    }
    auto opened = application::opened_document_of(code_pages, std::move(bytes).value());
    if (opened.has_value())
    {
        opened.value().stamp = before;
    }
    return opened;
}
} // namespace

application::DocumentReadFinished
outside_document_read(const application::DocumentReadRequest &request,
                      application::CodePagePort &code_pages)
{
    return outside_document_read(request, code_pages, {});
}

application::DocumentReadFinished
outside_document_read(const application::DocumentReadRequest &request,
                      application::CodePagePort &code_pages, const std::function<void()> &between)
{
    try
    {
        return application::DocumentReadFinished{request.ticket,
                                                 read_outside(request, code_pages, between)};
    }
    catch (const std::bad_alloc &)
    {
        return application::DocumentReadFinished{request.ticket,
                                                 std::unexpected(Failure::insufficient_memory)};
    }
}
} // namespace nenenib::adapters::win32
