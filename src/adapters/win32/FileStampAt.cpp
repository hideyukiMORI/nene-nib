#include "FileStampAt.hpp"

#include "NativePath.hpp"
#include "SymbolicLinks.hpp"
#include "Utf16.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <utility>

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
// GetFinalPathNameByHandleW を 1 つの形で読む。足りなければ答えの長さで 1 回だけ読み直す。
[[nodiscard]] std::wstring final_path_in(const FileHandle &file, DWORD form)
{
    std::wstring buffer(MAX_PATH, L'\0');
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        const DWORD length =
            GetFinalPathNameByHandleW(file.get(), buffer.data(), static_cast<DWORD>(buffer.size()),
                                      FILE_NAME_NORMALIZED | form);
        if (length == 0)
        {
            return {};
        }
        if (length < buffer.size())
        {
            buffer.resize(length);
            return buffer;
        }
        buffer.assign(length, L'\0');
    }
    return {};
}

// 頭が prefix か（starts_with は UCRT の wmemcmp の 8 バイトの読みで、揃っていない番地を
// UBSan が落とすので 1 字ずつ比べる）。
[[nodiscard]] bool begins_with(std::wstring_view path, std::wstring_view prefix) noexcept
{
    return path.size() >= prefix.size() && std::equal(prefix.begin(), prefix.end(), path.begin());
}

// `\\?\UNC\server\share` は `\\server\share`、`\\?\C:\` は `C:\`（開く道の綴りと同じ形）。
[[nodiscard]] std::wstring without_long_prefix(std::wstring path)
{
    constexpr std::wstring_view unc = L"\\\\?\\UNC\\";
    constexpr std::wstring_view drive = L"\\\\?\\";
    if (begins_with(path, unc))
    {
        return L"\\\\" + path.substr(unc.size());
    }
    if (begins_with(path, drive) && path.size() > drive.size() + 1 &&
        path.at(drive.size() + 1) == L':')
    {
        return path.substr(drive.size());
    }
    return path;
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

namespace nenenib::adapters::win32
{
std::wstring final_path_of(const FileHandle &file)
{
    if (!file.valid())
    {
        return {};
    }
    std::wstring path = final_path_in(file, VOLUME_NAME_DOS);
    if (path.empty())
    {
        path = final_path_in(file, VOLUME_NAME_GUID);
    }
    return without_long_prefix(std::move(path));
}

std::optional<application::FileIdentity> file_identity_of(const FileHandle &file)
{
    const std::wstring path = final_path_of(file);
    if (path.empty())
    {
        return std::nullopt;
    }
    const auto utf8 = core::to_utf8(path);
    if (!utf8.has_value())
    {
        return std::nullopt;
    }
    auto parsed = core::FilePath::parse(utf8.value());
    if (!parsed.has_value())
    {
        return std::nullopt;
    }
    return application::FileIdentity{std::move(parsed).value()};
}
} // namespace nenenib::adapters::win32
