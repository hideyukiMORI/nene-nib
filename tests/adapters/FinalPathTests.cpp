#include "FinalPathTests.hpp"

#include "DocumentReadFinished.hpp"
#include "DocumentReadRequest.hpp"
#include "DocumentReadThread.hpp"
#include "FileHandle.hpp"
#include "FileIdentity.hpp"
#include "FilePath.hpp"
#include "FileWriteMode.hpp"
#include "OutsideDocumentRead.hpp"
#include "Utf16.hpp"
#include "Win32CodePageAdapter.hpp"
#include "Win32DocumentReader.hpp"
#include "Win32FileAdapter.hpp"
#include "Win32Worker.hpp"
#include "WrittenFile.hpp"

#include <windows.h>
#include <winioctl.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace nenenib::tests::adapters
{
namespace
{
namespace win32 = nenenib::adapters::win32;
namespace app = nenenib::application;
using nenenib::core::FilePath;
using Identity = std::optional<app::FileIdentity>;

constexpr wchar_t root[] = L"nib-adapter-identity";
constexpr wchar_t real_folder[] = L"nib-adapter-identity\\real";
constexpr wchar_t junction_folder[] = L"nib-adapter-identity\\jn";
constexpr wchar_t leaf[] = L"long file name.txt";

[[nodiscard]] std::wstring absolute(const std::wstring &relative)
{
    std::array<wchar_t, MAX_PATH> buffer{};
    const DWORD length = GetFullPathNameW(relative.c_str(), static_cast<DWORD>(buffer.size()),
                                          buffer.data(), nullptr);
    if (length == 0 || length >= buffer.size())
    {
        return {};
    }
    return std::wstring(buffer.data(), length);
}

[[nodiscard]] FilePath path_of(const std::wstring &wide)
{
    return FilePath::parse(nenenib::core::to_utf8(wide).value_or(std::string{})).value();
}

void put(const std::wstring &path, std::string_view text)
{
    const win32::FileHandle file(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                             FILE_ATTRIBUTE_NORMAL, nullptr));
    DWORD done = 0;
    if (file.valid())
    {
        static_cast<void>(
            WriteFile(file.get(), text.data(), static_cast<DWORD>(text.size()), &done, nullptr));
    }
}

// 詰める先は span の部分で指す（ポインタの足し算を書かない）。
void place_bytes(std::vector<std::byte> &buffer, std::size_t at, const void *source,
                 std::size_t bytes)
{
    std::memcpy(std::span(buffer).subspan(at, bytes).data(), source, bytes);
}

template <typename Value> void place_at(std::vector<std::byte> &buffer, std::size_t at, Value value)
{
    place_bytes(buffer, at, &value, sizeof(value));
}

// junction（IO_REPARSE_TAG_MOUNT_POINT）を作る。管理者の権限は要らない。REPARSE_DATA_BUFFER は
// ユーザーモードのヘッダに無いので、並びを手で詰める（tag・長さ・予約・置き換え名と表示名の位置と
// 長さ・名前の列）。
[[nodiscard]] bool junction(const std::wstring &link, const std::wstring &target)
{
    if (CreateDirectoryW(link.c_str(), nullptr) == 0)
    {
        return false;
    }
    const win32::FileHandle folder(
        CreateFileW(link.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                    FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    const std::wstring substitute = L"\\??\\" + target;
    const auto substitute_bytes = static_cast<std::uint16_t>(substitute.size() * sizeof(wchar_t));
    const auto print_bytes = static_cast<std::uint16_t>(target.size() * sizeof(wchar_t));
    const std::size_t names = substitute_bytes + sizeof(wchar_t) + print_bytes + sizeof(wchar_t);
    std::vector<std::byte> buffer(16 + names);
    place_at(buffer, 0, static_cast<std::uint32_t>(IO_REPARSE_TAG_MOUNT_POINT));
    place_at(buffer, 4, static_cast<std::uint16_t>(8 + names));
    place_at(buffer, 8, std::uint16_t{0});
    place_at(buffer, 10, substitute_bytes);
    place_at(buffer, 12, static_cast<std::uint16_t>(substitute_bytes + sizeof(wchar_t)));
    place_at(buffer, 14, print_bytes);
    place_bytes(buffer, 16, substitute.data(), substitute_bytes);
    place_bytes(buffer, 16 + substitute_bytes + sizeof(wchar_t), target.data(), print_bytes);
    DWORD returned = 0;
    return folder.valid() &&
           DeviceIoControl(folder.get(), FSCTL_SET_REPARSE_POINT, buffer.data(),
                           static_cast<DWORD>(buffer.size()), nullptr, 0, &returned, nullptr) != 0;
}

void report_skipped(const char *what, DWORD error)
{
    std::printf("SKIP: %s cannot be made here (error %lu); that identity check did not run\n", what,
                static_cast<unsigned long>(error));
}

// 開く道の読み（Win32DocumentReader・小さなファイルは呼んだスレッドで揃う）が添える実体の名前。
[[nodiscard]] Identity read_identity(win32::Win32DocumentReader &reads, const std::wstring &path)
{
    auto asked = reads.request(app::DocumentReadRequest{path_of(path), 1, 1024});
    if (!asked.has_value())
    {
        return std::nullopt;
    }
    const auto *finished = std::get_if<app::DocumentReadFinished>(&asked.value());
    if (finished == nullptr || !finished->document.has_value())
    {
        return std::nullopt;
    }
    return finished->document.value().identity;
}

[[nodiscard]] bool same(const win32::Win32FileAdapter &files, const Identity &left,
                        const Identity &right)
{
    return left.has_value() && right.has_value() &&
           files.same_file(left.value().final_path, right.value().final_path);
}

void clean()
{
    DeleteFileW(L"nib-adapter-identity\\real\\long file name.txt");
    DeleteFileW(L"nib-adapter-identity\\real\\saved.txt");
    DeleteFileW(L"nib-adapter-identity\\hard.txt");
    DeleteFileW(L"nib-adapter-identity\\link.txt");
    RemoveDirectoryW(junction_folder);
    RemoveDirectoryW(real_folder);
    RemoveDirectoryW(root);
}

// 8.3 名・シンボリックリンク・ハードリンク（作れなければ理由を出して飛ばす）。
void verify_other_names(Expect expect, win32::Win32FileAdapter &files,
                        win32::Win32DocumentReader &reads, const Identity &plain)
{
    const std::wstring real = absolute(std::wstring(real_folder) + L"\\" + leaf);
    std::array<wchar_t, MAX_PATH> buffer{};
    const DWORD length =
        GetShortPathNameW(real.c_str(), buffer.data(), static_cast<DWORD>(buffer.size()));
    const std::wstring short_name(buffer.data(), length < buffer.size() ? length : 0);
    if (short_name.empty() || short_name == real)
    {
        report_skipped("an 8.3 name (short names are off on this volume)", GetLastError());
    }
    else
    {
        expect(same(files, read_identity(reads, short_name), plain),
               "the 8.3 name reads as the same file");
    }
    const std::wstring link = absolute(L"nib-adapter-identity\\link.txt");
    if (CreateSymbolicLinkW(link.c_str(), real.c_str(),
                            SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE) == 0)
    {
        report_skipped("a symbolic link", GetLastError());
    }
    else
    {
        expect(same(files, read_identity(reads, link), plain),
               "a symbolic link reads as the file it points to");
    }
    const std::wstring hard = absolute(L"nib-adapter-identity\\hard.txt");
    expect(CreateHardLinkW(hard.c_str(), real.c_str(), nullptr) != 0, "a hard link is made");
    const Identity hard_identity = read_identity(reads, hard);
    expect(hard_identity.has_value() && !same(files, hard_identity, plain),
           "the two names of a hard link keep different final paths (separate tabs)");
}

// 保存（一時ファイルのハンドルから作る名前）と外の変更の読み直しも、junction を解いた同じ名前。
void verify_written_and_reloaded(Expect expect, win32::Win32FileAdapter &files,
                                 win32::Win32DocumentReader &reads)
{
    const std::wstring through = absolute(std::wstring(junction_folder) + L"\\saved.txt");
    const auto written = files.write(path_of(through), "saved", app::FileWriteMode::create_new);
    const Identity read_back =
        read_identity(reads, absolute(std::wstring(real_folder) + L"\\saved.txt"));
    expect(written.has_value() && same(files, written.value().identity, read_back),
           "a save through a junction names the file the open path reads");
    win32::Win32CodePageAdapter code_pages;
    const auto reloaded = win32::outside_document_read(
        app::DocumentReadRequest{path_of(through), 2, 1024, app::DocumentReadThread::worker},
        code_pages);
    expect(reloaded.document.has_value() &&
               same(files, reloaded.document.value().identity, read_back),
           "the reload read names the same file");
}
} // namespace

void verify_final_paths(Expect expect, win32::Win32FileAdapter &files)
{
    clean();
    expect(CreateDirectoryW(root, nullptr) != 0 && CreateDirectoryW(real_folder, nullptr) != 0,
           "the folders for the identity tests are made");
    const std::wstring real = absolute(std::wstring(real_folder) + L"\\" + leaf);
    put(real, "body");
    win32::Win32Worker worker;
    win32::Win32CodePageAdapter code_pages;
    win32::Win32DocumentReader reads(worker, files, code_pages);
    const Identity plain = read_identity(reads, real);
    expect(plain.has_value() && files.same_file(plain.value().final_path, path_of(real)),
           "a plain path reads as its own full path");
    std::wstring upper = real;
    CharUpperBuffW(upper.data(), static_cast<DWORD>(upper.size()));
    expect(same(files, read_identity(reads, upper), plain), "another case reads as the same file");
    if (!junction(absolute(junction_folder), absolute(real_folder)))
    {
        report_skipped("a junction", GetLastError());
        expect(false, "junctions can be made without privileges");
    }
    else
    {
        expect(same(files,
                    read_identity(reads, absolute(std::wstring(junction_folder) + L"\\" + leaf)),
                    plain),
               "a path through a junction reads as the same file");
        verify_written_and_reloaded(expect, files, reads);
    }
    verify_other_names(expect, files, reads, plain);
    clean();
}
} // namespace nenenib::tests::adapters
