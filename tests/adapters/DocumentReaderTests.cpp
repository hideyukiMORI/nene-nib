// Issue #993（ADR 0159 の決定 2・3・5・6・ADR 0141 の追補 10）: 開く道の読みの本物
// （Win32DocumentReader）を本物のファイルと worker 1 本で測る。64 MiB を超える見本は worker の塊の
// 仕事で読まれ、進み具合が塊ごとに届き、揃った本文の長さと行数が見本と一致する。取消の後は終わりが
// 届かない。64 MiB 以下は呼んだスレッドで揃う。見本は
// temporary_test_directory（#1103）の中に固定の名前で書き、
// 冒頭で前回の残りを消して終わりに消す。上限（1 GiB と復号の 64 MiB）を超える見本は読む前・写す前に
// 断る（ADR 0159 の決定 7）。時刻は読まない（Sleep・時計・タイムアウトの待ちを書かない）。
// 待つのは合図の受け皿（セマフォ）だけで、止まらないときは CTest の制限時間で落ちる。
#include "DocumentByteLimit.hpp"
#include "DocumentReadFinished.hpp"
#include "DocumentReadOutcome.hpp"
#include "DocumentReadProgress.hpp"
#include "DocumentReadRequest.hpp"
#include "DocumentReadThread.hpp"
#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "OutsideDocumentRead.hpp"
#include "TemporaryTestDirectory.hpp"
#include "TextEncoding.hpp"
#include "Win32CodePageAdapter.hpp"
#include "Win32DocumentReader.hpp"
#include "Win32FileAdapter.hpp"
#include "Win32Worker.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <semaphore>
#include <stop_token>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
namespace adapters = nenenib::adapters::win32;
using Arrivals = std::counting_semaphore<>;
using Outcomes = std::vector<app::DocumentReadOutcome>;

constexpr wchar_t large_name[] = L"nib-document-reader-large.txt";
constexpr char large_path[] = "nib-document-reader-large.txt";
constexpr wchar_t small_name[] = L"nib-document-reader-small.txt";
constexpr char small_path[] = "nib-document-reader-small.txt";
constexpr wchar_t grown_name[] = L"nib-document-reader-grown.txt";
constexpr wchar_t moved_name[] = L"nib-document-reader-moved.txt";
constexpr wchar_t held_name[] = L"nib-document-reader-held.txt";
constexpr char held_path[] = "nib-document-reader-held.txt";
constexpr wchar_t oversized_name[] = L"nib-document-reader-oversized.txt";
constexpr char oversized_path[] = "nib-document-reader-oversized.txt";
constexpr wchar_t utf16_name[] = L"nib-document-reader-utf16.txt";
constexpr char utf16_path[] = "nib-document-reader-utf16.txt";
// 64 バイトの固定の行（LF）。65 MiB は 64 MiB の塊 1 つと残りの 1 MiB に分かれる。
constexpr std::string_view sample_line =
    "nib document reader sample line 0123456789 abcdefghijklmnopqrst\n";
constexpr std::size_t large_bytes = std::size_t{65} * 1024 * 1024;
constexpr std::size_t large_lines = large_bytes / 64;

static_assert(sample_line.size() == 64);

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

