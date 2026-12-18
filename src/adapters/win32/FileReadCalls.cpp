#include "FileReadCalls.hpp"

#include "CompleteFileRead.hpp"
#include "NativePath.hpp"

#include <expected>
#include <span>

namespace nenenib::adapters::win32
{
using Failure = application::FileFailure;

Failure failure_of(DWORD error, Failure fallback) noexcept
{
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ||
        error == ERROR_INVALID_NAME)
    {
        return Failure::not_found;
    }
    if (error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION)
    {
        return Failure::access_denied;
    }
    return fallback;
}

bool directory(const std::wstring &path)
{
    const DWORD attributes = GetFileAttributesW(native_path(path).c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::expected<core::SealedBytes, Failure> read_all(const FileHandle &file,
                                                   std::size_t maximum_bytes)
{
    LARGE_INTEGER size{};
    if (GetFileSizeEx(file.get(), &size) == 0)
    {
        return std::unexpected(Failure::unreadable);
    }
    // 大きさを見てから読む。上限を超えるファイルは 1 バイトも抱えない（決定 12）。
    if (size.QuadPart < 0 || static_cast<unsigned long long>(size.QuadPart) > maximum_bytes)
    {
        return std::unexpected(Failure::too_large);
    }
    const auto requested = static_cast<std::size_t>(size.QuadPart);
    return complete_file_read(
        requested,
        [&file](std::span<char> target) noexcept -> std::expected<std::size_t, Failure>
        {
            DWORD done = 0;
            if (ReadFile(file.get(), target.data(), static_cast<DWORD>(target.size()), &done,
                         nullptr) == 0)
            {
                return std::unexpected(Failure::unreadable);
            }
            return static_cast<std::size_t>(done);
        });
}
} // namespace nenenib::adapters::win32
