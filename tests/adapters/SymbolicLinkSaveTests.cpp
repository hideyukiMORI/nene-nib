#include "SymbolicLinkSaveTests.hpp"

#include "AutosaveId.hpp"
#include "FileFailure.hpp"
#include "FileHandle.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "FileStampBatch.hpp"
#include "FileStampRequest.hpp"
#include "FileWriteMode.hpp"
#include "FindHandle.hpp"
#include "Win32FileStampAdapter.hpp"
#include "WrittenFile.hpp"

#include <windows.h>

#include <array>
#include <cstdio>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

namespace nenenib::tests::adapters
{
namespace
{
using nenenib::adapters::win32::FileHandle;
using nenenib::adapters::win32::FindHandle;
using nenenib::adapters::win32::Win32FileAdapter;
using nenenib::application::FileFailure;
using nenenib::application::FileStamp;
using nenenib::application::FileWriteMode;
using nenenib::core::FilePath;

// CI の構成（CMake が環境変数 CI を見て定める・試験は環境変数を読まない ARC-007）では、リンクを
// 作れないことを失敗にする。
#if defined(NIB_SYMBOLIC_LINKS_REQUIRED)
constexpr bool links_required = true;
#else
constexpr bool links_required = false;
#endif

constexpr wchar_t links_root[] = L"nib-adapter-links";
constexpr wchar_t real_folder[] = L"nib-adapter-links\\dot";
constexpr wchar_t link_folder[] = L"nib-adapter-links\\home";
constexpr wchar_t folder_link[] = L"nib-adapter-links\\dirlink";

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

[[nodiscard]] FilePath path_of(std::string_view name)
{
    return FilePath::parse(name).value();
}

void put(const std::wstring &path, std::string_view text)
{
    const FileHandle file(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL, nullptr));
    DWORD done = 0;
    if (file.valid())
    {
        static_cast<void>(
            WriteFile(file.get(), text.data(), static_cast<DWORD>(text.size()), &done, nullptr));
    }
}

// リンクをたどって読む（CreateFileW の既定）。読めなければ値なし。
[[nodiscard]] std::optional<std::string> content(const std::wstring &path)
{
    const FileHandle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file.valid())
    {
        return std::nullopt;
    }
    std::array<char, 256> buffer{};
    DWORD done = 0;
    if (ReadFile(file.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &done, nullptr) == 0)
    {
        return std::nullopt;
    }
    return std::string(buffer.data(), done);
}

[[nodiscard]] bool still_link(const std::wstring &path)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

// フォルダに保存の一時ファイル（`*.nib-tmp-*`）が残っていないか。
[[nodiscard]] bool no_residue(const std::wstring &folder)
{
    WIN32_FIND_DATAW data{};
    const FindHandle search(FindFirstFileW((folder + L"\\*.nib-tmp-*").c_str(), &data));
    return !search.valid();
}

[[nodiscard]] bool linked(const std::wstring &link, const std::wstring &target, bool folder)
{
    const DWORD kind = folder ? SYMBOLIC_LINK_FLAG_DIRECTORY : 0;
    return CreateSymbolicLinkW(link.c_str(), target.c_str(),
                               kind | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE) != 0;
}

[[nodiscard]] bool clean_folders()
{
    const bool made = CreateDirectoryW(links_root, nullptr) != 0 &&
                      CreateDirectoryW(real_folder, nullptr) != 0 &&
                      CreateDirectoryW(link_folder, nullptr) != 0;
    return made;
}

