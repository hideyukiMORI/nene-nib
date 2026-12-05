// #2108: 窓の位置と大きさの記録（window.v1・ADR 0199 の決定 2）のコーデックと adapter を、
// temporary_test_directory（#1103）の中の一時フォルダで測る。使う人の %LOCALAPPDATA% には触れない。
// 時刻も乱数も使わない（ARC-007）。
#include "FilePath.hpp"
#include "TemporaryTestDirectory.hpp"
#include "Win32FileAdapter.hpp"
#include "Win32WindowPlacementAdapter.hpp"
#include "WindowMemory.hpp"
#include "WindowPlacement.hpp"
#include "WindowPlacementCodec.hpp"
#include "WindowPlacementFailure.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdio>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace
{
namespace core = nenenib::core;
namespace adapters = nenenib::adapters::win32;
using nenenib::application::WindowMemory;
using Failure = nenenib::application::WindowPlacementFailure;

constexpr wchar_t folder[] = L"nib-window-files";
constexpr wchar_t profile[] = L"nib-window-files/profile";
constexpr wchar_t recorded[] = L"nib-window-files/profile/window.v1";
constexpr core::WindowPlacement placement{-1700, -8, 1280, 720, 144, true};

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

void clean_folder()
{
    DeleteFileW(recorded);
    RemoveDirectoryW(profile);
    RemoveDirectoryW(folder);
}

core::FilePath path_of(std::string_view text)
{
    auto parsed = core::FilePath::parse(text);
    expect(parsed.has_value(), "the test path is valid");
    return std::move(parsed).value_or(core::FilePath::parse("C:\\invalid").value());
}

void round_trip(const WindowMemory &memory, const char *message)
{
    const auto decoded = adapters::decode_window_memory(adapters::encode_window_memory(memory));
    expect(decoded.has_value() && decoded.value() == memory, message);
}

void rejected(std::string_view bytes, Failure failure, const char *message)
{
    const auto decoded = adapters::decode_window_memory(bytes);
    expect(!decoded && decoded.error() == failure, message);
}

void verify_codec()
{
    round_trip(WindowMemory{true, placement}, "a record with negative coordinates round-trips");
    round_trip(WindowMemory{false, placement}, "not remembering keeps the record");
    round_trip(WindowMemory{true, std::nullopt}, "no record round-trips");
    expect(adapters::encode_window_memory(WindowMemory{}) == "version=1\nrestore=on\nplaced=no\n",
           "the default is written as three lines in LF");
    const auto crlf = adapters::decode_window_memory(
        "\xEF\xBB\xBFversion=1\r\nrestore=off\r\nplaced=yes\r\nx=10\r\ny=20\r\nwidth=800\r\n"
        "height=600\r\ndpi=96\r\nmaximized=no\r\n");
    expect(crlf.has_value() &&
               crlf.value() == WindowMemory{false, core::WindowPlacement{10, 20, 800, 600, 96,
                                                                         false}},
           "CRLF and the BOM are read");
    rejected("version=2\nrestore=on\nplaced=no\n", Failure::unsupported_version,
             "an unknown version is refused");
    rejected("restore=on\nplaced=no\n", Failure::malformed, "a missing version is refused");
    rejected("version=1\nrestore=on\nplaced=no\nx=1\n", Failure::malformed,
             "a coordinate without a record is refused (the keys are closed)");
    rejected("version=1\nrestore=on\nplaced=no\nextra=1\n", Failure::malformed,
             "an unknown key is refused");
    rejected("version=1\nrestore=on\nplaced=yes\nx=1\ny=2\nwidth=800\nheight=600\ndpi=96\n",
             Failure::malformed, "a missing key is refused");
    rejected("version=1\nrestore=yes\nplaced=no\n", Failure::malformed,
             "restore takes on or off");
    rejected("version=1\nrestore=on\nplaced=yes\nx=1\ny=2\nwidth=0\nheight=600\ndpi=96\n"
             "maximized=no\n",
             Failure::malformed, "a zero width is out of range");
    rejected("version=1\nrestore=on\nplaced=yes\nx=+1\ny=2\nwidth=800\nheight=600\ndpi=96\n"
             "maximized=no\n",
             Failure::malformed, "a plus sign is not a number");
    rejected("version=1\nrestore=on\nplaced=yes\nx=1\ny=2\nwidth=800\nheight=600\ndpi=99999\n"
             "maximized=no\n",
             Failure::malformed, "a DPI out of range is refused");
    rejected(std::string(1025, ' '), Failure::too_large, "more than 1 KiB is refused");
}

void verify_adapter(adapters::Win32FileAdapter &files)
{
    adapters::Win32WindowPlacementAdapter windows(files,
                                                  path_of("nib-window-files/profile/window.v1"));
    const auto missing = windows.read();
    expect(missing.has_value() && missing.value() == WindowMemory{},
           "a missing window.v1 reads as remembering with no record");
    expect(windows.write(WindowMemory{true, placement}).has_value(),
           "window.v1 is written (and its folder made)");
    const auto restored = windows.read();
    expect(restored.has_value() && restored.value() == WindowMemory{true, placement},
           "the written record is read back");
    expect(files.write(path_of("nib-window-files/profile/window.v1"), "broken").has_value(),
           "a broken window.v1 is written");
    const auto broken = windows.read();
    expect(!broken && broken.error() == Failure::malformed, "a broken window.v1 is reported");
    adapters::Win32WindowPlacementAdapter unavailable(files,
                                                      std::unexpected(Failure::location_unavailable));
    const auto nowhere = unavailable.read();
    expect(!nowhere && nowhere.error() == Failure::location_unavailable,
           "an unavailable location is distinct from a missing file");
    expect(!unavailable.write(WindowMemory{}).has_value(),
           "an unavailable location cannot be written");
    const auto local = adapters::local_window_placement_path();
    expect(!local.has_value() || local.value().file_name() == "window.v1",
           "the record sits beside the settings as window.v1");
}

int run_tests()
{
    verify_codec();
    clean_folder();
    expect(CreateDirectoryW(folder, nullptr) != 0, "the temporary folder is created");
    adapters::Win32FileAdapter files;
    verify_adapter(files);
    clean_folder();
    std::printf("Window placement adapter: %zu checks, %zu failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
} // namespace

int main()
{
    const auto directory = nenenib::tests::temporary_test_directory(L"window");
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
