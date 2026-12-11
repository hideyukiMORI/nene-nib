#include "SnippetFolderCalls.hpp"

#include "FileHandle.hpp"
#include "FindHandle.hpp"
#include "NativePath.hpp"
#include "UserSnippetLimits.hpp"
#include "UserSnippetRead.hpp"
#include "UserSnippetSource.hpp"
#include "Utf16.hpp"

#include <objbase.h>
#include <shellapi.h>
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::adapters::win32
{
namespace
{
using Problem = core::UserSnippetProblem;

// フォルダの中のスニペットのファイルの名前（UTF-8・名前のバイトの順）。フォルダが無ければ空、読め
// なければ値なし。
[[nodiscard]] std::optional<std::vector<std::string>> snippet_names(const std::wstring &folder)
{
    WIN32_FIND_DATAW data{};
    const FindHandle search(FindFirstFileW(native_path(folder + L"\\*").c_str(), &data));
    std::vector<std::string> names;
    if (!search.valid())
    {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? std::optional{names}
                                                                              : std::nullopt;
    }
    do
    {
        const auto name = core::to_utf8(data.cFileName);
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && name.has_value() &&
            core::user_snippet_file(name.value()))
        {
            names.push_back(name.value());
        }
    } while (FindNextFileW(search.get(), &data) != 0);
    if (GetLastError() != ERROR_NO_MORE_FILES)
    {
        return std::nullopt;
    }
    std::ranges::sort(names);
    return names;
}

// 開いた後の大きさまで確かめて読む（ディスクのファイルだけ・上限まで）。
[[nodiscard]] std::expected<std::string, Problem> read_disk_file(const FileHandle &file)
{
    LARGE_INTEGER size{};
    if (GetFileType(file.get()) != FILE_TYPE_DISK || GetFileSizeEx(file.get(), &size) == 0 ||
        size.QuadPart < 0)
    {
        return std::unexpected(Problem::unreadable);
    }
    if (static_cast<std::uint64_t>(size.QuadPart) > core::user_snippet_file_bytes)
    {
        return std::unexpected(Problem::too_large);
    }
    std::string bytes(static_cast<std::size_t>(size.QuadPart), '\0');
    std::size_t received = 0;
    while (received < bytes.size())
    {
        DWORD read = 0;
        const auto wanted = static_cast<DWORD>(bytes.size() - received);
        if (ReadFile(file.get(), bytes.data() + received, wanted, &read, nullptr) == 0 ||
            read == 0 || read > wanted)
        {
            return std::unexpected(Problem::unreadable);
        }
        received += read;
    }
    return bytes;
}

// フォルダ 1 段を作る（もうフォルダが在れば成功・同じ名前のファイルが在れば失敗・#2264 の
// レビュー n3）。
[[nodiscard]] bool made_folder(const std::wstring &folder)
{
    const std::wstring native = native_path(folder);
    if (CreateDirectoryW(native.c_str(), nullptr) != 0)
    {
        return true;
    }
    const DWORD attributes = GetFileAttributesW(native.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

// STA の中でフォルダをエクスプローラーで開く。
[[nodiscard]] bool opened_in_shell(const std::wstring &folder)
{
    const HRESULT apartment =
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(apartment))
    {
        return false;
    }
    SHELLEXECUTEINFOW execute{};
    execute.cbSize = sizeof(execute);
    execute.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    execute.lpVerb = L"open";
    execute.lpFile = folder.c_str();
    execute.nShow = SW_SHOWNORMAL;
    const BOOL opened = ShellExecuteExW(&execute);
    CoUninitialize();
    return opened != FALSE;
}
} // namespace

std::expected<std::string, Problem> snippet_file_bytes(const std::wstring &native)
{
    const FileHandle file(CreateFileW(native.c_str(), GENERIC_READ,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                      FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (!file.valid())
    {
        return std::unexpected(Problem::unreadable);
    }
    return read_disk_file(file);
}

core::UserSnippetBook read_snippet_folder(const core::FilePath &folder)
{
    const auto wide = core::to_utf16(folder.text());
    const auto names = wide.has_value() ? snippet_names(wide.value()) : std::nullopt;
    if (!names.has_value())
    {
        return core::UserSnippetBook{
            {}, {core::UserSnippetNotice{Problem::unreadable, std::string(folder.file_name()), 0}}};
    }
    std::vector<core::UserSnippetSource> sources;
    for (const std::string &name : names.value())
    {
        if (sources.size() >= core::user_snippet_file_limit)
        {
            // 上限の次の 1 つは読まずに渡す（core が数えて知らせる）。
            sources.push_back(
                core::UserSnippetSource{name, std::unexpected(Problem::too_many_files)});
            break;
        }
        const auto path = core::to_utf16(name);
        std::expected<std::string, Problem> bytes = std::unexpected(Problem::unreadable);
        if (path.has_value())
        {
            bytes = snippet_file_bytes(native_path(wide.value() + L"\\" + path.value()));
        }
        sources.push_back(core::UserSnippetSource{name, std::move(bytes)});
    }
    return core::user_snippet_book(sources);
}

std::expected<void, application::SnippetFolderFailure>
open_snippet_folder(const core::FilePath &folder)
{
    const auto wide = core::to_utf16(folder.text());
    if (!wide.has_value() || wide.value().empty())
    {
        return std::unexpected(application::SnippetFolderFailure::failed);
    }
    const std::wstring &child = wide.value();
    const std::size_t separator = child.find_last_of(L"\\/");
    const bool parent_made =
        separator == std::wstring::npos || made_folder(child.substr(0, separator));
    if (!parent_made || !made_folder(child) || !opened_in_shell(full_path(child)))
    {
        return std::unexpected(application::SnippetFolderFailure::failed);
    }
    return {};
}
} // namespace nenenib::adapters::win32
