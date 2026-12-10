// ADR 0204 の段 B1: エクスプローラーからファイルとフォルダを作る・名前を変える Win32 の呼び出し
// （FileEntryCalls）を、本物のフォルダで試す。一時フォルダは
// temporary_test_directory（#1103）の中に
// 固定の名前で作り、冒頭で前回の残りを消して終わりに消す。時刻は読まない。ごみ箱へ送る道は
// 「いつも断る」の決めを渡した adapter で、本物の IFileOperation をワーカーの STA
// で走らせ、ファイルが 残って not_recyclable が返ることだけを見る（本物のごみ箱を汚さない・ADR 0204
// の段 B1）。 PerformOperations がメッセージを回さない STA のワーカーで止まれば、待ちが CTest の
// TIMEOUT で落ちる。
#include "FileEntryCalls.hpp"
#include "FileEntryFailure.hpp"
#include "FileHandle.hpp"
#include "FilePath.hpp"
#include "NativePath.hpp"
#include "RecycleRule.hpp"
#include "TemporaryTestDirectory.hpp"
#include "TrashCall.hpp"
#include "TrashOutcome.hpp"
#include "TrashRequest.hpp"
#include "Utf16.hpp"
#include "Win32FileEntryAdapter.hpp"
#include "Win32Worker.hpp"

#include <shobjidl_core.h>
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <semaphore>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
namespace core = nenenib::core;
namespace adapters = nenenib::adapters::win32;
using nenenib::application::FileEntryFailure;
using nenenib::application::TrashOutcome;
using nenenib::application::TrashRequest;
using Arrivals = std::counting_semaphore<>;

std::size_t &failures()
{
    static std::size_t count = 0;
    return count;
}

std::size_t &checks()
{
    static std::size_t count = 0;
    return count;
}

void expect(bool condition, const char *message)
{
    ++checks();
    if (!condition)
    {
        ++failures();
        std::fprintf(stderr, "FAIL: %s\n", message);
    }
}

[[nodiscard]] std::wstring wide(std::string_view utf8)
{
    return adapters::native_path(core::to_utf16(utf8).value_or(std::wstring{}));
}

[[nodiscard]] DWORD attributes_of(std::string_view utf8)
{
    return GetFileAttributesW(wide(utf8).c_str());
}

[[nodiscard]] bool is_file(std::string_view utf8)
{
    const DWORD attributes = attributes_of(utf8);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

[[nodiscard]] bool is_folder(std::string_view utf8)
{
    const DWORD attributes = attributes_of(utf8);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

[[nodiscard]] std::size_t size_of(std::string_view utf8)
{
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (GetFileAttributesExW(wide(utf8).c_str(), GetFileExInfoStandard, &data) == FALSE)
    {
        return SIZE_MAX;
    }
    return (static_cast<std::size_t>(data.nFileSizeHigh) << 32U) | data.nFileSizeLow;
}

// 経路の最後の段の、ディスクに在る綴り（大小を見るため）。
[[nodiscard]] std::wstring stored_name(std::string_view folder, std::wstring_view pattern)
{
    WIN32_FIND_DATAW found{};
    const std::wstring query = wide(folder) + L"\\" + std::wstring(pattern);
    HANDLE handle = FindFirstFileW(query.c_str(), &found);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return {};
    }
    FindClose(handle);
    return found.cFileName;
}

void write_bytes(std::string_view utf8, std::string_view bytes)
{
    const nenenib::adapters::win32::FileHandle file(CreateFileW(wide(utf8).c_str(), GENERIC_WRITE,
                                                                0, nullptr, CREATE_ALWAYS,
                                                                FILE_ATTRIBUTE_NORMAL, nullptr));
    DWORD written = 0;
    static_cast<void>(
        WriteFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr));
}

[[nodiscard]] core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

