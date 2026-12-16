// Issue #1020（親 #994）: 言語サーバーの adapter（Win32LanguageServer）を、本物の子プロセス・
// 名前つきパイプ・Job Object と替え玉のサーバー nib_fake_language_server で通す（ADR 0160 の決定
// 2・6・9・ADR 0126）。替え玉の経路は CTest が第 1 引数で渡す。時刻は読まない（Sleep・時計・
// 制限時間つきの待ちを書かない）。試験のスレッドが pump の代わりに waitable_handles を
// WaitForMultipleObjects で待ち、立った handle を completed に返して collect する。
// 止まらないときは CTest の制限時間で落ちる。
#include "AnswerWaitFailure.hpp"
#include "FilePath.hpp"
#include "LanguageServerEvent.hpp"
#include "LanguageServerSlot.hpp"
#include "ServerCommandLine.hpp"
#include "ServerEvent.hpp"
#include "ServerFailure.hpp"
#include "ServerLaunch.hpp"
#include "Win32LanguageServer.hpp"

#include <windows.h>

#include <tlhelp32.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace
{
namespace core = nenenib::core;
namespace adapters = nenenib::adapters::win32;
namespace application = nenenib::application;
using nenenib::application::LanguageServerEvent;
using nenenib::application::LanguageServerSlot;
using nenenib::application::ServerErrorOutput;
using nenenib::application::ServerEvent;
using nenenib::application::ServerExited;
using nenenib::application::ServerFailed;
using nenenib::application::ServerFailure;
using nenenib::application::ServerLaunch;
using nenenib::application::ServerMessage;
using nenenib::application::ServerStarted;
using Events = std::vector<ServerEvent>;
using Arguments = std::vector<std::string>;
using Finished = std::function<bool(const Events &)>;

constexpr std::size_t small_read = 4096;
constexpr LanguageServerSlot first = LanguageServerSlot::first;
constexpr LanguageServerSlot second = LanguageServerSlot::second;
constexpr std::size_t echoed_bytes = 70000;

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

std::string &fake_server()
{
    static std::string path;
    return path;
}

core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

ServerLaunch launch_of(Arguments arguments)
{
    return ServerLaunch{path_of(fake_server()), std::move(arguments), path_of(".")};
}

// 席を外した出来事の列（1 席だけの試験が読む形）。
Events events_of(const std::vector<LanguageServerEvent> &slotted)
{
    Events events;
    for (const auto &item : slotted)
    {
        events.push_back(item.event);
    }
    return events;
}

template <typename Event> std::size_t count_of(const Events &events)
{
    std::size_t count = 0;
    for (const auto &event : events)
    {
        count += std::holds_alternative<Event>(event) ? 1 : 0;
    }
    return count;
}

std::vector<std::string> bodies(const Events &events)
{
    std::vector<std::string> found;
    for (const auto &event : events)
    {
        if (std::holds_alternative<ServerMessage>(event))
        {
            found.push_back(std::get<ServerMessage>(event).body);
        }
    }
    return found;
}

std::optional<std::int32_t> exit_code(const Events &events)
{
    for (const auto &event : events)
    {
        if (std::holds_alternative<ServerExited>(event))
        {
            return std::get<ServerExited>(event).code;
        }
    }
    return std::nullopt;
}

bool failed_with(const Events &events, ServerFailure failure)
{
    for (const auto &event : events)
    {
        if (std::holds_alternative<ServerFailed>(event) &&
            std::get<ServerFailed>(event).failure == failure)
        {
            return true;
        }
    }
    return false;
}

// 1 つの handle が立つまで待って adapter に返す。待つものが無ければ false。
bool pump_once(adapters::Win32LanguageServer &server)
{
    const auto span = server.waitable_handles();
    const std::vector<HANDLE> handles(span.begin(), span.end());
    if (handles.empty())
    {
        return false;
    }
    const DWORD signaled =
        WaitForMultipleObjects(static_cast<DWORD>(handles.size()), handles.data(), FALSE, INFINITE);
    const DWORD index = signaled - WAIT_OBJECT_0;
    if (index >= handles.size())
    {
        expect(false, "the waitable handles can be waited on");
        return false;
    }
    server.completed(handles[index]);
    return true;
}

// 出来事を集めながら、finished が満たされるか待つものが無くなるまで pump を回す。
Events pump_until(adapters::Win32LanguageServer &server, const Finished &finished)
{
    Events events = events_of(server.collect());
    while (!finished(events) && pump_once(server))
    {
        for (auto &event : events_of(server.collect()))
        {
            events.push_back(std::move(event));
        }
    }
    return events;
}

// 席 slot の本文が 1 つ届くまで pump を回し、集めた出来事（席つき）を返す。
std::vector<LanguageServerEvent> pump_until_slot(adapters::Win32LanguageServer &server,
                                                 LanguageServerSlot slot)
{
    std::vector<LanguageServerEvent> events;
    const auto arrived = [&events, slot]
    {
        return std::ranges::any_of(
            events, [slot](const LanguageServerEvent &event)
            { return event.slot == slot && std::holds_alternative<ServerMessage>(event.event); });
    };
    while (!arrived() && pump_once(server))
    {
        for (auto &event : server.collect())
        {
            events.push_back(std::move(event));
        }
    }
    return events;
}

// 席 slot が出した本文（届いた順）。
std::vector<std::string> bodies_from(const std::vector<LanguageServerEvent> &events,
                                     LanguageServerSlot slot)
{
    std::vector<std::string> found;
    for (const auto &event : events)
    {
        if (event.slot == slot && std::holds_alternative<ServerMessage>(event.event))
        {
            found.push_back(std::get<ServerMessage>(event.event).body);
        }
    }
    return found;
}

// 退く子を含めて待つものが無くなるまで pump を回し、出来事は捨てる。
void pump_all(adapters::Win32LanguageServer &server)
{
    while (pump_once(server))
    {
        static_cast<void>(events_of(server.collect()));
    }
}

// 子が終わっている（終わるまで待つ。止まらなければ CTest の制限時間で落ちる）。
bool ended(HANDLE child)
{
    return child != nullptr && WaitForSingleObject(child, INFINITE) == WAIT_OBJECT_0;
}

// 子がまだ走っている（待たずに見る）。
bool running(HANDLE child)
{
    return child != nullptr && WaitForSingleObject(child, 0) == WAIT_TIMEOUT;
}

Finished messages(std::size_t count)
{
    return [count](const Events &events) { return bodies(events).size() >= count; };
}

bool exited(const Events &events)
{
    return exit_code(events).has_value();
}

bool any_failure(const Events &events)
{
    return count_of<ServerFailed>(events) > 0;
}

bool fake_child(const PROCESSENTRY32W &entry)
{
    return entry.th32ParentProcessID == GetCurrentProcessId() &&
           CompareStringOrdinal(static_cast<const wchar_t *>(entry.szExeFile), -1,
                                L"nib_fake_language_server.exe", -1, TRUE) == CSTR_EQUAL;
}

// まだ走っている子なら、終わりを待てる handle。終わった子と開けない子は nullptr。
HANDLE open_running(DWORD process_id)
{
    const HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, process_id);
    if (process != nullptr && WaitForSingleObject(process, 0) == WAIT_OBJECT_0)
    {
        CloseHandle(process);
        return nullptr;
    }
    return process;
}

