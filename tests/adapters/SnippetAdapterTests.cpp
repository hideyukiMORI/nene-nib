// ADR 0205（#2264）: 自分で登録するスニペットのフォルダの読み（SnippetFolderCalls と
// Win32SnippetAdapter）を本物のフォルダで試す。フォルダが無い（作らない）、MAX_PATH を越える経路、
// 読めないファイル（共有なしで開いたまま）、上限を越える大きさ、スニペットでない名前を見る。一時
// フォルダは temporary_test_directory（#1103）の中に作り、終わりに消す。時刻は読まない。フォルダを
// エクスプローラーで開く道は窓を出すので呼ばない（設計席が実機で確かめる）。
#include "FileHandle.hpp"
#include "FilePath.hpp"
#include "NativePath.hpp"
#include "SnippetFolderCalls.hpp"
#include "TemporaryTestDirectory.hpp"
#include "UserSnippetBook.hpp"
#include "UserSnippetLimits.hpp"
#include "UserSnippetProblem.hpp"
#include "Utf16.hpp"
#include "Win32SnippetAdapter.hpp"
#include "Win32Worker.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdio>
#include <optional>
#include <semaphore>
#include <stop_token>
#include <string>
#include <string_view>

namespace
{
namespace core = nenenib::core;
namespace adapters = nenenib::adapters::win32;
using core::UserSnippetProblem;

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

[[nodiscard]] core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

[[nodiscard]] bool made(std::string_view utf8)
{
    return CreateDirectoryW(wide(utf8).c_str(), nullptr) != FALSE;
}

void write_bytes(std::string_view utf8, std::string_view bytes)
{
    const adapters::FileHandle file(CreateFileW(wide(utf8).c_str(), GENERIC_WRITE, 0, nullptr,
                                                CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    DWORD written = 0;
    static_cast<void>(
        WriteFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr));
}

constexpr std::string_view log_snippet = R"j({"Log": {"prefix": "log", "body": "print($1)"
}
})j";

void verify_missing_folder(const std::string &root)
{
    const auto book = adapters::read_snippet_folder(path_of(root + "\\absent"));
    expect(book.snippets.empty() && book.notices.empty(), "a missing folder reads as empty");
    expect(GetFileAttributesW(wide(root + "\\absent").c_str()) == INVALID_FILE_ATTRIBUTES,
           "reading does not make the folder");
}

// 名前の順に読み、スニペットでない名前とフォルダは見ない。読めないファイルと大きすぎるファイルは
// そのファイルだけを飛ばして知らせる。
void verify_folder(const std::string &root)
{
    const std::string folder = root + "\\snippets";
    expect(made(folder) && made(folder + "\\nested.json"), "the snippet folder is made");
    write_bytes(folder + "\\python.json", log_snippet);
    write_bytes(folder + "\\notes.txt", "{");
    write_bytes(folder + "\\big.code-snippets",
                std::string(core::user_snippet_file_bytes + 1U, ' '));
    write_bytes(folder + "\\locked.json", log_snippet);
    const adapters::FileHandle held(CreateFileW(wide(folder + "\\locked.json").c_str(),
                                                GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                                                FILE_ATTRIBUTE_NORMAL, nullptr));
    const auto book = adapters::read_snippet_folder(path_of(folder));
    expect(book.snippets.size() == 1 && book.snippets.front().languages.front() == "python",
           "the language file is read");
    expect(book.notices.size() == 2 && book.notices.at(0).file == "big.code-snippets" &&
               book.notices.at(0).problem == UserSnippetProblem::too_large &&
               book.notices.at(1).file == "locked.json" &&
               book.notices.at(1).problem == UserSnippetProblem::unreadable,
           "a file over the limit and a locked file are named in name order");
}

// MAX_PATH を越える経路のフォルダも読み、adapter はワーカーで読んで合図する。
void verify_long_path(const std::string &root)
{
    std::string folder = root;
    for (int depth = 0; depth < 6; ++depth)
    {
        folder += "\\" + std::string(60, static_cast<char>('a' + depth));
        expect(made(folder), "a deep folder is made");
    }
    expect(folder.size() > MAX_PATH, "the folder path is longer than MAX_PATH");
    write_bytes(folder + "\\all.code-snippets", log_snippet);
    std::binary_semaphore arrived(0);
    std::optional<core::UserSnippetBook> book;
    {
        adapters::Win32Worker worker;
        adapters::Win32SnippetAdapter snippets(worker, path_of(folder));
        snippets.bind([&arrived] { arrived.release(); });
        snippets.request();
        arrived.acquire();
        book = snippets.collect();
    }
    expect(book.has_value() && book.value().snippets.size() == 1 &&
               book.value().snippets.front().languages.empty() && book.value().notices.empty(),
           "the adapter reads a folder past MAX_PATH on the worker");
}

// 置き場が分からなければ、読みは空・開くは location_unavailable。
void verify_no_location()
{
    std::binary_semaphore arrived(0);
    adapters::Win32Worker worker;
    adapters::Win32SnippetAdapter snippets(worker, std::nullopt);
    snippets.bind([&arrived] { arrived.release(); });
    snippets.request();
    arrived.acquire();
    const auto book = snippets.collect();
    expect(book.has_value() && book.value().snippets.empty() && book.value().notices.empty(),
           "no location reads as empty");
    snippets.open_folder();
    arrived.acquire();
    const auto opened = snippets.collect_opened();
    expect(opened.size() == 1 && !opened.front().has_value() &&
               opened.front().error() ==
                   nenenib::application::SnippetFolderFailure::location_unavailable,
           "opening with no location fails without touching the shell");
}

// 先に頼んだ仕事が終わるまで待つ（ワーカーは 1 本で、頼んだ順に走る）。
void settle(adapters::Win32Worker &worker)
{
    std::binary_semaphore done(0);
    worker.post([&done](const std::stop_token &) { done.release(); });
    done.acquire();
}

// 窓に結ぶ前に読みと開く頼みが済む（起動の途中の箱で止まっている間など・#2514）。結んだときに
// 1 回だけ知らせる。
void verify_late_bind()
{
    std::counting_semaphore<> arrived(0);
    adapters::Win32Worker worker;
    adapters::Win32SnippetAdapter snippets(worker, std::nullopt);
    snippets.request();
    snippets.open_folder();
    settle(worker);
    snippets.bind([&arrived] { arrived.release(); });
    expect(arrived.try_acquire() && !arrived.try_acquire(),
           "snippets read before the window is bound are told once");
    expect(snippets.collect().has_value() && snippets.collect_opened().size() == 1,
           "the results that arrived early are collected");
}

int run_tests()
{
    const std::wstring base = adapters::full_path(L"nib-snippets");
    const std::string root = core::to_utf8(base).value_or(std::string{});
    expect(!root.empty() && CreateDirectoryW(adapters::native_path(base).c_str(), nullptr) != FALSE,
           "the test folder is made");
    verify_missing_folder(root);
    verify_folder(root);
    verify_long_path(root);
    verify_no_location();
    verify_late_bind();
    std::printf("Snippet adapter: %zu checks, %zu failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
} // namespace

int main()
{
    const auto directory = nenenib::tests::temporary_test_directory(L"snippets");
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