void verify_failure_codes()
{
    expect(adapters::entry_failure_of(ERROR_FILE_EXISTS) == FileEntryFailure::already_exists &&
               adapters::entry_failure_of(ERROR_ALREADY_EXISTS) == FileEntryFailure::already_exists,
           "both exists codes are already_exists");
    expect(adapters::entry_failure_of(ERROR_ACCESS_DENIED) == FileEntryFailure::access_denied,
           "access denied is access_denied");
    expect(adapters::entry_failure_of(ERROR_SHARING_VIOLATION) == FileEntryFailure::in_use &&
               adapters::entry_failure_of(ERROR_LOCK_VIOLATION) == FileEntryFailure::in_use,
           "a sharing or lock violation is in_use");
    expect(adapters::entry_failure_of(ERROR_FILE_NOT_FOUND) == FileEntryFailure::not_found &&
               adapters::entry_failure_of(ERROR_PATH_NOT_FOUND) == FileEntryFailure::not_found &&
               adapters::entry_failure_of(ERROR_BAD_NETPATH) == FileEntryFailure::not_found,
           "missing files, folders and network places are not_found");
    expect(adapters::entry_failure_of(ERROR_INVALID_NAME) == FileEntryFailure::invalid_name,
           "an invalid name is invalid_name");
    expect(adapters::entry_failure_of(ERROR_DISK_FULL) == FileEntryFailure::failed,
           "other codes are failed");
    expect(adapters::entry_child("C:\\work", "a.txt") == "C:\\work\\a.txt" &&
               adapters::entry_child("C:\\", "a.txt") == "C:\\a.txt" &&
               adapters::entry_child("C:/work/", "a.txt") == "C:/work/a.txt",
           "a child joins with one separator");
}

void verify_create_file(const std::string &root)
{
    const auto folder = path_of(root);
    const auto made = adapters::create_file_in(folder, "new.txt");
    expect(made.has_value() && made.value().text() == root + "\\new.txt",
           "a new file is made under the folder and its path is returned");
    expect(is_file(root + "\\new.txt") && size_of(root + "\\new.txt") == 0,
           "the new file is empty");
    write_bytes(root + "\\new.txt", "kept");
    const auto again = adapters::create_file_in(folder, "new.txt");
    expect(!again.has_value() && again.error() == FileEntryFailure::already_exists,
           "making the same name again is already_exists");
    expect(size_of(root + "\\new.txt") == 4, "the existing file is not overwritten");
    const auto upper = adapters::create_file_in(folder, "NEW.txt");
    expect(!upper.has_value() && upper.error() == FileEntryFailure::already_exists,
           "a name that differs only in case is the same file");
    const auto japanese = adapters::create_file_in(folder, "日本語.md");
    expect(japanese.has_value() && is_file(root + "\\日本語.md"), "a UTF-8 name is made as is");
    const auto missing = adapters::create_file_in(path_of(root + "\\absent"), "a.txt");
    expect(!missing.has_value() && missing.error() == FileEntryFailure::not_found,
           "a missing folder is not_found");
}

void verify_create_folder(const std::string &root)
{
    const auto folder = path_of(root);
    const auto made = adapters::create_folder_in(folder, "sub");
    expect(made.has_value() && made.value().text() == root + "\\sub" && is_folder(root + "\\sub"),
           "a new folder is made under the folder");
    const auto again = adapters::create_folder_in(folder, "sub");
    expect(!again.has_value() && again.error() == FileEntryFailure::already_exists,
           "making the same folder again is already_exists");
    const auto over_file = adapters::create_folder_in(folder, "new.txt");
    expect(!over_file.has_value() && over_file.error() == FileEntryFailure::already_exists,
           "a folder is not made over a file of the same name");
    const auto file_over = adapters::create_file_in(folder, "sub");
    expect(!file_over.has_value() && file_over.error() == FileEntryFailure::already_exists,
           "a file is not made over a folder of the same name");
}