void write_sample(const wchar_t *name, std::size_t lines)
{
    std::string body;
    body.reserve(lines * sample_line.size());
    for (std::size_t line = 0; line < lines; ++line)
    {
        body.append(sample_line);
    }
    const HANDLE file =
        CreateFileW(name, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(file != INVALID_HANDLE_VALUE, "a sample file is created");
    if (file == INVALID_HANDLE_VALUE)
    {
        return;
    }
    DWORD written = 0;
    expect(WriteFile(file, body.data(), static_cast<DWORD>(body.size()), &written, nullptr) != 0 &&
               written == body.size(),
           "the sample file is written whole");
    CloseHandle(file);
}

[[nodiscard]] bool finished_for(const Outcomes &outcomes, std::uint64_t ticket)
{
    for (const auto &outcome : outcomes)
    {
        const auto *finished = std::get_if<app::DocumentReadFinished>(&outcome);
        if (finished != nullptr && finished->ticket == ticket)
        {
            return true;
        }
    }
    return false;
}

// 合図を待っては collect し、その券の終わりが届くまでためる。
Outcomes until_finished(adapters::Win32DocumentReader &reads, Arrivals &arrived,
                        std::uint64_t ticket)
{
    Outcomes seen;
    while (!finished_for(seen, ticket))
    {
        arrived.acquire();
        for (auto &outcome : reads.collect())
        {
            seen.push_back(std::move(outcome));
        }
    }
    return seen;
}

// worker の列の今の後ろまで流れたことを、自分の仕事の合図で待つ。
void drain(adapters::Win32Worker &worker)
{
    Arrivals reached{0};
    worker.post([&reached](const std::stop_token &) { reached.release(); });
    reached.acquire();
}

void verify_large_on_worker()
{
    adapters::Win32Worker worker;
    adapters::Win32FileAdapter files;
    adapters::Win32CodePageAdapter code_pages;
    adapters::Win32DocumentReader reads(worker, files, code_pages);
    Arrivals arrived{0};
    reads.bind([&arrived] { arrived.release(); });
    const auto asked = reads.request(
        app::DocumentReadRequest{path_of(large_path), 7, core::maximum_document_bytes});
    expect(!asked.has_value(), "a file over 64 MiB is read on the worker");
    const auto seen = until_finished(reads, arrived, 7);
    std::size_t progress = 0;
    std::uint64_t last_read = 0;
    for (const auto &outcome : seen)
    {
        const auto *step = std::get_if<app::DocumentReadProgress>(&outcome);
        if (step != nullptr)
        {
            ++progress;
            expect(step->ticket == 7 && step->total_bytes == large_bytes &&
                       step->read_bytes > last_read,
                   "progress goes forward against the file size");
            last_read = step->read_bytes;
        }
    }
    expect(progress >= 2 && last_read == large_bytes, "each chunk reports progress");
    const auto &finished = std::get<app::DocumentReadFinished>(seen.back());
    expect(finished.document.has_value(), "the large file opens");
    if (finished.document.has_value())
    {
        const auto &document = finished.document.value();
        expect(document.encoding == core::TextEncoding::utf8 &&
                   document.text.size_bytes() == large_bytes &&
                   document.text.line_count() == large_lines + 1,
               "the body has the sample's length and lines");
        // 開いた時点の印（ADR 0202 の決定 1）は塊の読みでも付き、同じファイルの今の印と一致する。
        const auto now = files.stamp(path_of(large_path));
        const auto opened = document.stamp.value_or(app::FileStamp{});
        expect(document.stamp.has_value() && now.has_value() &&
                   opened == now.value_or(app::FileStamp{1, 1}) && opened.size == large_bytes,
               "a worker read carries the stamp of the file it read");
    }
}

void verify_cancelled_on_worker()
{
    adapters::Win32Worker worker;
    adapters::Win32FileAdapter files;
    adapters::Win32CodePageAdapter code_pages;
    adapters::Win32DocumentReader reads(worker, files, code_pages);
    Arrivals arrived{0};
    reads.bind([&arrived] { arrived.release(); });
    const auto asked = reads.request(
        app::DocumentReadRequest{path_of(large_path), 9, core::maximum_document_bytes});
    expect(!asked.has_value(), "the cancelled read starts on the worker");
    reads.cancel(9);
    // 走っていた塊が積み直した次の塊も流れ終わるまで、列の後ろを 2 回待つ。
    drain(worker);
    drain(worker);
    expect(!finished_for(reads.collect(), 9), "a cancelled read never finishes");
    // 取り消した読みはハンドルを手放しているので、同じファイルを書き込みで（共有なしで）開ける。
    const HANDLE writer = CreateFileW(large_name, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(writer != INVALID_HANDLE_VALUE, "a cancelled read releases the file for writing");
    if (writer != INVALID_HANDLE_VALUE)
    {
        CloseHandle(writer);
    }
}

void verify_small_synchronous()
{
    adapters::Win32Worker worker;
    adapters::Win32FileAdapter files;
    adapters::Win32CodePageAdapter code_pages;
    adapters::Win32DocumentReader reads(worker, files, code_pages);
    const auto asked = reads.request(
        app::DocumentReadRequest{path_of(small_path), 3, core::maximum_document_bytes});
    expect(asked.has_value() && std::holds_alternative<app::DocumentReadFinished>(asked.value()),
           "a file of 64 MiB or less is read on the calling thread");
    if (asked.has_value())
    {
        const auto &finished = std::get<app::DocumentReadFinished>(asked.value());
        expect(finished.ticket == 3 && finished.document.has_value() &&
                   finished.document.value().text.line_count() == 4 + 1,
               "the small file opens with its lines");
        const auto now = files.stamp(path_of(small_path));
        const auto opened = finished.document.has_value() ? finished.document.value().stamp
                                                          : std::optional<app::FileStamp>{};
        expect(opened.has_value() && now.has_value() &&
                   opened.value_or(app::FileStamp{}) == now.value_or(app::FileStamp{1, 1}),
               "ADR 0202 decision 1: a synchronous read carries the stamp of the file it read");
    }
    expect(!worker.started(), "a small file does not wake the worker");
    const auto missing = reads.request(app::DocumentReadRequest{
        path_of("nib-document-reader-none.txt"), 4, core::maximum_document_bytes});
    expect(missing.has_value() &&
               !std::get<app::DocumentReadFinished>(missing.value()).document.has_value() &&
               std::get<app::DocumentReadFinished>(missing.value()).document.error() ==
                   app::FileFailure::not_found,
           "a missing file fails on the calling thread");
}

// 外の変更の比べの読み（ADR 0202 の決定 4・#2327）は小さなファイルも worker
// で読み、呼んだスレッドで 答えない。答えは開く読みと同じ本文と印。
void verify_small_on_worker_when_asked()
{
    adapters::Win32Worker worker;
    adapters::Win32FileAdapter files;
    adapters::Win32CodePageAdapter code_pages;
    adapters::Win32DocumentReader reads(worker, files, code_pages);
    Arrivals arrived{0};
    reads.bind([&arrived] { arrived.release(); });
    // ほかの道具が書き込みで開いたままでも読める（共有の読み書き消し・追補 4）。
    const HANDLE writer = CreateFileW(small_name, GENERIC_WRITE,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(writer != INVALID_HANDLE_VALUE, "another tool holds the file open for writing");
    const auto asked = reads.request(app::DocumentReadRequest{
        path_of(small_path), 11, core::outside_compare_bytes, app::DocumentReadThread::worker});
    expect(!asked.has_value(), "a compare read of a small file goes to the worker");
    const auto seen = until_finished(reads, arrived, 11);
    if (writer != INVALID_HANDLE_VALUE)
    {
        CloseHandle(writer);
    }
    const auto &finished = std::get<app::DocumentReadFinished>(seen.back());
    const auto now = files.stamp(path_of(small_path));
    expect(finished.document.has_value() && finished.document.value().text.line_count() == 4 + 1 &&
               now.has_value() &&
               finished.document.value().stamp.value_or(app::FileStamp{}) ==
                   now.value_or(app::FileStamp{1, 1}),
           "the worker read gives the same text and stamp");
}

// 比べの読みは呼んだスレッドでファイルを開かない: 無いファイルも値なしで返り、答えは worker から
// not_found で届く（届かないネットワークの経路で UI のスレッドが待たない・追補 4）。
void verify_outside_never_opens_on_caller()
{
    adapters::Win32Worker worker;
    adapters::Win32FileAdapter files;
    adapters::Win32CodePageAdapter code_pages;
    adapters::Win32DocumentReader reads(worker, files, code_pages);
    Arrivals arrived{0};
    reads.bind([&arrived] { arrived.release(); });
    const auto asked = reads.request(
        app::DocumentReadRequest{path_of("nib-document-reader-none.txt"), 12,
                                 core::outside_compare_bytes, app::DocumentReadThread::worker});
    expect(!asked.has_value(), "a compare read of a missing file is not answered on the caller");
    const auto seen = until_finished(reads, arrived, 12);
    const auto &finished = std::get<app::DocumentReadFinished>(seen.back());
    expect(!finished.document.has_value() &&
               finished.document.error() == app::FileFailure::not_found,
           "the worker answers not_found");
}

// 読んでいる間に外で書き足されたら changed_while_reading（答えを捨てさせる）。読んでいる間の置き
// 換えは断られない（ほかの道具の邪魔をしない）。
void verify_outside_changed_while_reading()
{
    write_sample(grown_name, 2);
    write_sample(moved_name, 3);
    adapters::Win32CodePageAdapter code_pages;
    const app::DocumentReadRequest request{path_of("nib-document-reader-grown.txt"), 13,
                                           core::outside_compare_bytes,
                                           app::DocumentReadThread::worker};
    const auto grown = adapters::outside_document_read(
        request, code_pages,
        []
        {
            const HANDLE appender =
                CreateFileW(grown_name, FILE_APPEND_DATA,
                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            DWORD written = 0;
            static_cast<void>(WriteFile(appender, "more\n", 5, &written, nullptr));
            CloseHandle(appender);
        });
    expect(!grown.document.has_value() &&
               grown.document.error() == app::FileFailure::changed_while_reading,
           "a file appended to while read answers changed_while_reading");
    // 読んでいる間に、ほかの道具が中身を書き直す（CREATE_ALWAYS で切り詰めて書く）・名前を変えて
    // 退ける、のどちらも断られない。古典の置き換え（MoveFileEx の REPLACE_EXISTING で開いている名前
    // へ被せる）は OS が開いているハンドルのある名前を消せないので断る（ADR 0202 の追補 4
    // の限界）。
    bool rewritten = false;
    bool renamed = false;
    const auto kept = adapters::outside_document_read(
        request, code_pages,
        [&rewritten, &renamed]
        {
            const HANDLE writer = CreateFileW(
                grown_name, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            rewritten = writer != INVALID_HANDLE_VALUE;
            if (rewritten)
            {
                DWORD written = 0;
                static_cast<void>(WriteFile(writer, "new\n", 4, &written, nullptr));
                CloseHandle(writer);
            }
            renamed = MoveFileExW(grown_name, moved_name, MOVEFILE_REPLACE_EXISTING) != 0;
        });
    expect(rewritten && renamed, "another tool can rewrite and rename the file while it is read");
    expect(!kept.document.has_value() &&
               kept.document.error() == app::FileFailure::changed_while_reading,
           "a file rewritten while read answers changed_while_reading");
    DeleteFileW(moved_name);
    DeleteFileW(grown_name);
}

// 比べの読みの答え（書き手が居るか）。読めなければ偽。
[[nodiscard]] bool read_with_writer(const app::DocumentReadFinished &finished)
{
    return finished.document.has_value() && finished.document.value().writer_open;
}

// ほかの道具が書き込みで開いたまま（追記のハンドル・メモリーマップ）なら、読めて「書き手が居る」と
// 答える。閉じた後の読みは書き手を言わない（ADR 0202 の追補 4）。
void verify_outside_writer_open()
{
    write_sample(held_name, 2);
    adapters::Win32CodePageAdapter code_pages;
    const app::DocumentReadRequest request{path_of(held_path), 14, core::outside_compare_bytes,
                                           app::DocumentReadThread::worker};
    constexpr DWORD shared = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    const HANDLE appender = CreateFileW(held_name, FILE_APPEND_DATA, shared, nullptr, OPEN_EXISTING,
                                        FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(appender != INVALID_HANDLE_VALUE, "another tool holds the file open to append");
    expect(read_with_writer(adapters::outside_document_read(request, code_pages)),
           "a file held open to append is read and answers that a writer is there");
    CloseHandle(appender);
    const HANDLE mapper = CreateFileW(held_name, GENERIC_READ | GENERIC_WRITE, shared, nullptr,
                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    const HANDLE mapping = CreateFileMappingW(mapper, nullptr, PAGE_READWRITE, 0, 0, nullptr);
    void *view = mapping == nullptr ? nullptr : MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
    expect(view != nullptr, "another tool maps the file for writing");
    expect(read_with_writer(adapters::outside_document_read(request, code_pages)),
           "a file mapped for writing answers that a writer is there");
    if (view != nullptr)
    {
        UnmapViewOfFile(view);
    }
    if (mapping != nullptr)
    {
        CloseHandle(mapping);
    }
    CloseHandle(mapper);
    const auto alone = adapters::outside_document_read(request, code_pages);
    expect(alone.document.has_value() && !read_with_writer(alone),
           "after the writer closes the read names no writer");
    DeleteFileW(held_name);
}

// 開く上限（1 GiB）を 1 バイト超えるファイルは、読む前に呼んだスレッドで too_large になる（ADR 0159
// の決定 7）。見本は大きさだけを伸ばしたファイル（中身は書かない）。
void verify_past_open_limit()
{
    const HANDLE file = CreateFileW(oversized_name, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(file != INVALID_HANDLE_VALUE, "the oversized sample is created");
    if (file == INVALID_HANDLE_VALUE)
    {
        return;
    }
    LARGE_INTEGER size{};
    size.QuadPart = static_cast<LONGLONG>(core::maximum_document_bytes) + 1;
    expect(SetFilePointerEx(file, size, nullptr, FILE_BEGIN) != 0 && SetEndOfFile(file) != 0,
           "the oversized sample is one byte past 1 GiB");
    CloseHandle(file);
    adapters::Win32Worker worker;
    adapters::Win32FileAdapter files;
    adapters::Win32CodePageAdapter code_pages;
    adapters::Win32DocumentReader reads(worker, files, code_pages);
    const auto asked = reads.request(
        app::DocumentReadRequest{path_of(oversized_path), 5, core::maximum_document_bytes});
    expect(asked.has_value() &&
               !std::get<app::DocumentReadFinished>(asked.value()).document.has_value() &&
               std::get<app::DocumentReadFinished>(asked.value()).document.error() ==
                   app::FileFailure::too_large,
           "a file one byte past 1 GiB is too_large before it is read");
    expect(!worker.started(), "a file past the open limit does not wake the worker");
    expect(DeleteFileW(oversized_name) != 0, "the oversized sample is removed");
}

// 64 MiB を超える UTF-16 は worker で読み終えてから、写す前に too_large_to_decode になる（決定 7・
// L-3）。
void verify_utf16_past_decoded_limit()
{
    std::string body("\xFF\xFE", 2);
    body.append(large_bytes, 'A');
    const HANDLE file = CreateFileW(utf16_name, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(file != INVALID_HANDLE_VALUE, "the UTF-16 sample is created");
    if (file == INVALID_HANDLE_VALUE)
    {
        return;
    }
    DWORD written = 0;
    expect(WriteFile(file, body.data(), static_cast<DWORD>(body.size()), &written, nullptr) != 0 &&
               written == body.size(),
           "the UTF-16 sample is written whole");
    CloseHandle(file);
    adapters::Win32Worker worker;
    adapters::Win32FileAdapter files;
    adapters::Win32CodePageAdapter code_pages;
    adapters::Win32DocumentReader reads(worker, files, code_pages);
    Arrivals arrived{0};
    reads.bind([&arrived] { arrived.release(); });
    const auto asked = reads.request(
        app::DocumentReadRequest{path_of(utf16_path), 6, core::maximum_document_bytes});
    expect(!asked.has_value(), "a UTF-16 file over 64 MiB is read on the worker");
    bool refused = false;
    for (const auto &outcome : until_finished(reads, arrived, 6))
    {
        const auto *finished = std::get_if<app::DocumentReadFinished>(&outcome);
        refused = refused || (finished != nullptr && !finished->document.has_value() &&
                              finished->document.error() == app::FileFailure::too_large_to_decode);
    }
    expect(refused, "a UTF-16 file over 64 MiB is too_large_to_decode");
    expect(DeleteFileW(utf16_name) != 0, "the UTF-16 sample is removed");
}
// ディスクのファイルでない名前（装置の NUL と名前付きパイプ）は、読まずに unreadable になる
// （#1869 の段 L1 の再レビュー N2）。同期の上限を 0 にした読みでも worker に回さない。
void verify_devices_refused()
{
    adapters::Win32Worker worker;
    adapters::Win32FileAdapter files;
    adapters::Win32CodePageAdapter code_pages;
    adapters::Win32DocumentReader reads(worker, files, code_pages, 0, std::size_t{1} << 20U);
    const auto refused = [&](std::string_view name, std::uint64_t ticket)
    {
        const auto asked = reads.request(
            app::DocumentReadRequest{path_of(name), ticket, core::maximum_document_bytes});
        const auto *finished =
            asked.has_value() ? std::get_if<app::DocumentReadFinished>(&asked.value()) : nullptr;
        return finished != nullptr && !finished->document.has_value() &&
               finished->document.error() == app::FileFailure::unreadable;
    };
    expect(files.read(path_of("\\\\.\\NUL"), 16).error() == app::FileFailure::unreadable,
           "the NUL device is not read as a file");
    expect(refused("\\\\.\\NUL", 7), "opening the NUL device fails as unreadable");
    // 名前はプロセスごと（同じ機械のほかの試験と重ならない）。
    const std::string pipe_path =
        "\\\\.\\pipe\\nib-document-reader-" + std::to_string(GetCurrentProcessId());
    const std::wstring pipe_name(pipe_path.begin(), pipe_path.end());
    const HANDLE pipe = CreateNamedPipeW(pipe_name.c_str(), PIPE_ACCESS_DUPLEX,
                                         PIPE_TYPE_BYTE | PIPE_WAIT, 1, 64, 64, 0, nullptr);
    expect(pipe != INVALID_HANDLE_VALUE, "the named pipe is made");
    expect(refused(pipe_path, 8), "opening a named pipe fails as unreadable");
    if (pipe != INVALID_HANDLE_VALUE)
    {
        CloseHandle(pipe);
    }
    expect(!worker.started(), "a device never reaches the worker");
}

int run_tests()
{
    DeleteFileW(large_name);
    DeleteFileW(small_name);
    DeleteFileW(oversized_name);
    DeleteFileW(utf16_name);
    write_sample(large_name, large_lines);
    write_sample(small_name, 4);
    verify_small_synchronous();
    verify_small_on_worker_when_asked();
    verify_outside_never_opens_on_caller();
    verify_outside_changed_while_reading();
    verify_outside_writer_open();
    verify_large_on_worker();
    verify_cancelled_on_worker();
    verify_past_open_limit();
    verify_utf16_past_decoded_limit();
    verify_devices_refused();
    expect(DeleteFileW(large_name) != 0 && DeleteFileW(small_name) != 0,
           "the sample files are removed");
    std::printf("Document reader adapter: %zu checks, %zu failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
} // namespace

int main()
{
    const auto directory = nenenib::tests::temporary_test_directory(L"document-reader");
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
