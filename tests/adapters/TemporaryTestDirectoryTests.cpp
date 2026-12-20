// #2376: 試験の置き場の道具 temporary_test_directory が、前の走りの残骸（死んだ pid の
// `nib-tests-<pid>-<name>`）が在っても落ちず、その残骸を消すことを測る。残骸の名前を読む比べが
// UCRT の `wmemcmp` へ行くと、桁数と name の長さによって揃っていない番地を 8 バイトずつ読み、
// Debug の UBSan が落とす。窓も OS の共有の状態も触らない。時刻は読まない。
#include "TemporaryTestDirectory.hpp"

#include "TemporaryFiles.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace
{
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

void expect(bool condition, const char *description)
{
    ++checks();
    if (!condition)
    {
        ++failures();
        std::fprintf(stderr, "FAIL: %s\n", description);
    }
}

// 死んだ pid の代わりに置く pid。Windows の pid は 4 の倍数だが、OpenProcess は下位 2 bit を
// 見ないので、奇数の pid（13 は 12）が生きた pid を開くことがある（#2416）。桁数ごと（1〜10）に
// 奇数の候補を並べ、置く直前に process_alive で死んでいると確かめた最初の 1 つだけを使う。
// 死んだ候補が無い桁は置かない。名前の尻の比べの先頭の番地が桁ごとに 1 字ずつずれる。
std::optional<std::uint32_t> dead_pid_of(std::size_t digits)
{
    for (const std::uint64_t digit : {1U, 3U, 5U, 7U, 9U})
    {
        std::uint64_t pid = 0;
        for (std::size_t i = 0; i < digits; ++i)
        {
            pid = pid * 10 + digit;
        }
        const auto candidate = static_cast<std::uint32_t>(pid);
        if (pid <= UINT32_MAX && !nenenib::adapters::win32::process_alive(candidate))
        {
            return candidate;
        }
    }
    return std::nullopt;
}

std::vector<std::uint32_t> dead_pids()
{
    std::vector<std::uint32_t> found;
    for (std::size_t digits = 1; digits <= 10; ++digits)
    {
        if (const auto pid = dead_pid_of(digits); pid.has_value())
        {
            found.push_back(pid.value());
        }
    }
    return found;
}

std::wstring root()
{
    std::wstring buffer(MAX_PATH + 1, L'\0');
    const DWORD written = GetTempPathW(static_cast<DWORD>(buffer.size()), buffer.data());
    buffer.resize(written);
    return buffer;
}

std::wstring remnant_of(std::uint32_t pid, std::wstring_view name)
{
    return root() + std::format(L"nib-tests-{}-{}", pid, name);
}

bool exists(const std::wstring &path)
{
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

void plant(std::uint32_t pid, std::wstring_view name)
{
    const auto folder = remnant_of(pid, name);
    CreateDirectoryW(folder.c_str(), nullptr);
    const auto file = CreateFileW((folder + L"\\leftover.txt").c_str(), GENERIC_WRITE, 0, nullptr,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE)
    {
        CloseHandle(file);
    }
}

// name の長さを変え（1 字・2 字・8 字・9 字・13 字）、残骸を桁ごとに置いてから作る。
void verify_name(std::wstring_view name)
{
    const auto dead = dead_pids();
    expect(!dead.empty(), "at least one digit count has a dead pid to plant");
    for (const auto pid : dead)
    {
        plant(pid, name);
    }
    // 形の違う名前（桁に字が混じる・別の name の尻・前置きが違う）は消されずに残る。
    const auto letters = root() + std::format(L"nib-tests-12x4-{}", name);
    const auto other = root() + std::format(L"nib-tests-1333-{}-x", name);
    const auto stranger = root() + std::format(L"nib-test-1333-{}", name);
    for (const auto *keep : {&letters, &other, &stranger})
    {
        CreateDirectoryW(keep->c_str(), nullptr);
    }
    const auto directory = nenenib::tests::temporary_test_directory(name);
    expect(directory.has_value(), "the folder is made beside dead remnants");
    bool all_gone = true;
    for (const auto pid : dead)
    {
        all_gone = all_gone && !exists(remnant_of(pid, name));
    }
    expect(all_gone, "the remnants of dead processes are removed");
    expect(exists(letters) && exists(other) && exists(stranger),
           "names of another shape are left alone");
    for (const auto *keep : {&letters, &other, &stranger})
    {
        RemoveDirectoryW(keep->c_str());
    }
    if (directory.has_value())
    {
        nenenib::tests::remove_temporary_test_directory(directory.value());
    }
}

void verify_wide_text_at()
{
    using nenenib::tests::wide_text_at;
    expect(wide_text_at(L"abcdef", 0, L"abc") && wide_text_at(L"abcdef", 3, L"def") &&
               wide_text_at(L"abcdef", 6, L""),
           "the part is found where it sits");
    expect(!wide_text_at(L"abcdef", 1, L"abc") && !wide_text_at(L"abcdef", 4, L"def") &&
               !wide_text_at(L"abcdef", 7, L""),
           "a part that differs, runs past the end or starts past the end is refused");
}
} // namespace

int main()
{
    verify_wide_text_at();
    for (const std::wstring_view name :
         {L"a", L"ab", L"nibrc", L"autosave", L"snippets", L"file-entries", L"autosave-pair"})
    {
        verify_name(name);
    }
    if (failures() != 0)
    {
        std::fprintf(stderr, "Temporary test directory: %zu of %zu checks failed\n", failures(),
                     checks());
        return 1;
    }
    std::printf("Temporary test directory passed: %zu checks\n", checks());
    return 0;
}
