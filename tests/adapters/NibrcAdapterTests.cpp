// #2373: `.nibrc` の置き場と読み（ADR 0206 の決定 1・2）を、temporary_test_directory（#1103）の中の
// 一時フォルダで測る。使う人の本物の %USERPROFILE%\.nibrc は作らず読まない: 置き場の列は一時の
// フォルダの経路を渡し、環境変数の読みはこの process の USERPROFILE を一時のフォルダへ差し替えて
// 確かめる。時刻も乱数も使わない（ARC-007）。
#include "FilePath.hpp"
#include "NibrcFailure.hpp"
#include "NibrcLimits.hpp"
#include "NibrcSource.hpp"
#include "NibrcWriteFailure.hpp"
#include "TemporaryTestDirectory.hpp"
#include "Utf16.hpp"
#include "Win32FileAdapter.hpp"
#include "Win32NibrcAdapter.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdio>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
namespace core = nenenib::core;
namespace adapters = nenenib::adapters::win32;
using Failure = nenenib::application::NibrcFailure;

constexpr wchar_t home[] = L"nib-home";
constexpr wchar_t config[] = L"nib-home/.config";
constexpr wchar_t nested_folder[] = L"nib-home/.config/nib";
constexpr char direct_path[] = "nib-home/.nibrc";
constexpr char nested_path[] = "nib-home/.config/nib/nibrc";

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

std::size_t &unmeasured()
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

core::FilePath path_of(std::string_view text)
{
    auto parsed = core::FilePath::parse(text);
    expect(parsed.has_value(), "the test path is valid");
    return std::move(parsed).value_or(core::FilePath::parse("C:\\invalid").value());
}

std::vector<core::FilePath> places()
{
    return {path_of(direct_path), path_of(nested_path)};
}

// 書き直しの lock（設定の置き場の代わり・`.nibrc` の隣ではない）。
[[nodiscard]] std::optional<core::FilePath> lock_place()
{
    return path_of("nib-home/settings/nibrc.lock");
}

// 読んだ答えの 1 枚（無い・失敗なら値なし）。
using Answer = std::expected<std::optional<nenenib::application::NibrcSource>, Failure>;
[[nodiscard]] std::optional<nenenib::application::NibrcSource> source_of(const Answer &answer)
{
    return answer.has_value() ? answer.value() : std::nullopt;
}

// 開く置き場の経路の文字（無ければ空・#2443）。
[[nodiscard]] std::string found_text(adapters::Win32NibrcAdapter &nibrc)
{
    const auto found = nibrc.found();
    return found.has_value() ? std::string(found.value().text()) : std::string{};
}

void put(adapters::Win32FileAdapter &files, std::string_view path, std::string_view bytes)
{
    expect(files.write(path_of(path), bytes).has_value(), "the test file is written");
}

void remove_files()
{
    DeleteFileW(L"nib-home/.nibrc");
    RemoveDirectoryW(L"nib-home/.nibrc");
    DeleteFileW(L"nib-home/.config/nib/nibrc");
    DeleteFileW(L"nib-home/target");
}

// 2 つの置き場の順: 直下が在れば直下だけ、無ければ `.config\nib\nibrc`、どちらも無ければ値なし。
void verify_order(adapters::Win32FileAdapter &files)
{
    adapters::Win32NibrcAdapter nibrc(files, places(), lock_place());
    const auto none = nibrc.read();
    expect(none.has_value() && !none.value().has_value(), "no .nibrc in either place reads none");
    expect(!nibrc.found().has_value() && nibrc.places().size() == 2 &&
               nibrc.places().front().text() == direct_path,
           "no .nibrc in either place is found nowhere, and the places keep their order (#2443)");
    put(files, nested_path, "set nowrap\n");
    expect(found_text(nibrc) == nested_path,
           "without the direct file the nested one is the one to open (#2443)");
    const auto nested = nibrc.read();
    const auto nested_source = source_of(nested);
    expect(nested_source.has_value() && nested_source.value().bytes == "set nowrap\n" &&
               nested_source.value().path.text() == nested_path,
           "without the direct file the nested one is read");
    put(files, direct_path, "set wrap\n");
    const auto direct = nibrc.read();
    const auto direct_source = source_of(direct);
    expect(direct_source.has_value() && direct_source.value().bytes == "set wrap\n" &&
               direct_source.value().path.text() == direct_path,
           "the direct file wins and only one file is read (no mixing)");
    expect(found_text(nibrc) == direct_path,
           "with both files the direct one, which is in effect, is the one to open (#2443)");
    adapters::Win32NibrcAdapter nowhere(files, {}, lock_place());
    const auto empty = nowhere.read();
    expect(empty.has_value() && !empty.value().has_value(), "no places read as no file");
    remove_files();
}