// ファイルのリンク: 実体が新しいバイト列になり、リンクはリンクのまま、どちらのフォルダにも一時
// ファイルが残らない。書いた後の印と、リンクの経路で読む印が等しく、実体の大きさを持つ。
void verify_file_link(Expect expect, Win32FileAdapter &files)
{
    const std::wstring real = absolute(L"nib-adapter-links\\dot\\a.txt");
    put(real, "old");
    expect(linked(L"nib-adapter-links\\home\\a.txt", real, false), "the file link is made");
    const auto written = files.write(path_of("nib-adapter-links/home/a.txt"), "new bytes");
    expect(written.has_value(), "a save through a file link succeeds");
    expect(content(real).value_or("") == "new bytes", "the save writes the linked file");
    expect(still_link(L"nib-adapter-links\\home\\a.txt"), "the link stays a link");
    expect(no_residue(real_folder) && no_residue(link_folder), "no temporary file is left");
    const auto stamp = files.stamp(path_of("nib-adapter-links/home/a.txt"));
    const FileStamp held = stamp.value_or(FileStamp{});
    expect(stamp.has_value() && held.size == 9,
           "the stamp read through the link is the stamp of the linked file");
    expect(written.value_or(nenenib::application::WrittenFile{}).stamp.value_or(FileStamp{1, 1}) ==
               held,
           "the stamp a save through a link returns is the stamp read through the link");
    put(real, "changed outside");
    expect(!(files.stamp(path_of("nib-adapter-links/home/a.txt")).value_or(held) == held),
           "a change to the linked file changes the stamp read through the link");
}

// リンクのリンク（相対の先）と、フォルダのリンクの下の普通のファイル。
void verify_chained_links(Expect expect, Win32FileAdapter &files)
{
    const std::wstring real = absolute(L"nib-adapter-links\\dot\\b.txt");
    put(real, "old");
    expect(linked(L"nib-adapter-links\\home\\b-middle.txt", real, false) &&
               linked(L"nib-adapter-links\\home\\b.txt", L"b-middle.txt", false),
           "the chained links are made");
    expect(files.write(path_of("nib-adapter-links/home/b.txt"), "chained").has_value(),
           "a save through a link to a link succeeds");
    expect(content(real).value_or("") == "chained" &&
               still_link(L"nib-adapter-links\\home\\b.txt") &&
               still_link(L"nib-adapter-links\\home\\b-middle.txt"),
           "the save writes the last file and both links stay");
    put(absolute(L"nib-adapter-links\\dot\\c.txt"), "old");
    expect(linked(folder_link, absolute(real_folder), true), "the folder link is made");
    expect(files.write(path_of("nib-adapter-links/dirlink/c.txt"), "in folder").has_value(),
           "a save of a file under a folder link succeeds");
    expect(content(absolute(L"nib-adapter-links\\dot\\c.txt")).value_or("") == "in folder" &&
               still_link(folder_link) && no_residue(real_folder),
           "the file under the folder link is written and the folder link stays");
}

// 切れたリンク: 先のフォルダが在れば先の経路にファイルを作り（Vim と同じ）、リンクは残る。先の
// フォルダが無ければ今までどおり書けず、リンクも一時ファイルも変わらない。
void verify_dangling_links(Expect expect, Win32FileAdapter &files)
{
    const std::wstring real = absolute(L"nib-adapter-links\\dot\\d.txt");
    expect(linked(L"nib-adapter-links\\home\\d.txt", real, false), "the dangling link is made");
    expect(files.write(path_of("nib-adapter-links/home/d.txt"), "made").has_value(),
           "a save through a dangling link succeeds");
    expect(content(real).value_or("") == "made" && still_link(L"nib-adapter-links\\home\\d.txt"),
           "the save makes the file the link points to and the link stays");
    const std::wstring nowhere = absolute(L"nib-adapter-links\\none\\e.txt");
    expect(linked(L"nib-adapter-links\\home\\e.txt", nowhere, false),
           "the link into a missing folder is made");
    const auto refused = files.write(path_of("nib-adapter-links/home/e.txt"), "lost");
    expect(!refused.has_value() && refused.error() == FileFailure::unwritable,
           "a save through a link into a missing folder is unwritable");
    expect(still_link(L"nib-adapter-links\\home\\e.txt") && no_residue(link_folder),
           "the refused save leaves the link and no temporary file");
    expect(linked(L"nib-adapter-links\\home\\f.txt", absolute(L"nib-adapter-links\\dot\\f.txt"),
                  false),
           "a second dangling link is made");
    const auto stamp = files.stamp(path_of("nib-adapter-links/home/f.txt"));
    expect(!stamp.has_value() && stamp.error() == FileFailure::not_found,
           "a dangling link has no stamp and says not_found");
}

