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

// ほかの書き手がファイルを書き込みで開いたままか（ADR 0202 の追補 4）。書き込みの共有を許さずに
// 1 回だけ開いてすぐ閉じ、共有違反なら書き手が居る。メモリーマップで埋める書き手は時刻も大きさも
// 動かさないので、印では見分けられない。ほかの失敗は書き手と見ない（本の読みが答える）。
[[nodiscard]] bool writer_holds(const std::wstring &native)
{
    const FileHandle probe(CreateFileW(native.c_str(), GENERIC_READ,
                                       FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                       FILE_ATTRIBUTE_NORMAL, nullptr));
    return !probe.valid() && GetLastError() == ERROR_SHARING_VIOLATION;
}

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
    const std::wstring native = native_path(wide);
    const bool writer_open = writer_holds(native);
    const FileHandle file(CreateFileW(native.c_str(), GENERIC_READ,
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
    // 読み直しの後の実体の名前も同じハンドルで読む（ADR 0056 の 2026-12-18 の追補）。
    auto identity = file_identity_of(file);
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
        opened.value().identity = std::move(identity);
        opened.value().writer_open = writer_open;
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