// BOM と CRLF はバイト列のまま返す（行の分け方は core の nibrc_lines の 1 本）。
void verify_bytes_untouched(adapters::Win32FileAdapter &files)
{
    adapters::Win32NibrcAdapter nibrc(files, places(), lock_place());
    const std::string bytes = "\xEF\xBB\xBF\" comment\r\nset nowrap\r\nset so=3\n";
    put(files, direct_path, bytes);
    const auto read = nibrc.read();
    const auto source = source_of(read);
    expect(source.has_value() && source.value().bytes == bytes,
           "the BOM, CRLF and mixed line ends come back byte for byte");
    remove_files();
}

// 上限ちょうどは読み、1 バイトでも超えれば読まずに too_large。
void verify_limit(adapters::Win32FileAdapter &files)
{
    adapters::Win32NibrcAdapter nibrc(files, places(), lock_place());
    put(files, direct_path, std::string(core::nibrc_byte_limit, '"'));
    const auto limit = nibrc.read();
    const auto source = source_of(limit);
    expect(source.has_value() && source.value().bytes.size() == core::nibrc_byte_limit,
           "a .nibrc of exactly 64 KiB is read");
    put(files, direct_path, std::string(core::nibrc_byte_limit + 1U, '"'));
    const auto over = nibrc.read();
    expect(!over && over.error() == Failure::too_large, "a .nibrc over 64 KiB is too large");
    expect(found_text(nibrc) == direct_path,
           "a .nibrc over 64 KiB is still the one to open, to fix it (#2443)");
    remove_files();
}

