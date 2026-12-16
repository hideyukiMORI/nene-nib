#include "FileStampAt.hpp"

#include "NativePath.hpp"
#include "SymbolicLinks.hpp"

#include <windows.h>

#include <cstdint>

namespace nenenib::adapters::win32
{
namespace
{
using Failure = application::FileFailure;

[[nodiscard]] std::uint64_t joined(DWORD high, DWORD low) noexcept
{
    return (static_cast<std::uint64_t>(high) << 32U) | static_cast<std::uint64_t>(low);
}

[[nodiscard]] application::FileStamp stamp_of(DWORD size_high, DWORD size_low,
                                              const FILETIME &written) noexcept
{
    return application::FileStamp{joined(size_high, size_low),
                                  joined(written.dwHighDateTime, written.dwLowDateTime)};
}

// シンボリックリンクの経路は、GetFileAttributesExW だとリンク自身（大きさ 0・リンクの時刻）を
// 答えるので、たどった先を開いて読む（#2329・外の変更に気付くため）。先が無ければ not_found。
[[nodiscard]] std::expected<application::FileStamp, Failure>
linked_stamp_at(const std::wstring &path)
{
    const FileHandle file(CreateFileW(native_path(path).c_str(), FILE_READ_ATTRIBUTES,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file.valid())
    {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
        {
            return std::unexpected(Failure::not_found);
        }
        return std::unexpected(Failure::unreadable);
    }
    const auto stamp = file_stamp_of(file);
    if (!stamp.has_value())
    {
        return std::unexpected(Failure::unreadable);
    }
    return stamp.value();
}
} // namespace

std::expected<application::FileStamp, Failure> file_stamp_at(const std::wstring &path)
{
    if (path.empty())
    {
        return std::unexpected(Failure::not_found);
    }
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (GetFileAttributesExW(native_path(path).c_str(), GetFileExInfoStandard, &data) == 0)
    {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
        {
            return std::unexpected(Failure::not_found);
        }
        return std::unexpected(Failure::unreadable);
    }
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
    {
        return std::unexpected(Failure::unreadable);
    }
    if (symbolic_link(path, data.dwFileAttributes))
    {
        return linked_stamp_at(path);
    }
    return stamp_of(data.nFileSizeHigh, data.nFileSizeLow, data.ftLastWriteTime);
}

std::optional<application::FileStamp> file_stamp_of(const FileHandle &file)
{
    BY_HANDLE_FILE_INFORMATION information{};
    if (!file.valid() || GetFileInformationByHandle(file.get(), &information) == 0)
    {
        return std::nullopt;
    }
    return stamp_of(information.nFileSizeHigh, information.nFileSizeLow,
                    information.ftLastWriteTime);
}
} // namespace nenenib::adapters::win32
