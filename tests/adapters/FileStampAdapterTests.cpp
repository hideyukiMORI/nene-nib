// Issue #2327（ADR 0202 の段 2）: 開いているファイルの印を裏で読む本物（Win32FileStampAdapter）を、
// temporary_test_directory（#1103）の中の本物のファイルとワーカー 1 本で測る。答えは保存と開く道の
// file_stamp_at と同じ値で、無いファイルは not_found、止める合図の後は読まない。時刻は読まない。
// 待つのは合図の受け皿（セマフォ）だけで、止まらないときは CTest の制限時間で落ちる。
#include "AutosaveId.hpp"
#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "FileStampAt.hpp"
#include "FileStampBatch.hpp"
#include "FileStampRequest.hpp"
#include "FileStampShelf.hpp"
#include "TemporaryTestDirectory.hpp"
#include "Win32FileStampAdapter.hpp"
#include "Win32Worker.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdio>
#include <semaphore>
#include <stop_token>
#include <string_view>

namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;
namespace adapters = nenenib::adapters::win32;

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

core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

void make_file(const wchar_t *name, std::string_view bytes)
{
    const HANDLE file =
        CreateFileW(name, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(file != INVALID_HANDLE_VALUE, "a sample file is made");
    if (file == INVALID_HANDLE_VALUE)
    {
        return;
    }
    DWORD written = 0;
    static_cast<void>(
        WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr));
    CloseHandle(file);
}

[[nodiscard]] app::FileStampRequest sample_request()
{
    return app::FileStampRequest{
        7,
        {{app::AutosaveId{1}, path_of("stamped.txt")}, {app::AutosaveId{2}, path_of("gone.txt")}}};
}

void verify_on_disk()
{
    const std::stop_source running;
    const auto batch = adapters::file_stamps_on_disk(sample_request(), running.get_token());
    const auto expected = adapters::file_stamp_at(L"stamped.txt");
    expect(batch.ticket == 7 && batch.stamps.size() == 2 && expected.has_value() &&
               batch.stamps.front().first == app::AutosaveId{1} &&
               batch.stamps.front().second.has_value() &&
               batch.stamps.front().second.value() == expected.value() &&
               batch.stamps.front().second.value().size == 5,
           "the answer is the same stamp the save and the open read");
    expect(batch.stamps.size() == 2 && !batch.stamps.back().second.has_value() &&
               batch.stamps.back().second.error() == app::FileFailure::not_found,
           "a missing file answers not_found");
    std::stop_source stopped;
    stopped.request_stop();
    expect(adapters::file_stamps_on_disk(sample_request(), stopped.get_token()).stamps.empty(),
           "after the stop request nothing is read");
}

void verify_on_worker()
{
    adapters::Win32Worker worker;
    adapters::Win32FileStampAdapter stamps(worker);
    std::counting_semaphore<> arrived{0};
    stamps.bind([&arrived] { arrived.release(); });
    stamps.check(sample_request());
    arrived.acquire();
    const auto batches = stamps.collect();
    expect(batches.size() == 1 && batches.front().ticket == 7 &&
               batches.front().stamps.size() == 2 && stamps.collect().empty(),
           "the worker answers the request once and signals");
    adapters::FileStampShelf shelf;
    std::size_t signals = 0;
    shelf.bind([&signals] { ++signals; });
    shelf.deliver(app::FileStampBatch{1, {}});
    shelf.deliver(app::FileStampBatch{2, {}});
    expect(signals == 1 && shelf.take().size() == 2, "the shelf signals once when it fills");
    shelf.close();
    shelf.deliver(app::FileStampBatch{3, {}});
    expect(signals == 1 && shelf.take().empty(), "a closed shelf keeps nothing");
}
} // namespace

int main()
{
    const auto directory = nenenib::tests::temporary_test_directory(L"file-stamp");
    if (!directory.has_value())
    {
        std::fprintf(stderr, "FAIL: the temporary test folder is not made (error %lu)\n",
                     static_cast<unsigned long>(directory.error()));
        return 1;
    }
    make_file(L"stamped.txt", "alpha");
    verify_on_disk();
    verify_on_worker();
    std::printf("File stamp adapter: %zu checks, %zu failures\n", checks(), failures());
    nenenib::tests::remove_temporary_test_directory(directory.value());
    return failures() == 0 ? 0 : 1;
}