// 試験のプロセスが起こした替え玉の子のうち走っているものを 1 つ、終わりを待てる形で開く。
HANDLE open_fake_child()
{
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    HANDLE found = nullptr;
    for (BOOL more = Process32FirstW(snapshot, &entry); more != 0 && found == nullptr;
         more = Process32NextW(snapshot, &entry))
    {
        found = fake_child(entry) ? open_running(entry.th32ProcessID) : nullptr;
    }
    CloseHandle(snapshot);
    return found;
}

void verify_lifecycle()
{
    std::size_t arrivals = 0;
    adapters::Win32LanguageServer server([&arrivals] { ++arrivals; });
    expect(server.start(first, launch_of({})).has_value(), "the fake server starts");
    expect(arrivals == 1, "the start is signalled once");
    auto events = events_of(server.collect());
    expect(count_of<ServerStarted>(events) == 1, "the start is one ServerStarted");
    expect(!server.waitable_handles().empty(),
           "a started server has a read and the process to wait on");
    server.send(first, R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})");
    events = pump_until(server, messages(1));
    const auto answer = bodies(events);
    expect(answer.size() == 1 && answer.front().find(R"("id":1,)") != std::string::npos &&
               answer.front().find(R"("positionEncoding":"utf-8")") != std::string::npos,
           "initialize is answered with the same id and the capabilities");
    server.send(first, R"({"jsonrpc":"2.0","method":"initialized","params":{}})");
    server.send(first, R"({"jsonrpc":"2.0","id":2,"method":"shutdown"})");
    events = pump_until(server, messages(1));
    expect(bodies(events).size() == 1 &&
               bodies(events).front() == R"({"jsonrpc":"2.0","id":2,"result":null})",
           "initialized is silent and shutdown is answered with result null");
    server.send(first, R"({"jsonrpc":"2.0","method":"exit"})");
    events = pump_until(server, exited);
    expect(exit_code(events) == std::optional<std::int32_t>{0}, "exit ends the server with code 0");
    expect(server.waitable_handles().empty(), "an exited server has nothing to wait on");
    expect(arrivals >= 4, "each batch of events is signalled");
}