// 裏の印（#2327 の file_stamps_on_disk）もリンクをたどる: 生きたリンクは実体の印（保存の前の
// 確かめと同じ値）、切れたリンクは not_found（ADR 0202 の決定 2・まとめ枝 60）。
void verify_link_stamps_on_disk(Expect expect, Win32FileAdapter &files)
{
    using nenenib::application::AutosaveId;
    using nenenib::application::FileStampRequest;
    const std::stop_source running;
    const auto batch = nenenib::adapters::win32::file_stamps_on_disk(
        FileStampRequest{3,
                         {{AutosaveId{1}, path_of("nib-adapter-links/home/a.txt")},
                          {AutosaveId{2}, path_of("nib-adapter-links/home/f.txt")}}},
        running.get_token());
    const auto held = files.stamp(path_of("nib-adapter-links/home/a.txt"));
    expect(batch.stamps.size() == 2 && held.has_value() &&
               batch.stamps.front().second.has_value() &&
               batch.stamps.front().second.value() == held.value() &&
               batch.stamps.front().second.value().size == 15,
           "the background stamp through a link is the stamp of the linked file");
    expect(batch.stamps.size() == 2 && !batch.stamps.back().second.has_value() &&
               batch.stamps.back().second.error() == FileFailure::not_found,
           "the background stamp of a dangling link says not_found");
}

// 断る道: 読み取り専用の実体へのリンクは unwritable で、実体も一時ファイルも変わらない。リンクの
// 経路への新規保存は already_exists で、実体を書き換えない。
void verify_refused_links(Expect expect, Win32FileAdapter &files)
{
    const std::wstring locked = absolute(L"nib-adapter-links\\dot\\g.txt");
    put(locked, "kept");
    static_cast<void>(SetFileAttributesW(locked.c_str(), FILE_ATTRIBUTE_READONLY));
    expect(linked(L"nib-adapter-links\\home\\g.txt", locked, false), "the read-only link is made");
    const auto refused = files.write(path_of("nib-adapter-links/home/g.txt"), "lost");
    expect(!refused.has_value() && refused.error() == FileFailure::unwritable,
           "a save through a link to a read-only file is unwritable");
    expect(content(locked).value_or("") == "kept" &&
               still_link(L"nib-adapter-links\\home\\g.txt") && no_residue(real_folder) &&
               no_residue(link_folder),
           "the refused save leaves the read-only file, the link and no temporary file");
    static_cast<void>(SetFileAttributesW(locked.c_str(), FILE_ATTRIBUTE_NORMAL));
    const std::wstring held = absolute(L"nib-adapter-links\\dot\\h.txt");
    put(held, "held");
    expect(linked(L"nib-adapter-links\\home\\h.txt", held, false), "the link for create is made");
    const auto created =
        files.write(path_of("nib-adapter-links/home/h.txt"), "new", FileWriteMode::create_new);
    expect(!created.has_value() && created.error() == FileFailure::already_exists,
           "a new save onto a link says already_exists");
    expect(content(held).value_or("") == "held" && no_residue(real_folder),
           "the refused new save leaves the linked file as it was");
}

// CI ではリンクを作れないことを失敗にする（黙って何も見ない穴を塞ぐ）。手元では SKIP の行だけ。
void report_skipped(Expect expect, DWORD error)
{
    std::printf("SKIP: symbolic links cannot be made here (error %lu); the link save tests "
                "did not run\n",
                static_cast<unsigned long>(error));
    if (links_required)
    {
        expect(false, "symbolic links can be made on CI");
    }
}
} // namespace

void verify_symbolic_link_saves(Expect expect, Win32FileAdapter &files)
{
    if (!clean_folders())
    {
        expect(false, "the folders for the link tests are made");
        return;
    }
    if (!linked(L"nib-adapter-links\\probe", absolute(L"nib-adapter-links\\dot"), true))
    {
        report_skipped(expect, GetLastError());
        return;
    }
    verify_file_link(expect, files);
    verify_chained_links(expect, files);
    verify_dangling_links(expect, files);
    verify_link_stamps_on_disk(expect, files);
    verify_refused_links(expect, files);
}
} // namespace nenenib::tests::adapters
