#include "FileStampAt.hpp"

#include "NativePath.hpp"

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