void verify_echo_across_reads()
{
    adapters::Win32LanguageServer server([] {}, small_read);
    expect(server.start(first, launch_of({"--echo"})).has_value(), "the echo server starts");
    const std::string body = R"({"text":")" + std::string(echoed_bytes, 'a') + R"("})";
    server.send(first, body);
    const auto events = pump_until(server, messages(1));
    expect(bodies(events) == std::vector<std::string>{body},
           "a body larger than one read and the pipe buffer comes back as one message");
    static_cast<void>(server.stop(first));
}

void verify_two_messages_in_one_write()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--echo", "--double"})).has_value(),
           "the doubling echo server starts");
    server.send(first, "first");
    const auto events = pump_until(server, messages(2));
    expect(bodies(events) == std::vector<std::string>{"first", "first"},
           "two frames in one write are two messages");
    static_cast<void>(server.stop(first));
}

void verify_crash()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--die-after", "2"})).has_value(),
           "the dying server starts");
    server.send(first, R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})");
    server.send(first, R"({"jsonrpc":"2.0","method":"initialized","params":{}})");
    const auto events = pump_until(server, exited);
    expect(bodies(events).size() == 1, "the answer before the crash is delivered");
    expect(exit_code(events) == std::optional<std::int32_t>{3},
           "the crash is ServerExited with the code 3");
    server.send(first, R"({"jsonrpc":"2.0","method":"exit"})");
    expect(failed_with(events_of(server.collect()), ServerFailure::write_failed),
           "a send after the exit is write_failed");
    expect(server.waitable_handles().empty(), "the crashed server has nothing to wait on");
}

void verify_not_found()
{
    std::size_t arrivals = 0;
    adapters::Win32LanguageServer server([&arrivals] { ++arrivals; });
    const auto started = server.start(
        first, ServerLaunch{path_of(fake_server() + ".missing.exe"), {}, path_of(".")});
    expect(!started.has_value() && started.error() == ServerFailure::not_found,
           "a missing absolute executable is not_found");
    expect(arrivals == 0 && events_of(server.collect()).empty(), "a failed start has no events");
    expect(server.waitable_handles().empty(), "a failed start has nothing to wait on");
    server.send(first, "{}");
    expect(failed_with(events_of(server.collect()), ServerFailure::write_failed),
           "a send without a server is write_failed");
}

// 作業フォルダ（ビルドの置き場）には替え玉があるが、相対の経路は解決しない（ADR 0160 の追補）。
// 失敗は not_absolute で、見つからない（not_found）と分ける（2026-11-20 の追補）。
void verify_relative_is_not_found()
{
    adapters::Win32LanguageServer server([] {});
    const auto started = server.start(
        first, ServerLaunch{path_of("nib_fake_language_server.exe"), {}, path_of(".")});
    expect(!started.has_value() && started.error() == ServerFailure::not_absolute,
           "a relative executable is not_absolute even when it exists in the working folder");
    expect(server.waitable_handles().empty(), "a relative start has nothing to wait on");
}

// `.cmd` / `.bat` は cmd.exe を挟むので、在るかを見ずに起こさず断る（ADR 0160 の 2026-11-20 の
// 追補）。拡張子の大小と末尾の点・空白は問わない（末尾の点と空白は Win32 の正規化で落ちて
// cmd.exe が起きるので、落とした綴りで断る・#1907 のレビュー M1）。
void verify_batch_script_refused()
{
    for (const std::string_view name :
         {R"(C:\npm\server.cmd)", R"(C:\tools\SERVER.BAT)", R"(C:\npm\server.cmd.)",
          R"(C:\tools\SERVER.BAT )", R"(C:\npm\T.CmD .. )"})
    {
        adapters::Win32LanguageServer server([] {});
        const auto started = server.start(first, ServerLaunch{path_of(name), {}, path_of(".")});
        expect(!started.has_value() && started.error() == ServerFailure::script_refused,
               "a .cmd or .bat command is refused before it starts");
        expect(server.waitable_handles().empty(), "a refused script has nothing to wait on");
    }
}

