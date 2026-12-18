#include "FinalPathTests.hpp"

#include "DocumentReadFinished.hpp"
#include "DocumentReadOutcome.hpp"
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
#include "WriteNaming.hpp"
#include "WrittenFile.hpp"

#include <windows.h>
#include <winioctl.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <semaphore>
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

// 裏の塊の読み（64 MiB を超えるファイルの道）の実体の名前。閾値を 0 にした読み手で、同じ道を
// 小さなファイルで通す（collect が券の印と名前を添える）。
[[nodiscard]] Identity chunked_identity(win32::Win32FileAdapter &files, const std::wstring &path)
{
    win32::Win32Worker worker;
    win32::Win32CodePageAdapter code_pages;
    win32::Win32DocumentReader reads(worker, files, code_pages, 0, 2);
    std::counting_semaphore<> arrived{0};
    reads.bind([&arrived] { arrived.release(); });
    if (reads.request(app::DocumentReadRequest{path_of(path), 4, 1024}).has_value())
    {
        return std::nullopt;
    }
    for (;;)
    {
        arrived.acquire();
        const auto outcomes = reads.collect();
        const auto found = std::ranges::find_if(
            outcomes, [](const app::DocumentReadOutcome &outcome)
            { return std::holds_alternative<app::DocumentReadFinished>(outcome); });
        if (found != outcomes.end())
        {
            const auto &finished = std::get<app::DocumentReadFinished>(*found);
            return finished.document.has_value() ? finished.document.value().identity
                                                 : std::nullopt;
        }
    }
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
    DeleteFileW(L"nib-adapter-identity\\real\\quiet.txt");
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

// 空いているドライブ文字（Z から下へ）。無ければ 0。
[[nodiscard]] wchar_t free_drive_letter()
{
    const DWORD used = GetLogicalDrives();
    for (wchar_t letter = L'Z'; letter >= L'F'; --letter)
    {
        if ((used & (1UL << static_cast<unsigned>(letter - L'A'))) == 0)
        {
            return letter;
        }
    }
    return 0;
}

// subst（DefineDosDeviceW・権限は要らない）のドライブ越しの名前も同じファイル。作ったドライブは
// 結果に依らず外す。空きの文字が無いか作れなければ理由を出して飛ばす。
void verify_subst(Expect expect, win32::Win32FileAdapter &files, win32::Win32DocumentReader &reads,
                  const Identity &plain)
{
    const wchar_t letter = free_drive_letter();
    const std::array<wchar_t, 3> drive{letter, L':', L'\0'};
    const std::wstring target = absolute(real_folder);
    if (letter == 0 || DefineDosDeviceW(0, drive.data(), target.c_str()) == 0)
    {
        report_skipped("a subst drive", GetLastError());
        return;
    }
    const std::wstring through = std::wstring(drive.data()) + L"\\" + leaf;
    expect(same(files, read_identity(reads, through), plain),
           "a path on a subst drive reads as the same file");
    expect(DefineDosDeviceW(DDD_REMOVE_DEFINITION | DDD_EXACT_MATCH_ON_REMOVE, drive.data(),
                            target.c_str()) != 0,
           "the subst drive is removed");
}

// \\localhost\<ドライブ>$ の管理共有越し（UNC）。開けなければ（管理共有が無い・権限が無い）理由を
// 出して飛ばす。UNC の最終の実パスは \\localhost\… のままで、ローカルの名前とは同じと見ない（ADR
// 0056 の 2026-12-18 の追補の残る穴）。ここでは UNC の 2 つの綴りが同じ名前になることを確かめる。
void verify_unc(Expect expect, win32::Win32FileAdapter &files, win32::Win32DocumentReader &reads,
                const Identity &plain)
{
    const std::wstring real = absolute(std::wstring(real_folder) + L"\\" + leaf);
    if (real.size() < 3 || real.at(1) != L':')
    {
        report_skipped("a UNC path (the test folder is not on a drive letter)", 0);
        return;
    }
    const std::wstring tail = real.substr(2);
    const std::wstring lower = std::wstring(L"\\\\localhost\\") + real.at(0) + L"$" + tail;
    const Identity unc = read_identity(reads, lower);
    if (!unc.has_value())
    {
        report_skipped("a UNC path through the localhost admin share", GetLastError());
        return;
    }
    std::wstring upper = lower;
    CharUpperBuffW(upper.data(), static_cast<DWORD>(upper.size()));
    expect(same(files, read_identity(reads, upper), unc),
           "two spellings of one UNC path read as the same file");
    std::printf("NOTE: the UNC path %s the local path\n",
                same(files, unc, plain) ? "reads as the same file as" : "stays apart from");
}

// 経路が指す実体（ボリュームの通し番号とファイルの番号）。CI の作業フォルダのように、今の
// フォルダが再解析点を通る機械では、最終の実パスの綴りは GetFullPathNameW の綴りと同じに
// ならない。「その名前が同じファイルを指す」は綴りでなく実体で比べる（#2385）。
[[nodiscard]] std::optional<std::array<DWORD, 3>> entity_of(const std::wstring &path)
{
    const win32::FileHandle file(
        CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    BY_HANDLE_FILE_INFORMATION information{};
    if (!file.valid() || GetFileInformationByHandle(file.get(), &information) == 0)
    {
        return std::nullopt;
    }
    return std::array<DWORD, 3>{information.dwVolumeSerialNumber, information.nFileIndexHigh,
                                information.nFileIndexLow};
}

// 読みが添えた名前が、頼んだ経路と同じ実体を指すか。綴りが違えば 1 行で知らせる。
[[nodiscard]] bool names_file_at(const Identity &identity, const std::wstring &path)
{
    if (!identity.has_value())
    {
        return false;
    }
    const std::string named(identity.value().final_path.text());
    if (named != path_of(path).text())
    {
        std::printf("NOTE: the final path is spelled %s\n", named.c_str());
    }
    const auto wide = nenenib::core::to_utf16(named);
    const auto asked = entity_of(path);
    return wide.has_value() && asked.has_value() && entity_of(wide.value()) == asked;
}

// 保存（一時ファイルのハンドルから作る名前）と外の変更の読み直しも、junction を解いた同じ名前。
void verify_written_and_reloaded(Expect expect, win32::Win32FileAdapter &files,
                                 win32::Win32DocumentReader &reads)
{
    const std::wstring through = absolute(std::wstring(junction_folder) + L"\\saved.txt");
    constexpr std::string_view saved = "saved";
    // 文書の保存と同じく名前を頼む。頼まない書き（設定・一覧・自動退避）は名前を添えない。
    const auto written = files.write(path_of(through), std::span<const std::string_view>(&saved, 1),
                                     app::FileWriteMode::create_new, app::WriteNaming::wanted);
    const auto unnamed = files.write(path_of(absolute(std::wstring(real_folder) + L"\\quiet.txt")),
                                     "quiet", app::FileWriteMode::create_new);
    expect(unnamed.has_value() && !unnamed.value().identity.has_value(),
           "a write that does not ask for the name reads no name");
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
    expect(names_file_at(plain, real), "a plain path reads as a name of the same file");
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
        expect(same(files,
                    chunked_identity(files, absolute(std::wstring(junction_folder) + L"\\" + leaf)),
                    plain),
               "the chunked read on the worker names the same file through a junction");
    }
    verify_subst(expect, files, reads, plain);
    verify_unc(expect, files, reads, plain);
    verify_other_names(expect, files, reads, plain);
    clean();
}
} // namespace nenenib::tests::adapters
