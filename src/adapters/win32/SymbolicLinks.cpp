#include "SymbolicLinks.hpp"

#include "FileHandle.hpp"
#include "FindHandle.hpp"
#include "NativePath.hpp"

namespace nenenib::adapters::win32
{
namespace
{
// 開いたハンドルの最終の経路。足りなければ答えの長さで 1 回だけ取り直す。
[[nodiscard]] std::wstring final_path_of(const FileHandle &file)
{
    std::wstring buffer(MAX_PATH, L'\0');
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        const DWORD length = GetFinalPathNameByHandleW(
            file.get(), buffer.data(), static_cast<DWORD>(buffer.size()), FILE_NAME_NORMALIZED);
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

constexpr DWORD shared_all = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

// 切れたリンクの先。作れたら閉じると消える（FILE_FLAG_DELETE_ON_CLOSE・DELETE の権利）。既に
// 在る名前・先のフォルダが無い・拒否は無効のハンドルで、空を返す。
[[nodiscard]] std::wstring dangling_target(const std::wstring &native)
{
    const FileHandle made(CreateFileW(native.c_str(), DELETE | FILE_READ_ATTRIBUTES, shared_all,
                                      nullptr, CREATE_NEW, FILE_FLAG_DELETE_ON_CLOSE, nullptr));
    if (!made.valid())
    {
        return {};
    }
    return final_path_of(made);
}
} // namespace

bool symbolic_link(const std::wstring &path, DWORD attributes)
{
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0)
    {
        return false;
    }
    WIN32_FIND_DATAW data{};
    const FindHandle found(FindFirstFileExW(native_path(path).c_str(), FindExInfoBasic, &data,
                                            FindExSearchNameMatch, nullptr, 0));
    // dwReserved0 は FILE_ATTRIBUTE_REPARSE_POINT があるときの reparse の tag（文書の定め）。
    return found.valid() && (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 &&
           data.dwReserved0 == IO_REPARSE_TAG_SYMLINK;
}

std::wstring linked_target(const std::wstring &path)
{
    const std::wstring native = native_path(path);
    const FileHandle opened(CreateFileW(native.c_str(), FILE_READ_ATTRIBUTES, shared_all, nullptr,
                                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (opened.valid())
    {
        return final_path_of(opened);
    }
    // 先のファイルだけが無い（先のフォルダは在る）ときだけ、切れたリンクとして先に作る。先の
    // フォルダが無い（ERROR_PATH_NOT_FOUND）・拒否・循環（ERROR_CANT_RESOLVE_FILENAME）は空。
    if (GetLastError() != ERROR_FILE_NOT_FOUND)
    {
        return {};
    }
    return dangling_target(native);
}
} // namespace nenenib::adapters::win32