void verify_too_long()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--big", "17000000"})).has_value(),
           "the big server starts");
    const auto events = pump_until(server, any_failure);
    expect(failed_with(events, ServerFailure::message_too_long),
           "a 17 MB body is message_too_long");
    expect(bodies(events).empty(), "the too long body is not delivered");
    const HANDLE child = open_fake_child();
    expect(running(child), "the blocked fake server is still running");
    static_cast<void>(server.stop(first));
    pump_all(server);
    expect(ended(child),
           "closing the pipes ends a blocked writer and the retired child is collected");
    CloseHandle(child);
}

// 空行の来ない見出しが 8 KiB を超えたら header_too_long（ADR 0160 の決定 3・#1022）。本文は
// 届かず、以後は読まない。
void verify_header_too_long()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--endless-header", "9000"})).has_value(),
           "the endless header server starts");
    const auto events = pump_until(server, any_failure);
    expect(failed_with(events, ServerFailure::header_too_long),
           "a header over 8 KiB without its blank line is header_too_long");
    expect(bodies(events).empty(), "nothing is delivered from the endless header");
    static_cast<void>(server.stop(first));
}

// stop は止まらない子を待たずに戻り、expire_retired が Job Object ごと殺す（ADR 0160 の追補）。
void verify_stop_does_not_wait()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--hang"})).has_value(), "the lingering server starts");
    const HANDLE child = open_fake_child();
    expect(running(child), "the lingering server is running");
    static_cast<void>(server.stop(first));
    expect(running(child) && server.waitable_handles().size() == 1,
           "stop returns at once and the retired child stays on the wait list");
    expect(events_of(server.collect()).empty(), "stop discards the events collected so far");
    server.expire_retired();
    expect(ended(child), "expire_retired leaves no child behind");
    expect(server.waitable_handles().empty(), "nothing is left to wait on after expire_retired");
    CloseHandle(child);
}

// 標準入力を読まない子へ 1 MiB を送り、書きが出ている間に stop しても止まらない。
void verify_stop_cancels_a_pending_write()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--deaf"})).has_value(), "the deaf server starts");
    const HANDLE child = open_fake_child();
    server.send(first, std::string(std::size_t{1} << 20U, 'w'));
    expect(server.waitable_handles().size() == 4,
           "the large write is pending beside the two reads and the process");
    static_cast<void>(server.stop(first));
    expect(running(child), "stop returns with the pending write cancelled");
    server.expire_retired();
    expect(ended(child), "the deaf child is not left behind");
    CloseHandle(child);
}

// 退く子は 8 本まで。9 本目を退かせると最も古い退く子を Job Object ごと殺す（#1916 のレビュー
// R4）。4 席が起きていても、待ちの配列は 4×4＋8 を超えない（標準エラーの読みは 2026-11-22
// の追補）。
void verify_retired_limit()
{
    constexpr std::size_t limit = adapters::language_server_retired_limit;
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--hang"})).has_value(),
           "the oldest lingering server starts");
    const HANDLE oldest = open_fake_child();
    static_cast<void>(server.stop(first));
    for (std::size_t round = 1; round < limit; ++round)
    {
        expect(server.start(first, launch_of({"--hang"})).has_value(), "a lingering server starts");
        static_cast<void>(server.stop(first));
    }
    expect(running(oldest) && server.waitable_handles().size() == limit,
           "eight retired children are kept on the wait list");
    expect(server.start(first, launch_of({"--hang"})).has_value(), "the ninth server starts");
    static_cast<void>(server.stop(first));
    expect(ended(oldest) && server.waitable_handles().size() == limit,
           "the ninth retired child ends the oldest one");
    for (const LanguageServerSlot slot : application::language_server_slots)
    {
        expect(server.start(slot, launch_of({"--hang"})).has_value(), "every slot starts");
    }
    expect(server.waitable_handles().size() <=
               (application::language_server_slot_limit * 4) + limit,
           "four running slots and eight retired children fit in the wait list");
    for (const LanguageServerSlot slot : application::language_server_slots)
    {
        static_cast<void>(server.stop(slot));
    }
    server.expire_retired();
    expect(server.waitable_handles().empty(), "expire_retired leaves nothing to wait on");
    CloseHandle(oldest);
}