void verify_rename(const std::string &root)
{
    write_bytes(root + "\\old.txt", "body");
    const auto renamed = adapters::rename_entry(path_of(root + "\\old.txt"), "fresh.md");
    expect(renamed.has_value() && renamed.value().text() == root + "\\fresh.md",
           "a file is renamed in its folder and the new path is returned");
    expect(!is_file(root + "\\old.txt") && size_of(root + "\\fresh.md") == 4,
           "the content moves with the name");
    const auto taken = adapters::rename_entry(path_of(root + "\\fresh.md"), "new.txt");
    expect(!taken.has_value() && taken.error() == FileEntryFailure::already_exists,
           "renaming onto an existing name is already_exists");
    expect(size_of(root + "\\new.txt") == 4 && is_file(root + "\\fresh.md"),
           "neither file changes when the name is taken");
    const auto cased = adapters::rename_entry(path_of(root + "\\fresh.md"), "Fresh.md");
    expect(cased.has_value() && stored_name(root, L"fresh.md") == L"Fresh.md",
           "a change of case only renames the same file");
    const auto folder = adapters::rename_entry(path_of(root + "\\sub"), "renamed");
    expect(folder.has_value() && is_folder(root + "\\renamed") && !is_folder(root + "\\sub"),
           "a folder is renamed");
    const auto missing = adapters::rename_entry(path_of(root + "\\absent.txt"), "b.txt");
    expect(!missing.has_value() && missing.error() == FileEntryFailure::not_found,
           "renaming a missing file is not_found");
}

void verify_rename_in_use(const std::string &root)
{
    write_bytes(root + "\\held.txt", "x");
    {
        // 共有の削除を許さずに開いている間は名前を変えられない。
        const adapters::FileHandle held(CreateFileW(wide(root + "\\held.txt").c_str(), GENERIC_READ,
                                                    FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                                    FILE_ATTRIBUTE_NORMAL, nullptr));
        const auto renamed = adapters::rename_entry(path_of(root + "\\held.txt"), "moved.txt");
        expect(!renamed.has_value() && renamed.error() == FileEntryFailure::in_use,
               "a file held open by another handle is in_use");
    }
    expect(is_file(root + "\\held.txt"), "the held file keeps its name");
}

// 試験だけの決め: どの場所でもごみ箱へ送らない（本物のごみ箱を汚さずに断る道を通す）。
[[nodiscard]] bool never_recycle(DWORD) noexcept
{
    return false;
}

void verify_recycle_rule()
{
    const auto recycle = static_cast<DWORD>(TSF_DELETE_RECYCLE_IF_POSSIBLE);
    expect(adapters::recycle_allowed(recycle) &&
               adapters::recycle_allowed(recycle | static_cast<DWORD>(TSF_COPY_HARD_LINK)),
           "the recycle flag allows the trash");
    expect(!adapters::recycle_allowed(0) &&
               !adapters::recycle_allowed(static_cast<DWORD>(TSF_COPY_HARD_LINK)),
           "without the recycle flag the trash is refused");
    expect(adapters::trash_failure_of(HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) ==
                   FileEntryFailure::not_found &&
               adapters::trash_failure_of(HRESULT_FROM_WIN32(ERROR_CANCELLED)) ==
                   FileEntryFailure::cancelled &&
               adapters::trash_failure_of(COPYENGINE_E_USER_CANCELLED) ==
                   FileEntryFailure::cancelled &&
               adapters::trash_failure_of(E_FAIL) == FileEntryFailure::failed,
           "shell results map to failures");
    // 完全に消す寸前の OS の警告（FOF_WANTNUKEWARNING）は FOF_NOCONFIRMATION より強い（レビュー
    // m-1・ (i) が効かない場所の 3 段目）。箱は出さないまま、ごみ箱へ送る旗を立てる。
    const DWORD flags = adapters::trash_flags;
    expect((flags & static_cast<DWORD>(FOF_WANTNUKEWARNING)) != 0 &&
               (flags & static_cast<DWORD>(FOF_ALLOWUNDO)) != 0 &&
               (flags & static_cast<DWORD>(FOFX_RECYCLEONDELETE)) != 0,
           "the trash warns before an item would be destroyed instead of recycled");
}