// 在るのに読めなければそこで止まり、次の置き場へ逃げない。
void verify_unreadable(adapters::Win32FileAdapter &files)
{
    adapters::Win32NibrcAdapter nibrc(files, places(), lock_place());
    put(files, nested_path, "set nowrap\n");
    expect(CreateDirectoryW(L"nib-home/.nibrc", nullptr) != 0, "a folder named .nibrc is made");
    const auto folder = nibrc.read();
    expect(!folder && folder.error() == Failure::unreadable,
           "a folder named .nibrc is unreadable and the nested file is not read instead");
    expect(found_text(nibrc) == direct_path, "opening stops at the same place as reading (#2443)");
    RemoveDirectoryW(L"nib-home/.nibrc");
    put(files, direct_path, "set wrap\n");
    const HANDLE held = CreateFileW(L"nib-home/.nibrc", GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(held != INVALID_HANDLE_VALUE, "the .nibrc is held without sharing");
    const auto locked = nibrc.read();
    expect(!locked && locked.error() == Failure::unreadable,
           "a .nibrc another program holds without sharing is unreadable");
    if (held != INVALID_HANDLE_VALUE)
    {
        CloseHandle(held);
    }
    remove_files();
}

// シンボリックリンクは読むだけなら実体を追う。作れない機械（開発者モードでない）では測らない。
void verify_symbolic_link(adapters::Win32FileAdapter &files)
{
    put(files, "nib-home/target", "set list\n");
    if (CreateSymbolicLinkW(L"nib-home\\.nibrc", L"target",
                            SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE) == 0)
    {
        ++unmeasured();
        std::printf("not measured: a symbolic link cannot be made here\n");
        remove_files();
        return;
    }
    adapters::Win32NibrcAdapter nibrc(files, places(), lock_place());
    const auto read = nibrc.read();
    const auto source = source_of(read);
    expect(source.has_value() && source.value().bytes == "set list\n",
           "a .nibrc that is a symbolic link reads its target");
    // 書き直しは実体を置き換え、リンクはリンクのまま（dotfiles の人・採用案 §4）。
    expect(source.has_value() && nibrc.rewrite(source.value(), "set nolist\n").has_value() &&
               (GetFileAttributesW(L"nib-home/.nibrc") & FILE_ATTRIBUTE_REPARSE_POINT) != 0 &&
               files.read(path_of("nib-home/target"), core::nibrc_byte_limit)
                       .transform([](const auto &bytes) { return std::string(bytes.view()); })
                       .value_or("") == "set nolist\n",
           "rewriting through a symbolic link replaces its target and keeps the link");
    // 指す先が無いリンクは「無い」と同じで、`.config\nib\nibrc` へ進む（読めないとは言わない）。
    DeleteFileW(L"nib-home/target");
    put(files, nested_path, "set nowrap\n");
    const auto dangling = nibrc.read();
    const auto nested = source_of(dangling);
    expect(nested.has_value() && nested.value().path.text() == nested_path,
           "a .nibrc link to nothing reads as no file and the nested one is read");
    remove_files();
}

using WriteFailure = nenenib::application::NibrcWriteFailure;

// 書き直し（#2200 の段 4）: 読んだ中身のままなら置き、変わっていれば書かず、一時ファイルも lock も
// `.nibrc` の隣に残さない。無い `.nibrc` は作らない。
void verify_rewrite(adapters::Win32FileAdapter &files)
{
    adapters::Win32NibrcAdapter nibrc(files, places(), lock_place());
    put(files, direct_path, "set so=3\n");
    const auto seen = source_of(nibrc.read());
    expect(seen.has_value(), "the file to rewrite is read");
    if (!seen.has_value())
    {
        return;
    }
    expect(nibrc.rewrite(seen.value(), "set so=9\n").has_value() &&
               source_of(nibrc.read()).value_or(seen.value()).bytes == "set so=9\n",
           "the rewrite replaces the bytes that were read");
    const auto stale = nibrc.rewrite(seen.value(), "set so=1\n");
    expect(!stale && stale.error() == WriteFailure::changed &&
               source_of(nibrc.read()).value_or(seen.value()).bytes == "set so=9\n",
           "a file changed since it was read is not overwritten");
    expect(GetFileAttributesW(L"nib-home/.nibrc.lock") == INVALID_FILE_ATTRIBUTES &&
               GetFileAttributesW(L"nib-home/settings/nibrc.lock") != INVALID_FILE_ATTRIBUTES,
           "the lock is kept beside the settings, not in the home folder");
    DeleteFileW(L"nib-home/.nibrc");
    const auto gone = nibrc.rewrite(seen.value(), "set so=1\n");
    expect(!gone && gone.error() == WriteFailure::changed &&
               GetFileAttributesW(L"nib-home/.nibrc") == INVALID_FILE_ATTRIBUTES,
           "a file that went away is not made again");
    remove_files();
}

// 読み取り専用は外さず書けない・ほかの Nib が lock を持つ間は書けない・lock の置き場が無い。
void verify_rewrite_refused(adapters::Win32FileAdapter &files)
{
    adapters::Win32NibrcAdapter nibrc(files, places(), lock_place());
    put(files, direct_path, "set so=3\n");
    const auto seen = source_of(nibrc.read());
    expect(seen.has_value(), "the file to refuse is read");
    if (!seen.has_value())
    {
        return;
    }
    const auto refused = [&seen](adapters::Win32NibrcAdapter &writer)
    {
        const auto written = writer.rewrite(seen.value(), "set so=9\n");
        return !written && written.error() == WriteFailure::unwritable;
    };
    SetFileAttributesW(L"nib-home/.nibrc", FILE_ATTRIBUTE_READONLY);
    expect(refused(nibrc) &&
               (GetFileAttributesW(L"nib-home/.nibrc") & FILE_ATTRIBUTE_READONLY) != 0,
           "a read-only .nibrc is not written and stays read-only");
    SetFileAttributesW(L"nib-home/.nibrc", FILE_ATTRIBUTE_NORMAL);
    const HANDLE held = CreateFileW(L"nib-home/settings/nibrc.lock", GENERIC_WRITE, 0, nullptr,
                                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(held != INVALID_HANDLE_VALUE && refused(nibrc), "another writer's lock is respected");
    if (held != INVALID_HANDLE_VALUE)
    {
        CloseHandle(held);
    }
    adapters::Win32NibrcAdapter lockless(files, places(), std::nullopt);
    expect(refused(lockless) &&
               source_of(nibrc.read()).value_or(seen.value()).bytes == "set so=3\n",
           "without a place for the lock nothing is written");
    WIN32_FIND_DATAW data{};
    const HANDLE left = FindFirstFileW(L"nib-home/.nibrc.nib-tmp-*", &data);
    expect(left == INVALID_HANDLE_VALUE, "no temporary file is left in the home folder");
    if (left != INVALID_HANDLE_VALUE)
    {
        FindClose(left);
    }
    remove_files();
}

// 置き場は USERPROFILE から作る。差し替えるのはこの試験の process の環境だけで（子も作らない）、
// 試験はこの後に USERPROFILE を読まないので戻さない（環境を読む API は adapters の外で使えない・
// ARC-007）。
void verify_places(const std::wstring &directory)
{
    const std::wstring profile = directory + L"\\nib-home\\";
    SetEnvironmentVariableW(L"USERPROFILE", profile.c_str());
    const auto made = adapters::home_nibrc_places();
    const auto utf8 = core::to_utf8(directory + L"\\nib-home");
    expect(utf8.has_value() && made.size() == 2 &&
               made.front().text() == utf8.value() + "\\.nibrc" &&
               made.back().text() == utf8.value() + "\\.config\\nib\\nibrc",
           "the places are %USERPROFILE%\\.nibrc then %USERPROFILE%\\.config\\nib\\nibrc");
    SetEnvironmentVariableW(L"USERPROFILE", L"relative\\home");
    expect(adapters::home_nibrc_places().empty(), "a relative USERPROFILE gives no places");
    SetEnvironmentVariableW(L"USERPROFILE", nullptr);
    expect(adapters::home_nibrc_places().empty(), "no USERPROFILE gives no places");
}

int run_tests(const std::wstring &directory)
{
    expect(CreateDirectoryW(home, nullptr) != 0 && CreateDirectoryW(config, nullptr) != 0 &&
               CreateDirectoryW(nested_folder, nullptr) != 0,
           "the temporary home is created");
    adapters::Win32FileAdapter files;
    verify_order(files);
    verify_bytes_untouched(files);
    verify_limit(files);
    verify_unreadable(files);
    verify_symbolic_link(files);
    verify_rewrite(files);
    verify_rewrite_refused(files);
    verify_places(directory);
    DeleteFileW(L"nib-home/settings/nibrc.lock");
    RemoveDirectoryW(L"nib-home/settings");
    RemoveDirectoryW(nested_folder);
    RemoveDirectoryW(config);
    RemoveDirectoryW(home);
    std::printf("Nibrc adapter: %zu checks, %zu failures, %zu not measured\n", checks(), failures(),
                unmeasured());
    return failures() == 0 ? 0 : 1;
}
} // namespace

int main()
{
    const auto directory = nenenib::tests::temporary_test_directory(L"nibrc");
    if (!directory.has_value())
    {
        std::fprintf(stderr, "FAIL: the temporary test folder is not made (error %lu)\n",
                     static_cast<unsigned long>(directory.error()));
        return 1;
    }
    const int result = run_tests(directory.value());
    nenenib::tests::remove_temporary_test_directory(directory.value());
    return result;
}