// 2 つの席に替え玉を 1 本ずつ同時に起こす（2026-11-20 の追補・LSP 段 S2）。本文は送った席の子だけが
// 返し、出来事は出した席を添えて届く。片方を止めてももう片方は答え続け、止めた席からは何も
// 届かない。
void verify_two_slots()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--echo"})).has_value() &&
               server.start(second, launch_of({"--echo"})).has_value(),
           "two fake servers start in two slots");
    expect(server.waitable_handles().size() == 6,
           "the pump waits on the output read, the error read and the process per running slot");
    server.send(first, "to-first");
    server.send(second, "to-second");
    auto slotted = pump_until_slot(server, first);
    if (bodies_from(slotted, second).empty())
    {
        std::ranges::move(pump_until_slot(server, second), std::back_inserter(slotted));
    }
    expect(bodies_from(slotted, first) == std::vector<std::string>{"to-first"} &&
               bodies_from(slotted, second) == std::vector<std::string>{"to-second"},
           "each body comes back from the slot it was sent to");
    server.send(second, "kept");
    server.send(first, "dropped");
    static_cast<void>(pump_until_slot(server, second));
    static_cast<void>(server.stop(first));
    server.send(second, "after");
    const auto rest = events_of(pump_until_slot(server, second));
    expect(bodies(rest) == std::vector<std::string>{"after"},
           "the other slot keeps answering after one slot stops and nothing comes from the stopped "
           "one");
    static_cast<void>(server.stop(second));
    pump_all(server);
    expect(server.waitable_handles().empty(), "both stopped slots are cleaned up");
}

void verify_restart()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--echo"})).has_value(), "the first server starts");
    const HANDLE replaced = open_fake_child();
    expect(server.start(first, launch_of({"--echo"})).has_value(),
           "a second start replaces the first");
    server.send(first, "again");
    const auto events = pump_until(server, messages(1));
    expect(count_of<ServerStarted>(events) == 1 &&
               bodies(events) == std::vector<std::string>{"again"},
           "the replaced server answers once and the first start event is discarded");
    expect(ended(replaced), "the first server ends on its own after its pipes close");
    CloseHandle(replaced);
}

void verify_command_line()
{
    expect(adapters::server_command_line(L"C:\\a b\\s.exe", {"--x", "two words", R"(q"uote)",
                                                             R"(dir\)", R"(end dir\)", ""}) ==
               LR"("C:\a b\s.exe" --x "two words" "q\"uote" dir\ "end dir\\" "")",
           "arguments are quoted the way CommandLineToArgvW reads them back");
    const auto broken = adapters::server_command_line(L"C:\\s.exe", {"ok", "\xff"});
    expect(!broken.has_value() && broken.error() == ServerFailure::cannot_start,
           "an argument that is not UTF-8 is cannot_start");
}
// 合図を結ぶ前（合成ルートでは窓の前・controller の構築の中の start）に溜まった出来事は、bind が
// 1 回知らせる（#994 の独立レビュー R1-1）。溜まりが空なら bind は知らせない。
void verify_bind_after_start()
{
    adapters::Win32LanguageServer server({});
    expect(server.start(first, launch_of({})).has_value(),
           "the fake server starts before the signal");
    std::size_t arrivals = 0;
    server.bind([&arrivals] { ++arrivals; });
    expect(arrivals == 1, "binding after a pending ServerStarted signals once");
    expect(count_of<ServerStarted>(events_of(server.collect())) == 1,
           "the pending start is collected");
    server.bind([&arrivals] { ++arrivals; });
    expect(arrivals == 1, "binding with nothing pending does not signal");
    static_cast<void>(server.stop(first));
}

// 席が出した標準エラーの塊を繋いだもの。
std::string error_output(const Events &events)
{
    std::string joined;
    for (const auto &event : events)
    {
        if (std::holds_alternative<ServerErrorOutput>(event))
        {
            joined += std::get<ServerErrorOutput>(event).bytes;
        }
    }
    return joined;
}