// 合図を待ちながら、count 件の結果がたまるまで引く。止まれば CTest の TIMEOUT で落ちる。
[[nodiscard]] std::vector<TrashOutcome> until_outcomes(adapters::Win32FileEntryAdapter &entries,
                                                       Arrivals &arrived, std::size_t count)
{
    std::vector<TrashOutcome> outcomes;
    while (outcomes.size() < count)
    {
        arrived.acquire();
        for (auto &outcome : entries.collect())
        {
            outcomes.push_back(std::move(outcome));
        }
    }
    return outcomes;
}

[[nodiscard]] bool refused_outcome(const TrashOutcome &outcome, std::uint64_t ticket,
                                   const std::string &path)
{
    return outcome.ticket == ticket && outcome.path.text() == path && !outcome.result.has_value() &&
           outcome.result.error() == FileEntryFailure::not_recyclable;
}

void verify_trash_refused(const std::string &root)
{
    write_bytes(root + "\\doomed.txt", "keep");
    expect(CreateDirectoryW(wide(root + "\\doomed-folder").c_str(), nullptr) != FALSE,
           "the folder to trash is made");
    write_bytes(root + "\\doomed-folder\\inner.txt", "keep");
    adapters::Win32Worker worker;
    adapters::Win32FileEntryAdapter entries(worker, never_recycle);
    Arrivals arrived{0};
    entries.bind([&arrived] { arrived.release(); });
    entries.trash(TrashRequest{.path = path_of(root + "\\doomed.txt"), .ticket = 7});
    entries.trash(TrashRequest{.path = path_of(root + "\\doomed-folder"), .ticket = 8});
    entries.trash(TrashRequest{.path = path_of(root + "\\absent.txt"), .ticket = 9});
    const auto outcomes = until_outcomes(entries, arrived, 3);
    expect(outcomes.size() == 3 && refused_outcome(outcomes[0], 7, root + "\\doomed.txt") &&
               refused_outcome(outcomes[1], 8, root + "\\doomed-folder"),
           "a refused trash returns not_recyclable in the asked order");
    expect(outcomes.size() == 3 && outcomes[2].ticket == 9 && !outcomes[2].result.has_value() &&
               outcomes[2].result.error() == FileEntryFailure::not_found,
           "trashing a missing path is not_found");
    expect(size_of(root + "\\doomed.txt") == 4 && size_of(root + "\\doomed-folder\\inner.txt") == 4,
           "a refused trash leaves the file and the folder");
}

// 窓を閉じる途中: 頼んだ直後に adapter を壊し、ワーカーが走っている仕事の終わりを待って止まる。
void verify_trash_while_closing(const std::string &root)
{
    write_bytes(root + "\\closing.txt", "keep");
    {
        adapters::Win32Worker worker;
        adapters::Win32FileEntryAdapter entries(worker, never_recycle);
        entries.bind([] {});
        entries.trash(TrashRequest{.path = path_of(root + "\\closing.txt"), .ticket = 1});
        entries.trash(TrashRequest{.path = path_of(root + "\\closing.txt"), .ticket = 2});
    }
    expect(size_of(root + "\\closing.txt") == 4, "closing during a trash leaves the file");
}

int run_tests()
{
    const std::wstring base = adapters::full_path(L"nib-file-entries");
    const std::string root = core::to_utf8(base).value_or(std::string{});
    expect(!root.empty() && CreateDirectoryW(adapters::native_path(base).c_str(), nullptr) != FALSE,
           "the test folder is made");
    verify_failure_codes();
    verify_create_file(root);
    verify_create_folder(root);
    verify_rename(root);
    verify_rename_in_use(root);
    verify_recycle_rule();
    verify_trash_refused(root);
    verify_trash_while_closing(root);
    std::printf("File entry adapter: %zu checks, %zu failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
} // namespace

int main()
{
    const auto directory = nenenib::tests::temporary_test_directory(L"file-entries");
    if (!directory.has_value())
    {
        std::fprintf(stderr, "FAIL: the temporary test folder is not made (error %lu)\n",
                     static_cast<unsigned long>(directory.error()));
        return 1;
    }
    const int result = run_tests();
    nenenib::tests::remove_temporary_test_directory(directory.value());
    return result;
}
