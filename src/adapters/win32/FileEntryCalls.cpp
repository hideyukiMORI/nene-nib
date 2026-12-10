#include "FileEntryCalls.hpp"

#include "FileEntryFailure.hpp"
#include "FileFolder.hpp"
#include "FileHandle.hpp"
#include "FilePath.hpp"
#include "NativePath.hpp"
#include "Utf16.hpp"

#include <windows.h>

#include <expected>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
using application::FileEntryFailure;
using Made = std::expected<core::FilePath, FileEntryFailure>;

// UTF-8 の経路を Win32 へ渡す形へ。変換できない経路は空（呼び出しが失敗する）。
[[nodiscard]] std::wstring native_of(std::string_view utf8)
{
    const auto wide = core::to_utf16(utf8);
    return wide.has_value() && !wide.value().empty() ? native_path(wide.value()) : std::wstring{};
}

// folder の直下の name の経路。経路として読めなければ invalid_name。
[[nodiscard]] Made child_of(const core::FilePath &folder, std::string_view name)
{
    auto parsed = core::FilePath::parse(entry_child(folder.text(), name));
    if (!parsed)
    {
        return std::unexpected(FileEntryFailure::invalid_name);
    }
    return std::move(parsed).value();
}
} // namespace

FileEntryFailure entry_failure_of(DWORD error) noexcept
{
    switch (error)
    {
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS:
        return FileEntryFailure::already_exists;
    case ERROR_ACCESS_DENIED:
    case ERROR_WRITE_PROTECT:
        return FileEntryFailure::access_denied;
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:
        return FileEntryFailure::in_use;
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_BAD_NETPATH:
    case ERROR_BAD_NET_NAME:
        return FileEntryFailure::not_found;
    case ERROR_INVALID_NAME:
    case ERROR_BAD_PATHNAME:
    case ERROR_FILENAME_EXCED_RANGE:
        return FileEntryFailure::invalid_name;
    // OS の誤りの番号は開いた集合（CPP-017）。
    default:
        return FileEntryFailure::failed;
    }
}

std::string entry_child(std::string_view folder, std::string_view name)
{
    std::string joined(folder);
    if (!joined.empty() && !joined.ends_with('\\') && !joined.ends_with('/'))
    {
        joined += '\\';
    }
    joined += name;
    return joined;
}

Made create_file_in(const core::FilePath &folder, std::string_view name)
{
    auto target = child_of(folder, name);
    if (!target)
    {
        return target;
    }
    const std::wstring native = native_of(target.value().text());
    const FileHandle file(CreateFileW(native.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                      FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file.valid())
    {
        const DWORD error = GetLastError();
        // 同じ名前のフォルダが在ると CREATE_NEW は ERROR_ACCESS_DENIED を返す。在るなら
        // already_exists。
        if (error == ERROR_ACCESS_DENIED &&
            GetFileAttributesW(native.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            return std::unexpected(FileEntryFailure::already_exists);
        }
        return std::unexpected(entry_failure_of(error));
    }
    return target;
}

Made create_folder_in(const core::FilePath &folder, std::string_view name)
{
    auto target = child_of(folder, name);
    if (!target)
    {
        return target;
    }
    if (CreateDirectoryW(native_of(target.value().text()).c_str(), nullptr) == FALSE)
    {
        return std::unexpected(entry_failure_of(GetLastError()));
    }
    return target;
}

Made rename_entry(const core::FilePath &path, std::string_view name)
{
    const auto folder = core::folder_of(path);
    if (!folder.has_value())
    {
        return std::unexpected(FileEntryFailure::not_found);
    }
    auto target = child_of(folder.value(), name);
    if (!target)
    {
        return target;
    }
    // MOVEFILE_REPLACE_EXISTING を付けない（同じ名前が在れば上書きせずに失敗する）。
    if (MoveFileExW(native_of(path.text()).c_str(), native_of(target.value().text()).c_str(), 0) ==
        FALSE)
    {
        return std::unexpected(entry_failure_of(GetLastError()));
    }
    return target;
}
} // namespace nenenib::adapters::win32