// 標準エラーは 3 本目のパイプで読み、合図を出さずに次の出来事と一緒に届く（#1942・ADR 0160 の
// 2026-11-22 の追補）。子が終わるときは終わる前に書かれた分を ServerExited の前に渡す。
void verify_error_output()
{
    std::size_t arrivals = 0;
    adapters::Win32LanguageServer server([&arrivals] { ++arrivals; });
    expect(server.start(first, launch_of({"--stderr", "fake stderr line"})).has_value(),
           "the server writing to stderr starts");
    static_cast<void>(server.collect());
    arrivals = 0;
    expect(server.waitable_handles().size() == 3,
           "a started server waits on its output read, its error read and its process");
    server.send(first, R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})");
    Events events;
    while ((error_output(events).find('\n') == std::string::npos || bodies(events).empty()) &&
           pump_once(server))
    {
        for (auto &event : events_of(server.collect()))
        {
            events.push_back(std::move(event));
        }
    }
    expect(error_output(events) == "fake stderr line\n" && bodies(events).size() == 1,
           "the stderr line and the answer both arrive");
    expect(arrivals == 1, "only the answer signals and the stderr output rides along");
    static_cast<void>(server.stop(first));
    pump_all(server);

    adapters::Win32LanguageServer dying([] {});
    expect(
        dying.start(first, launch_of({"--stderr", "last words", "--die-after", "1"})).has_value(),
        "the dying server writing to stderr starts");
    dying.send(first, R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})");
    const auto ended = pump_until(dying, exited);
    const auto exit_at =
        std::ranges::find_if(ended, [](const ServerEvent &event)
                             { return std::holds_alternative<ServerExited>(event); });
    expect(error_output(Events(ended.begin(), exit_at)) == "last words\n",
           "what the server wrote to stderr arrives before ServerExited");
}

// 席 slot の標準エラーの塊のバイトの和。
std::size_t error_bytes(const std::vector<LanguageServerEvent> &events, LanguageServerSlot slot)
{
    std::size_t total = 0;
    for (const auto &event : events)
    {
        if (event.slot == slot && std::holds_alternative<ServerErrorOutput>(event.event))
        {
            total += std::get<ServerErrorOutput>(event.event).bytes.size();
        }
    }
    return total;
}

// 2 席が交互に標準エラーだけを書いても、列は席ごとに上限までしか伸びない（#1950 のレビュー R1）。
void verify_error_queue_bound()
{
    constexpr std::size_t limit = adapters::language_server_error_queue_bytes;
    constexpr std::size_t rounds = 600;
    std::vector<LanguageServerEvent> events;
    for (std::size_t round = 0; round < rounds; ++round)
    {
        adapters::queue_error_output(events, first, std::string(1024, 'a'));
        adapters::queue_error_output(events, second, std::string(1024, 'b'));
    }
    expect(events.size() == 2 && error_bytes(events, first) == limit &&
               error_bytes(events, second) == limit,
           "two slots writing stderr in turn keep one chunk each within the limit");
    events.push_back(LanguageServerEvent{.slot = first, .event = ServerMessage{"body"}});
    adapters::queue_error_output(events, first, std::string(limit, 'c'));
    const bool latest =
        !events.empty() && events.back().slot == first &&
        std::holds_alternative<ServerErrorOutput>(events.back().event) &&
        std::get<ServerErrorOutput>(events.back().event).bytes == std::string(limit, 'c');
    expect(events.size() == 3 && error_bytes(events, first) == limit && latest &&
               std::holds_alternative<ServerMessage>(events.at(1).event),
           "the limit spans the slot's chunks, the oldest bytes go first and the order with the "
           "body is kept");
    adapters::queue_error_output(events, second, "");
    expect(events.size() == 3, "empty bytes queue nothing");
}

// 止める前に書かれた標準エラーは、collect されていなくても stop が返す（#1950 のレビュー M1）。
// 標準入力を読まず本文も書かない子なので、最初に立つ handle は標準エラーの読み。
void verify_stop_returns_unread_error_output()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--deaf", "--stderr", "cannot read config"})).has_value(),
           "the deaf server writing to stderr starts");
    expect(pump_once(server), "the stderr read completes");
    const auto unread = server.stop(first);
    expect(error_output(unread) == "cannot read config\n" && count_of<ServerStarted>(unread) == 1,
           "stop hands back the uncollected start and stderr of the slot");
    expect(events_of(server.collect()).empty(), "nothing of the stopped slot is left to collect");
    server.expire_retired();
}

// 合図を出した後に collect せずに全部の席を止めると印が戻り、次の start の合図が 1 回出る
// （#1950 のレビュー R4・stop の印を戻す行を守る）。
void verify_stop_resets_the_signal()
{
    std::size_t arrivals = 0;
    adapters::Win32LanguageServer server([&arrivals] { ++arrivals; });
    expect(server.start(first, launch_of({"--hang"})).has_value() && arrivals == 1,
           "the first start is signalled");
    static_cast<void>(server.stop(first));
    arrivals = 0;
    expect(server.start(first, launch_of({"--hang"})).has_value() && arrivals == 1,
           "after stopping without a collect the next start is signalled once");
    static_cast<void>(server.stop(first));
    server.expire_retired();
}

// --progress の 3 通は本文として届く（#1942）。controller が create に答え、`$/progress` と
// logMessage を読む。
void verify_progress_messages()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--progress"})).has_value(),
           "the progress server starts");
    server.send(first, R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})");
    const auto answers = bodies(pump_until(server, messages(4)));
    expect(answers.size() == 4 &&
               answers.at(1).find("window/workDoneProgress/create") != std::string::npos &&
               answers.at(2).find(R"("method":"$/progress")") != std::string::npos &&
               answers.at(3).find("window/logMessage") != std::string::npos,
           "initialize is followed by the create request, a begin and a log message");
    static_cast<void>(server.stop(first));
}

// 替え玉に method の要求を 1 つ送り、届いた答えの本文（#1825・ADR 0190 の決定 11）。
std::string answer_to(Arguments arguments, std::string_view method)
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of(std::move(arguments))).has_value(),
           "the answering fake server starts");
    server.send(first, R"({"jsonrpc":"2.0","id":7,"method":")" + std::string(method) +
                           R"(","params":{}})");
    const auto answers = bodies(pump_until(server, messages(1)));
    static_cast<void>(server.stop(first));
    return answers.size() == 1 ? answers.front() : std::string{};
}

bool has_text(std::string_view body, std::string_view part)
{
    return body.find(part) != std::string_view::npos;
}

void verify_capabilities_answer()
{
    const auto body = answer_to({}, "initialize");
    expect(has_text(body, R"("completionProvider":{"triggerCharacters":["."]})") &&
               has_text(body, R"("hoverProvider":true)") &&
               has_text(body, R"("definitionProvider":true)"),
           "initialize is answered with completion, hover and definition providers");
    expect(answer_to({}, "textDocument/hover") == R"({"jsonrpc":"2.0","id":7,"result":null})",
           "a request without its answer argument is answered with null");
}

void verify_completion_answer()
{
    const auto body = answer_to({"--completion", "3"}, "textDocument/completion");
    expect(has_text(body, R"("id":7,"result":{"isIncomplete":false,"items":[)") &&
               has_text(body, R"({"label":"fake2"}]})") && !has_text(body, "fake3"),
           "--completion 3 answers a CompletionList of three items");
    const auto snippet = answer_to({"--snippet"}, "textDocument/completion");
    expect(has_text(snippet,
                    R"("insertTextFormat":2,"insertText":"fakecall(${1:int a}, ${2:int b})$0")"),
           "--snippet answers one snippet item (#2258)");
    const auto imported = answer_to({"--import"}, "textDocument/completion");
    expect(has_text(imported, R"("label":"fakeimport")") &&
               has_text(imported, R"("additionalTextEdits":[{"range":)") &&
               has_text(imported, R"("newText":"#include <fake>\n")"),
           "--import answers one item with an additional edit (#2266)");
}

// --resolve の類（#2270）: initialize の resolveProvider・`data` を持つ項目・resolve の答え。
void verify_resolve_answers()
{
    expect(has_text(answer_to({"--resolve"}, "initialize"), R"("resolveProvider":true)") &&
               !has_text(answer_to({"--resolve-unadvertised"}, "initialize"), "resolveProvider"),
           "--resolve names resolveProvider and --resolve-unadvertised does not");
    const auto item = answer_to({"--resolve"}, "textDocument/completion");
    expect(has_text(item, R"("label":"fakeresolve")") && has_text(item, R"("data":{"fake":1})") &&
               !has_text(item, "additionalTextEdits"),
           "--resolve answers one item with data and without additional edits");
    expect(!has_text(answer_to({"--resolve"}, "completionItem/resolve"), "additionalTextEdits"),
           "a resolve without the item's data is answered without additional edits");
}

constexpr std::string_view resolve_request =
    R"({"jsonrpc":"2.0","id":9,"method":"completionItem/resolve","params":{"label":"fakeresolve","data":{"fake":1}}})";

// await_answer（#2270）: 答えを引き取り、ほかの本文は列に残す。予算は試験が時計を読まずに渡す
// （止まらなければ CTest の TIMEOUT で落ちる）。
void verify_await_answer()
{
    adapters::Win32LanguageServer server([] {});
    expect(server.start(first, launch_of({"--resolve"})).has_value(),
           "the resolving fake server starts");
    server.send(first, R"({"jsonrpc":"2.0","id":3,"method":"initialize","params":{}})");
    server.send(first, std::string(resolve_request));
    const auto answered = server.await_answer(first, 9, std::chrono::seconds{30});
    expect(answered.has_value() && has_text(answered.value(), R"("id":9,"result":)") &&
               has_text(answered.value(), R"("newText":"#include <fake>\n")"),
           "await_answer returns the resolve answer with its additional edit");
    const auto rest = bodies(events_of(server.collect()));
    expect(rest.size() == 1U && has_text(rest.front(), R"("id":3,"result":{"capabilities")"),
           "the other answer stays in the queue for collect");
    static_cast<void>(server.stop(first));
}

// 答えない・誤りで答える・待つ間に子が終わる（#2270）。
void verify_await_failures()
{
    adapters::Win32LanguageServer hanging([] {});
    expect(hanging.start(first, launch_of({"--resolve-hang"})).has_value(),
           "the hanging fake server starts");
    hanging.send(first, std::string(resolve_request));
    const auto silent = hanging.await_answer(first, 9, std::chrono::milliseconds{20});
    expect(!silent.has_value() && silent.error() == application::AnswerWaitFailure::timed_out,
           "a resolve that is not answered within the budget times out");
    static_cast<void>(hanging.stop(first));

    adapters::Win32LanguageServer failing([] {});
    expect(failing.start(first, launch_of({"--resolve-error"})).has_value(),
           "the failing fake server starts");
    failing.send(first, std::string(resolve_request));
    const auto refused = failing.await_answer(first, 9, std::chrono::seconds{30});
    expect(refused.has_value() && has_text(refused.value(), R"("id":9,"error":)"),
           "an error answer is returned as it is");
    static_cast<void>(failing.stop(first));

    adapters::Win32LanguageServer dying([] {});
    expect(dying.start(first, launch_of({"--die-after", "1"})).has_value(),
           "the dying fake server starts");
    dying.send(first, std::string(resolve_request));
    const auto ended = dying.await_answer(first, 9, std::chrono::seconds{30});
    expect(!ended.has_value() && ended.error() == application::AnswerWaitFailure::ended &&
               exited(events_of(dying.collect())),
           "a child that ends while waiting ends the wait and its exit stays for collect");
    static_cast<void>(dying.stop(first));
}

void verify_hover_answer()
{
    const auto body = answer_to({"--hover"}, "textDocument/hover");
    expect(
        has_text(
            body,
            R"("result":{"contents":{"kind":"markdown","value":"```cpp\nint fake()\n```\nfake hover"}})"),
        "--hover answers a fenced markdown MarkupContent");
}

void verify_definition_answer()
{
    const auto body = answer_to({"--definition", "C:\\work\\a.cpp"}, "textDocument/definition");
    expect(
        has_text(
            body,
            R"("result":{"uri":"file:///C:/work/a.cpp","range":{"start":{"line":0,"character":0},"end":{"line":0,"character":4}}})"),
        "--definition answers one Location in the given file");
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: nib_language_server_tests <nib_fake_language_server.exe>\n");
        return 2;
    }
    fake_server() = std::span<char *const>(argv, static_cast<std::size_t>(argc))[1];
    verify_command_line();
    verify_lifecycle();
    verify_bind_after_start();
    verify_echo_across_reads();
    verify_two_messages_in_one_write();
    verify_crash();
    verify_not_found();
    verify_relative_is_not_found();
    verify_batch_script_refused();
    verify_too_long();
    verify_header_too_long();
    verify_stop_does_not_wait();
    verify_stop_cancels_a_pending_write();
    verify_retired_limit();
    verify_restart();
    verify_two_slots();
    verify_capabilities_answer();
    verify_completion_answer();
    verify_resolve_answers();
    verify_await_answer();
    verify_await_failures();
    verify_hover_answer();
    verify_definition_answer();
    verify_error_output();
    verify_error_queue_bound();
    verify_stop_returns_unread_error_output();
    verify_stop_resets_the_signal();
    verify_progress_messages();
    std::printf("Language server adapter: %zu checks, %zu failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
