// Issue #515: 自動退避の置き場（Win32AutosaveAdapter）を、本物のフォルダとワーカー 1 本で測る
// （ADR 0137 の決定 4〜6・8）。置き場は
// temporary_test_directory（#1103）の中の固定の名前のフォルダで、
// 冒頭で前回の残りを消して終わりに消す。時刻は読まない（Sleep・時計・タイムアウトの待ちを書かない）。
// 待つのは合図の受け皿（セマフォ）だけで、止まらないときは CTest の制限時間で落ちる。
// flush と clear の上限は構築の引数で渡す（#2049）。片付くのを待つ adapter
// は上限なし（INFINITE）で、 ディスクの混んだ機械でも書き終わるまで待つ。上限で戻る道は、上限 0
// の別の adapter で縛る （flush は塞がったワーカー・#735、clear は門で止めた書き）。製品の上限（3
// 秒・5 秒）を待つ試験は 無く、値は static_assert で固定する。
#include "AutosaveCodec.hpp"
#include "AutosaveEntry.hpp"
#include "AutosaveFailure.hpp"
#include "AutosaveFolder.hpp"
#include "AutosaveForm.hpp"
#include "AutosaveId.hpp"
#include "AutosaveOutcome.hpp"
#include "AutosaveRemnant.hpp"
#include "AutosaveSnapshot.hpp"
#include "DisplayText.hpp"
#include "DocumentByteLimit.hpp"
#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FilePort.hpp"
#include "FileWriteMode.hpp"
#include "FindHandle.hpp"
#include "GatedFiles.hpp"
#include "LineEnding.hpp"
#include "ProcessInstance.hpp"
#include "ProcessInstances.hpp"
#include "ProcessQueryFailure.hpp"
#include "SealedBytes.hpp"
#include "TemporaryTestDirectory.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "Win32AutosaveAdapter.hpp"
#include "Win32FileAdapter.hpp"
#include "Win32Worker.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <format>
#include <optional>
#include <semaphore>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
namespace core = nenenib::core;
namespace adapters = nenenib::adapters::win32;
using nenenib::application::AutosaveFailure;
using nenenib::application::AutosaveForm;
using nenenib::application::AutosaveId;
using nenenib::application::AutosaveOutcome;
using nenenib::application::AutosaveRemnant;
using nenenib::application::AutosaveSnapshot;
using Signals = std::counting_semaphore<>;

constexpr wchar_t base[] = L"nib-autosave-files";
constexpr char root_text[] = "nib-autosave-files/autosave";
constexpr wchar_t root[] = L"nib-autosave-files/autosave";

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

void remove_tree(const std::wstring &folder);

void remove_entry(const std::wstring &folder, const WIN32_FIND_DATAW &data)
{
    const std::wstring name(static_cast<const wchar_t *>(data.cFileName));
    if (name == L"." || name == L"..")
    {
        return;
    }
    const auto path = folder + L"\\" + name;
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
    {
        remove_tree(path);
        return;
    }
    DeleteFileW(path.c_str());
}

void remove_entries(const std::wstring &folder)
{
    WIN32_FIND_DATAW data{};
    const adapters::FindHandle search(FindFirstFileW((folder + L"\\*").c_str(), &data));
    if (!search.valid())
    {
        return;
    }
    do
    {
        remove_entry(folder, data);
    } while (FindNextFileW(search.get(), &data) != 0);
}

void remove_tree(const std::wstring &folder)
{
    remove_entries(folder);
    RemoveDirectoryW(folder.c_str());
}

bool exists(const std::wstring &path)
{
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// この起動のフォルダの名前（`<pid>-<作成時刻>`・#1634）。
std::wstring own_hex()
{
    const adapters::ProcessInstance self = adapters::current_process_instance();
    return std::format(L"{:x}-{:x}", self.pid, self.created);
}

std::string own_name()
{
    const adapters::ProcessInstance self = adapters::current_process_instance();
    return std::format("{:x}-{:x}", self.pid, self.created);
}

std::wstring own_folder()
{
    return std::wstring(root) + L"/" + own_hex();
}

core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

std::optional<core::FilePath> root_path(std::string_view text)
{
    return path_of(text);
}

std::string_view text_of(const std::optional<core::FilePath> &path)
{
    return path.has_value() ? path.value().text() : std::string_view{};
}

core::DisplayText title_of(std::string_view text)
{
    return core::DisplayText::parse(text).value();
}

core::TextPosition caret_at(std::size_t line, std::size_t column)
{
    return core::TextPosition{core::LineNumber{line}, core::Column{column}};
}

std::vector<std::byte> bytes_of(std::string_view text)
{
    const auto view = std::as_bytes(std::span{text});
    return {view.begin(), view.end()};
}

AutosaveSnapshot snapshot(std::uint64_t id, std::optional<core::FilePath> path,
                          std::string_view title, std::string_view text)
{
    return AutosaveSnapshot{
        AutosaveId{id},
        std::move(path),
        title_of(title),
        bytes_of(text),
        caret_at(2, 5),
        AutosaveForm{core::TextEncoding::shift_jis, core::LineEnding::lf, core::LineEnding::crlf}};
}

[[nodiscard]] bool same_form(const std::optional<AutosaveForm> &left,
                             const std::optional<AutosaveForm> &right)
{
    if (!left.has_value() || !right.has_value())
    {
        return left.has_value() == right.has_value();
    }
    return left.value().encoding == right.value().encoding &&
           left.value().save == right.value().save && left.value().body == right.value().body;
}

// 形の無い行（手で並べた残骸の行）には UTF-8・LF の形を置く。書くのは版 2 だけ（#1688）。
std::vector<adapters::AutosaveEntry> formed(std::vector<adapters::AutosaveEntry> entries)
{
    for (auto &entry : entries)
    {
        if (!entry.form.has_value())
        {
            entry.form = AutosaveForm{core::TextEncoding::utf8, std::nullopt, core::LineEnding::lf};
        }
    }
    return entries;
}

// ワーカーは載せた順に 1 つずつ走るので、後ろに載せた合図が来れば前の仕事は終わっている。
void drain(adapters::Win32Worker &worker)
{
    Signals done{0};
    worker.post([&done](const std::stop_token &) { done.release(); });
    done.acquire();
}

std::string read_text(adapters::Win32FileAdapter &files, std::string_view path)
{
    const auto bytes = files.read(path_of(path), 1024U * 1024U);
    return bytes ? std::string(bytes.value().view()) : std::string{};
}

std::vector<adapters::AutosaveEntry> own_entries(adapters::Win32FileAdapter &files)
{
    const auto list = std::format("{}/{}/autosave.v1", root_text, own_name());
    return adapters::decode_autosave_entries(read_text(files, list))
        .value_or(std::vector<adapters::AutosaveEntry>{});
}

std::string own_body(adapters::Win32FileAdapter &files, std::uint64_t id)
{
    return read_text(files, std::format("{}/{}/{}.body", root_text, own_name(), id));
}

// 結果の列を「番号と成否」の列で読む（例: "3ok 4ok" / "1location_unavailable"）。
std::string printed(const std::vector<AutosaveOutcome> &outcomes)
{
    std::string text;
    for (const AutosaveOutcome &outcome : outcomes)
    {
        if (!text.empty())
        {
            text += ' ';
        }
        text += std::to_string(outcome.id.value);
        if (!outcome.failure.has_value())
        {
            text += "ok";
            continue;
        }
        switch (outcome.failure.value())
        {
        case AutosaveFailure::location_unavailable:
            text += "location_unavailable";
            break;
        case AutosaveFailure::unwritable:
            text += "unwritable";
            break;
        case AutosaveFailure::unreadable:
            text += "unreadable";
            break;
        }
    }
    return text;
}

// (a) store は本文と一覧を書く。同じ番号をもう 1 回 store すると本文を置き換え、一覧は 1 行のまま。
void verify_store(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files,
                  adapters::Win32AutosaveAdapter &autosave)
{
    autosave.store(snapshot(3, path_of("C:/work/a.txt"), "a.txt", "first\r\n"));
    autosave.store(snapshot(4, std::nullopt, "無題", "untitled"));
    drain(worker);
    expect(own_body(files, 3) == "first\r\n", "store writes the body bytes as given");
    expect(own_body(files, 4) == "untitled", "store writes an untitled body too");
    auto entries = own_entries(files);
    expect(entries.size() == 2, "the list has one entry per stored tab");
    expect(entries.size() == 2 && entries[0].id == AutosaveId{3} &&
               text_of(entries[0].path) == "C:/work/a.txt" && entries[0].title.text() == "a.txt" &&
               entries[0].caret == caret_at(2, 5),
           "the entry keeps the id, path, title and caret");
    const std::optional<AutosaveForm> form = entries.empty() ? std::nullopt : entries.front().form;
    expect(same_form(form, AutosaveForm{core::TextEncoding::shift_jis, core::LineEnding::lf,
                                        core::LineEnding::crlf}),
           "the entry keeps the form of the document (#1688)");
    expect(entries.size() == 2 && !entries[1].path.has_value() && entries[1].title.text() == "無題",
           "an untitled entry has no path");
    autosave.store(snapshot(3, path_of("C:/work/a.txt"), "a.txt", "second"));
    drain(worker);
    expect(own_body(files, 3) == "second", "a later store replaces the body");
    expect(own_entries(files).size() == 2, "a later store of the same id keeps one entry");
    expect(printed(autosave.collect()) == "3ok 4ok 3ok",
           "every finished store leaves one outcome without a failure, in order");
}

// (b) discard は本文を消して一覧から外す。
void verify_discard(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files,
                    adapters::Win32AutosaveAdapter &autosave)
{
    autosave.discard(AutosaveId{4});
    drain(worker);
    expect(!exists(own_folder() + L"/4.body"), "discard removes the body");
    const auto entries = own_entries(files);
    expect(entries.size() == 1 && entries[0].id == AutosaveId{3},
           "discard removes the entry and keeps the others");
    autosave.discard(AutosaveId{99});
    drain(worker);
    expect(own_entries(files).size() == 1 && printed(autosave.collect()) == "4ok 99ok",
           "every finished discard leaves one outcome; an unknown id changes nothing and does not "
           "fail");
}

// (c) 仕事が終わるたびに、成功でも失敗でも結果が 1 件たまって合図が 1 回来る。置き場を作れなければ
// 結果は location_unavailable を持つ。合図はワーカーの仕事の中で呼ばれるので、drain の後に数える。
void verify_signals(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files)
{
    adapters::Win32AutosaveAdapter autosave(worker, files, root_path(root_text));
    std::size_t signals = 0;
    autosave.bind([&signals] { ++signals; });
    autosave.store(snapshot(11, std::nullopt, "無題", "kept"));
    drain(worker);
    expect(signals == 1, "a successful store signals once");
    expect(printed(autosave.collect()) == "11ok",
           "a successful store leaves one outcome without a failure");
    autosave.discard(AutosaveId{11});
    drain(worker);
    expect(signals == 2 && printed(autosave.collect()) == "11ok",
           "a successful discard leaves one outcome and signals once");
    adapters::Win32AutosaveAdapter broken(worker, files,
                                          root_path("nib-autosave-files/missing/deeper/autosave"));
    std::size_t failed = 0;
    broken.bind([&failed] { ++failed; });
    broken.store(snapshot(12, std::nullopt, "無題", "lost"));
    drain(worker);
    expect(failed == 1 && printed(broken.collect()) == "12location_unavailable",
           "a failed store leaves one outcome with the failure and signals once");
    autosave.clear();
}

// (c) 置き場を作れなければ、結果は失敗を持ち、仕事ごとに合図が 1 回来る。
void verify_failure(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files)
{
    adapters::Win32AutosaveAdapter broken(worker, files,
                                          root_path("nib-autosave-files/missing/deeper/autosave"));
    Signals failed{0};
    std::size_t signals = 0;
    broken.bind(
        [&failed, &signals]
        {
            ++signals;
            failed.release();
        });
    broken.store(snapshot(1, std::nullopt, "無題", "lost"));
    failed.acquire();
    broken.store(snapshot(2, std::nullopt, "無題", "lost"));
    drain(worker);
    const auto first = broken.collect();
    expect(printed(first) == "1location_unavailable 2location_unavailable",
           "a store into a folder that cannot be made fails as location_unavailable");
    expect(signals == 2, "the signal comes once per finished store");
    expect(broken.collect().empty(), "collect empties the outcomes");
    adapters::Win32AutosaveAdapter nowhere(worker, files, std::nullopt);
    nowhere.store(snapshot(1, std::nullopt, "無題", "lost"));
    drain(worker);
    const auto second = nowhere.collect();
    expect(printed(second) == "1location_unavailable",
           "without a root a store fails as location_unavailable");
}

// (e) flush は頼んだ store と discard（順番待ちと走っているもの）が片付いてから戻る。閉じないので
// 以後の仕事も受ける（ADR 0137 の決定 9）。待ちの後に drain しないで本文を読む。autosave は上限
// なしで作ってあるので、書き手の速さに依らず「片付いてから true」を縛る（#2049）。
void verify_flush(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files,
                  adapters::Win32AutosaveAdapter &autosave)
{
    autosave.store(snapshot(7, std::nullopt, "無題", "seven"));
    autosave.store(snapshot(8, std::nullopt, "無題", "eight"));
    autosave.discard(AutosaveId{3});
    expect(autosave.flush(), "flush answers that every requested job finished (#1625)");
    expect(own_body(files, 7) == "seven" && own_body(files, 8) == "eight" &&
               !exists(own_folder() + L"/3.body"),
           "flush returns after the queued stores and discards are done");
    expect(printed(autosave.collect()) == "7ok 8ok 3ok",
           "every job finished before flush returned left its outcome");
    expect(autosave.flush(), "flush with nothing requested answers finished");
    autosave.store(snapshot(9, std::nullopt, "無題", "nine"));
    drain(worker);
    expect(own_body(files, 9) == "nine" && printed(autosave.collect()) == "9ok",
           "flush does not close: a later store is still written");
}

// 製品の上限を待つ試験は無いので、値が黙って変わらないように固定する（ADR 0137 の決定
// 5・9・#2049）。
static_assert(adapters::autosave_flush_wait_milliseconds == 3000,
              "the product flush waits 3,000 ms (ADR 0137 decision 9)");
static_assert(adapters::autosave_clear_wait_milliseconds == 5000,
              "the product clear waits 5,000 ms (ADR 0137 decision 5)");

// (e) 引数を渡さずに作った adapter（製品の合成ルートと同じ作り方）は、flush 3,000 ms・clear
// 5,000 ms の上限を持つ。既定引数が別の値（INFINITE など）に変わったら落ちる（#2049 のレビュー
// m1）。
void verify_product_limits(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files)
{
    const adapters::Win32AutosaveAdapter autosave(worker, files, root_path(root_text));
    expect(autosave.flush_limit() == 3000,
           "an adapter made without limits waits 3,000 ms in flush (ADR 0137 decision 9)");
    expect(autosave.clear_limit() == 5000,
           "an adapter made without limits waits 5,000 ms in clear (ADR 0137 decision 5)");
}

// (e) flush の待ちには上限がある。ワーカーが別の仕事で塞がっていても、上限で戻って止まらない
// （止まれば CTest の制限時間で落ちる）。上限 0 の adapter で、塞いだ仕事はセマフォで放す。
// 順番待ちのまま上限が来るので、機械の速さに依らず false になる（#2049）。
void verify_flush_limit(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files)
{
    adapters::Win32AutosaveAdapter autosave(worker, files, root_path(root_text), 0);
    Signals gate{0};
    worker.post([&gate](const std::stop_token &) { gate.acquire(); });
    autosave.store(snapshot(10, std::nullopt, "無題", "blocked"));
    const bool flushed = autosave.flush();
    expect(!flushed, "flush answers false when it returns at its limit (#1625)");
    expect(own_body(files, 10).empty(), "flush returns at its limit while the worker is blocked");
    gate.release();
    drain(worker);
    expect(own_body(files, 10) == "blocked" && printed(autosave.collect()) == "10ok",
           "the blocked store is written once the worker is released");
}

// (d) clear は走っている store を待ってから自分のフォルダを消す。以後の仕事は受けない。autosave は
// clear の上限もなしで作ってあるので、書き手の速さに依らず「待ってから消す」を縛る（#2049）。
void verify_clear(adapters::Win32Worker &worker, adapters::Win32AutosaveAdapter &autosave)
{
    autosave.store(snapshot(5, std::nullopt, "無題", "in flight"));
    autosave.clear();
    expect(!exists(own_folder()), "clear removes the own folder after the work in flight");
    autosave.store(snapshot(6, std::nullopt, "無題", "too late"));
    drain(worker);
    expect(!exists(own_folder()), "a store after clear writes nothing");
    const auto after = autosave.collect();
    expect(std::ranges::none_of(after, [](const AutosaveOutcome &outcome)
                                { return outcome.failure.has_value(); }),
           "a store after clear does not fail");
}

// (d) clear の待ちには上限がある。store が書きの途中で止まっていても、上限で戻って止まらない
// （止まれば CTest の制限時間で落ちる）。clear の上限 0 の adapter で、書きは門の替え玉で止め、
// 走っている仕事を作ってから clear を呼ぶ。置き場はほかの試験と別の root（#2049）。
void verify_clear_limit(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files)
{
    nenenib::tests::GatedFiles gated(files);
    adapters::Win32AutosaveAdapter autosave(worker, gated, root_path("nib-autosave-files/gated"),
                                            INFINITE, 0);
    std::size_t signals = 0;
    autosave.bind([&signals] { ++signals; });
    autosave.store(snapshot(13, std::nullopt, "無題", "writing"));
    gated.wait_entered();
    autosave.clear();
    // 書きは門の前で止まっているので、フォルダは空のまま。上限で戻った clear が消せるものを消す。
    expect(!exists(std::format(L"nib-autosave-files/gated/{}", own_hex())),
           "clear returns at its limit while a store is still writing and removes what it can "
           "(#2049)");
    gated.open(8);
    drain(worker);
    expect(signals == 0, "the store that finishes after clear does not signal");
    remove_tree(L"nib-autosave-files/gated");
}

void write_list(adapters::Win32FileAdapter &files, std::string_view folder,
                const std::vector<adapters::AutosaveEntry> &entries)
{
    const auto bytes = adapters::encode_autosave_entries(formed(entries));
    expect(bytes.has_value(), "the list encodes");
    expect(files
               .write(path_of(std::format("{}/{}/autosave.v1", root_text, folder)),
                      bytes.value_or(std::string{}))
               .has_value(),
           "a list is written for the start-up");
}

void write_body(adapters::Win32FileAdapter &files, std::string_view folder, std::uint64_t id,
                std::string_view text)
{
    expect(
        files.write(path_of(std::format("{}/{}/{}.body", root_text, folder, id)), text).has_value(),
        "a body is written for the start-up");
}

void make_folder(std::wstring_view name)
{
    const auto folder = std::wstring(root) + L"/" + std::wstring(name);
    expect(CreateDirectoryW(folder.c_str(), nullptr) != 0, "a remnant folder is made");
}

// 前回のプロセスの残骸。deadbeef は 4 の倍数でないので pid にならない（--files と同じ手）。
// System（pid 4）は生きている。大文字の 16 進と壊れた一覧は飛ばす。
void leave_remnants(adapters::Win32FileAdapter &files)
{
    const std::vector<adapters::AutosaveEntry> entries{
        {AutosaveId{7}, path_of("C:/work/b.txt"), title_of("b.txt"), caret_at(3, 5)},
        {AutosaveId{8}, std::nullopt, title_of("無題"), caret_at(1, 1)}};
    for (const std::wstring_view name : {L"deadbeef", L"4", L"DEADBEE1", L"deadbeed"})
    {
        make_folder(name);
    }
    write_list(files, "deadbeef", entries);
    write_body(files, "deadbeef", 7, "remnant seven");
    write_body(files, "deadbeef", 8, "remnant eight");
    write_list(files, "4", entries);
    write_list(files, "DEADBEE1", entries);
    write_body(files, "deadbeed", 1, "broken list");
    expect(files.write(path_of(std::format("{}/deadbeed/autosave.v1", root_text)), "version=9\n")
               .has_value(),
           "a broken list is written");
}

std::optional<AutosaveRemnant> remnant_with(std::span<const AutosaveRemnant> remnants,
                                            std::uint64_t id)
{
    for (const AutosaveRemnant &remnant : remnants)
    {
        if (remnant.id == AutosaveId{id})
        {
            return remnant;
        }
    }
    return std::nullopt;
}

// (e) 残骸は生きていない pid のフォルダの一覧だけ。自分と生きている pid は出ない。
void verify_remnants(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files,
                     adapters::Win32AutosaveAdapter &autosave)
{
    autosave.store(snapshot(9, std::nullopt, "無題", "mine"));
    drain(worker);
    leave_remnants(files);
    const auto remnants = autosave.remnants();
    expect(remnants.has_value(), "the remnants are listed");
    const auto listed = remnants.value_or(std::vector<AutosaveRemnant>{});
    expect(listed.size() == 2, "only the entries of the dead process are remnants");
    const auto seven = remnant_with(listed, 7);
    expect(seven.has_value() && seven.value().location == "deadbeef/7" &&
               text_of(seven.value().path) == "C:/work/b.txt" &&
               seven.value().title.text() == "b.txt",
           "a remnant carries its location, path and title");
    expect(seven.has_value() && seven.value().caret == caret_at(3, 5),
           "a remnant carries the caret written in the list");
    const auto eight = remnant_with(listed, 8);
    expect(eight.has_value() && !eight.value().path.has_value(), "an untitled remnant has no path");
}

std::string text_of(const std::vector<std::byte> &bytes)
{
    std::string text;
    for (const std::byte value : bytes)
    {
        text.push_back(static_cast<char>(value));
    }
    return text;
}

// (f) read は書いたバイト列を返す。forget は本文と行を消し、空になればフォルダも消す。
void verify_read_and_forget(adapters::Win32FileAdapter &files,
                            adapters::Win32AutosaveAdapter &autosave)
{
    const auto listed = autosave.remnants().value_or(std::vector<AutosaveRemnant>{});
    const auto seven = remnant_with(listed, 7);
    const auto eight = remnant_with(listed, 8);
    if (!seven.has_value() || !eight.has_value())
    {
        expect(false, "both remnants are there to read and forget");
        return;
    }
    const auto read = autosave.read(seven.value());
    expect(read.has_value() && text_of(read.value()) == "remnant seven",
           "read returns the bytes of the remnant");
    autosave.forget(seven.value());
    expect(!exists(std::wstring(root) + L"/deadbeef/7.body"), "forget removes the body");
    const auto left = autosave.remnants().value_or(std::vector<AutosaveRemnant>{});
    expect(left.size() == 1 && left[0].id == AutosaveId{8}, "forget removes only that entry");
    expect(!autosave.read(seven.value()).has_value(), "a forgotten remnant cannot be read");
    autosave.forget(eight.value());
    expect(!exists(std::wstring(root) + L"/deadbeef"),
           "forgetting the last entry removes the folder");
    const auto none = autosave.remnants();
    expect(none.has_value() && none.value().empty(), "no remnant is left");
    AutosaveRemnant stray = eight.value();
    stray.location = "../8";
    expect(!autosave.read(stray).has_value(), "a location outside the form is not read");
    expect(read_text(files, "nib-autosave-files/autosave/4/autosave.v1").size() > 0,
           "the folder of a live process is left alone");
}

[[nodiscard]] bool same_entries(const std::vector<adapters::AutosaveEntry> &left,
                                const std::vector<adapters::AutosaveEntry> &right)
{
    return std::ranges::equal(
        left, right,
        [](const adapters::AutosaveEntry &one, const adapters::AutosaveEntry &other)
        {
            return one.id == other.id && one.path == other.path &&
                   one.title.text() == other.title.text() && one.caret == other.caret &&
                   same_form(one.form, other.form);
        });
}

// (k) V-1692 の M1: どの行にも形が無い一覧（前の版 1 の残骸を縮めた物）は版 1 で書き、往復する。
// 行が 0 の一覧は版 2。
void verify_version_1_writes(std::vector<adapters::AutosaveEntry> entries)
{
    for (auto &entry : entries)
    {
        entry.form.reset();
    }
    const auto list = adapters::encode_autosave_entries(entries);
    expect(list.has_value() && list.value().starts_with("version=1\n"
                                                        "entry=3,2,5,3.body,"
                                                        "C:/work/a.txt\ntitle=a.txt\n"
                                                        "entry=4,1,1,4.body,\n"),
           "a list without any form is written in version 1");
    const auto decoded = adapters::decode_autosave_entries(list.value_or(std::string{}));
    expect(decoded.has_value() && same_entries(decoded.value(), entries),
           "a version 1 list round-trips");
    expect(adapters::encode_autosave_entries({}).value_or(std::string{}) == "version=2\n",
           "an empty list is written in version 2");
}

// (k) #1688: 一覧の版 2 は文書の形（文字コード・本文の改行の形・保存の改行の形）を持ち、往復で
// 変わらない。書くのは版 2 だけで、形の無い行は書けない。版 1 の一覧は形なしで読み、形の欄が
// 壊れた・欠けた版 2 と知らない版の一覧は全体を拒む。
void verify_list_versions()
{
    const std::vector<adapters::AutosaveEntry> entries{
        {AutosaveId{3}, path_of("C:/work/a.txt"), title_of("a.txt"), caret_at(2, 5),
         AutosaveForm{core::TextEncoding::shift_jis, core::LineEnding::lf, core::LineEnding::crlf}},
        {AutosaveId{4}, std::nullopt, title_of("無題"), caret_at(1, 1),
         AutosaveForm{core::TextEncoding::utf8_bom, std::nullopt, core::LineEnding::lf}},
        {AutosaveId{5}, path_of("C:/work/le.txt"), title_of("le.txt"), caret_at(1, 1),
         AutosaveForm{core::TextEncoding::utf16_le, core::LineEnding::crlf, core::LineEnding::lf}},
        {AutosaveId{6}, path_of("C:/work/be.txt"), title_of("be.txt"), caret_at(1, 1),
         AutosaveForm{core::TextEncoding::utf16_be, std::nullopt, core::LineEnding::crlf}},
        {AutosaveId{7}, path_of("C:/work/u.txt"), title_of("u.txt"), caret_at(1, 1),
         AutosaveForm{core::TextEncoding::utf8, std::nullopt, core::LineEnding::lf}}};
    const auto list = adapters::encode_autosave_entries(entries);
    expect(list.has_value() && list.value().starts_with("version=2\n"
                                                        "entry=3,2,5,3.body,cp932,dos,unix,"
                                                        "C:/work/a.txt\ntitle=a.txt\n"
                                                        "entry=4,1,1,4.body,utf-8-bom,unix,,\n"),
           "version 2 writes the encoding, the body and the save line ending before the path");
    const auto decoded = adapters::decode_autosave_entries(list.value_or(std::string{}));
    expect(decoded.has_value() && same_entries(decoded.value(), entries),
           "a version 2 list round-trips with every encoding and line ending form");
    auto bare = entries;
    bare.at(1).form.reset();
    expect(!adapters::encode_autosave_entries(bare).has_value(),
           "a list that mixes entries with and without a form is not written");
    verify_version_1_writes(entries);
    const auto old = adapters::decode_autosave_entries(
        "version=1\nentry=7,3,5,7.body,C:/work/b.txt\ntitle=b.txt\n");
    expect(old.has_value() && old.value().size() == 1 && !old.value()[0].form.has_value() &&
               text_of(old.value()[0].path) == "C:/work/b.txt" &&
               old.value()[0].caret == caret_at(3, 5),
           "a version 1 list from an earlier release is read without a form");
    for (const std::string_view broken :
         {"version=2\nentry=7,3,5,7.body,C:/work/b.txt\ntitle=b.txt\n",
          "version=2\nentry=7,3,5,7.body,latin1,unix,,C:/work/b.txt\ntitle=b.txt\n",
          "version=2\nentry=7,3,5,7.body,utf-8,mac,,C:/work/b.txt\ntitle=b.txt\n",
          "version=2\nentry=7,3,5,7.body,utf-8,,unix,C:/work/b.txt\ntitle=b.txt\n",
          "version=2\nentry=7,3,5,7.body,utf-8,unix,cr,C:/work/b.txt\ntitle=b.txt\n",
          "version=3\nentry=7,3,5,7.body,utf-8,unix,,C:/work/b.txt\ntitle=b.txt\n"})
    {
        expect(
            !adapters::decode_autosave_entries(broken).has_value(),
            "a version 2 list with a missing or unknown form, or an unknown version, is refused");
    }
}

// (k) V-1692 の L2: 一覧に書く文字コードと改行の形の名前の集合を直書きで固定する。名前は
// `:set fenc=` `:set ff=` の表（core の DocumentFormat）から来るので、表示名を変える・足すとここが
// 落ちる。落ちたら一覧の版を上げる（ADR 0137 の追補 #1688）。
void verify_list_names()
{
    using core::LineEnding;
    using core::TextEncoding;
    const std::vector<adapters::AutosaveEntry> entries{
        {AutosaveId{1}, std::nullopt, title_of("a"), caret_at(1, 1),
         AutosaveForm{TextEncoding::utf8, LineEnding::lf, LineEnding::crlf}},
        {AutosaveId{2}, std::nullopt, title_of("b"), caret_at(1, 1),
         AutosaveForm{TextEncoding::utf8_bom, LineEnding::crlf, LineEnding::lf}},
        {AutosaveId{3}, std::nullopt, title_of("c"), caret_at(1, 1),
         AutosaveForm{TextEncoding::shift_jis, std::nullopt, LineEnding::lf}},
        {AutosaveId{4}, std::nullopt, title_of("d"), caret_at(1, 1),
         AutosaveForm{TextEncoding::utf16_le, std::nullopt, LineEnding::lf}},
        {AutosaveId{5}, std::nullopt, title_of("e"), caret_at(1, 1),
         AutosaveForm{TextEncoding::utf16_be, std::nullopt, LineEnding::lf}}};
    expect(adapters::encode_autosave_entries(entries).value_or(std::string{}) ==
               "version=2\n"
               "entry=1,1,1,1.body,utf-8,dos,unix,\ntitle=a\n"
               "entry=2,1,1,2.body,utf-8-bom,unix,dos,\ntitle=b\n"
               "entry=3,1,1,3.body,cp932,unix,,\ntitle=c\n"
               "entry=4,1,1,4.body,utf-16le,unix,,\ntitle=d\n"
               "entry=5,1,1,5.body,utf-16be,unix,,\ntitle=e\n",
           "the list writes the fixed names of the encodings and line endings (V-1692 L2)");
}

// (k) 前の版の残骸のフォルダは形なしの残骸として出て、知らない版の一覧のフォルダは出ず、消えない。
// deadbee9 と deadbee7 は奇数なので pid にならない。
void verify_remnant_versions(adapters::Win32FileAdapter &files,
                             adapters::Win32AutosaveAdapter &autosave)
{
    make_folder(L"deadbee9");
    make_folder(L"deadbee7");
    expect(files
               .write(path_of(std::format("{}/deadbee9/autosave.v1", root_text)),
                      "version=1\nentry=2,1,1,2.body,\ntitle=無題\n")
               .has_value(),
           "a version 1 list is written");
    write_body(files, "deadbee9", 2, "\x93\xFA\x96\x7B");
    expect(files
               .write(path_of(std::format("{}/deadbee7/autosave.v1", root_text)),
                      "version=3\nentry=2,1,1,2.body,utf-8,unix,,\ntitle=無題\n")
               .has_value(),
           "a list of an unknown version is written");
    write_body(files, "deadbee7", 2, "newer");
    const auto listed = autosave.remnants().value_or(std::vector<AutosaveRemnant>{});
    const auto old = std::ranges::find_if(listed, [](const AutosaveRemnant &remnant)
                                          { return remnant.location == "deadbee9/2"; });
    expect(old != listed.end() && !old->form.has_value(),
           "the remnant of a version 1 list is listed without a form");
    expect(std::ranges::none_of(listed, [](const AutosaveRemnant &remnant)
                                { return remnant.location.starts_with("deadbee7/"); }),
           "the folder of an unknown version is not asked");
    if (old != listed.end())
    {
        autosave.forget(*old);
    }
    expect(!exists(std::wstring(root) + L"/deadbee9") &&
               exists(std::wstring(root) + L"/deadbee7/2.body"),
           "forgetting the version 1 remnant removes it and leaves the unknown version alone");
}

// 前の版 1 の一覧の n 行（番号 2 から 1 つずつ・題名は t2 t3 …・形なし）。
[[nodiscard]] std::string version_1_list(std::span<const std::uint64_t> ids)
{
    std::string text = "version=1\n";
    for (const std::uint64_t id : ids)
    {
        text += std::format("entry={},1,1,{}.body,\ntitle=t{}\n", id, id, id);
    }
    return text;
}

[[nodiscard]] std::wstring wide_of(std::string_view ascii)
{
    return {ascii.begin(), ascii.end()};
}

// 起動の問いが列に出した残骸のうち location（`<フォルダ>/<番号>`）の 1 本（無ければ値なし）。
[[nodiscard]] std::optional<AutosaveRemnant> asked(adapters::Win32AutosaveAdapter &autosave,
                                                   std::string_view location)
{
    const auto listed = autosave.remnants().value_or(std::vector<AutosaveRemnant>{});
    const auto found = std::ranges::find_if(listed, [location](const AutosaveRemnant &remnant)
                                            { return remnant.location == location; });
    expect(found != listed.end(), "the version 1 remnant is asked");
    return found != listed.end() ? std::optional<AutosaveRemnant>{*found} : std::nullopt;
}

// 版 1 の一覧の残骸 location（`<フォルダ>/<番号>`）を 1 本 forget し、残りの行 left が版 1 のまま
// （形なし）で一覧に残るか、left が空ならフォルダが消えることを見る。
void forget_version_1(adapters::Win32FileAdapter &files, adapters::Win32AutosaveAdapter &autosave,
                      std::string_view location, std::span<const std::uint64_t> left)
{
    const auto remnant = asked(autosave, location);
    if (remnant.has_value())
    {
        autosave.forget(remnant.value());
    }
    const std::string_view folder = location.substr(0, location.find('/'));
    if (left.empty())
    {
        expect(!exists(std::wstring(root) + L"/" + wide_of(folder)),
               "forgetting the last version 1 remnant removes the folder");
        return;
    }
    const auto text = read_text(files, std::format("{}/{}/autosave.v1", root_text, folder));
    const auto decoded = adapters::decode_autosave_entries(text);
    expect(text == version_1_list(left) && decoded.has_value() &&
               std::ranges::none_of(decoded.value(), [](const adapters::AutosaveEntry &entry)
                                    { return entry.form.has_value(); }),
           "forgetting a version 1 remnant shrinks the list and keeps it in version 1 (V-1692 M1)");
    expect(!exists(std::wstring(root) + L"/" + wide_of(location) + L".body"),
           "forgetting a version 1 remnant removes its body");
}

// (k) V-1692 の M1: 版 1 の一覧に 2 行と 3 行があるフォルダを 1 本ずつ forget すると、毎回一覧が
// 縮んで版 1 のまま読め、最後にフォルダが消える（直す前は残りの行を書き直せず一覧が残った）。
// deadbee3 と deadbeeb は奇数なので pid にならない。
void verify_shrinking_version_1(adapters::Win32FileAdapter &files,
                                adapters::Win32AutosaveAdapter &autosave)
{
    using Ids = std::vector<std::uint64_t>;
    const auto leave = [&files](std::string_view folder, const Ids &ids)
    {
        make_folder(wide_of(folder));
        expect(files
                   .write(path_of(std::format("{}/{}/autosave.v1", root_text, folder)),
                          version_1_list(ids))
                   .has_value(),
               "a version 1 list is written");
        for (const std::uint64_t id : ids)
        {
            write_body(files, folder, id, "\x93\xFA\x96\x7B");
        }
    };
    leave("deadbee3", Ids{2, 3});
    leave("deadbeeb", Ids{2, 3, 4});
    // 「はい」の道（read の後に forget）で 1 本、「いいえ」の道（読まずに forget）で 1 本。
    const auto yes = asked(autosave, "deadbee3/2");
    std::string body;
    if (yes.has_value())
    {
        const auto bytes = autosave.read(yes.value());
        body = bytes.has_value() ? text_of(bytes.value()) : std::string{};
    }
    expect(body == "\x93\xFA\x96\x7B", "a version 1 remnant reads its body");
    forget_version_1(files, autosave, "deadbee3/2", Ids{3});
    forget_version_1(files, autosave, "deadbee3/3", Ids{});
    forget_version_1(files, autosave, "deadbeeb/3", Ids{2, 4});
    forget_version_1(files, autosave, "deadbeeb/2", Ids{4});
    forget_version_1(files, autosave, "deadbeeb/4", Ids{});
}

// 本物のファイルの port へ渡し、read に渡された上限を覚える（#792 の上限の正本の契約）。
class LimitRecordingFiles final : public nenenib::application::FilePort
{
  public:
    explicit LimitRecordingFiles(adapters::Win32FileAdapter &files) : files_(files) {}

    [[nodiscard]] std::size_t limit() const noexcept
    {
        return limit_;
    }

    [[nodiscard]] std::expected<core::SealedBytes, nenenib::application::FileFailure>
    read(const core::FilePath &path, std::size_t maximum_bytes) override
    {
        limit_ = maximum_bytes;
        return files_.read(path, maximum_bytes);
    }

    [[nodiscard]] std::expected<nenenib::application::WrittenFile,
                                nenenib::application::FileFailure>
    write(const core::FilePath &path, std::span<const std::string_view> parts,
          nenenib::application::FileWriteMode mode,
          nenenib::application::WriteNaming naming) override
    {
        return files_.write(path, parts, mode, naming);
    }

    [[nodiscard]] std::expected<core::FilePath, nenenib::application::FileFailure>
    resolve(const core::FilePath &path) override
    {
        return files_.resolve(path);
    }

    [[nodiscard]] bool same_file(const core::FilePath &left,
                                 const core::FilePath &right) const override
    {
        return files_.same_file(left, right);
    }

    [[nodiscard]] bool folder_exists(const core::FilePath &folder) const override
    {
        return files_.folder_exists(folder);
    }

    [[nodiscard]] std::expected<nenenib::application::FileStamp, nenenib::application::FileFailure>
    stamp(const core::FilePath &path) const override
    {
        return files_.stamp(path);
    }

  private:
    adapters::Win32FileAdapter &files_;
    std::size_t limit_ = 0;
};

// (g) 退避の読み戻しの上限は退避の上限と同じ core の 1 つの値（ADR 0159 の決定 7）。
void verify_read_limit(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files)
{
    LimitRecordingFiles recording(files);
    adapters::Win32AutosaveAdapter limited(worker, recording, root_path(root_text));
    const auto listed = limited.remnants().value_or(std::vector<AutosaveRemnant>{});
    const auto seven = remnant_with(listed, 7);
    expect(seven.has_value() && limited.read(seven.value()).has_value(),
           "the remnant is read through the recording port");
    expect(recording.limit() == core::maximum_encoded_autosave_bytes,
           "reading a remnant back uses the largest encoded size of a 64 MiB body");
}

// (h) 計画が書ける最大の本文（UTF-8 で 64 MiB）を BOM つきで書いた退避は読み戻せる（ADR 0159 の
// 決定 7・#1095 のレビュー R1-2）。deadbee5 は奇数なので pid にならない。
void verify_read_back_at_limit(adapters::Win32FileAdapter &files,
                               adapters::Win32AutosaveAdapter &autosave)
{
    static_assert(core::maximum_encoded_autosave_bytes ==
                  core::maximum_decoded_document_bytes * 2U + 3U);
    make_folder(L"deadbee5");
    write_list(files, "deadbee5",
               {{AutosaveId{9}, std::nullopt, title_of("無題"), caret_at(1, 1)}});
    std::string body(core::byte_order_mark());
    body.append(core::maximum_decoded_document_bytes, 'a');
    write_body(files, "deadbee5", 9, body);
    const auto listed = autosave.remnants().value_or(std::vector<AutosaveRemnant>{});
    const auto nine = remnant_with(listed, 9);
    if (!nine.has_value())
    {
        expect(false, "the remnant at the limit is listed");
        return;
    }
    const auto read = autosave.read(nine.value());
    expect(read.has_value() && read.value().size() == body.size(),
           "a BOM body of exactly 64 MiB is read back whole");
    autosave.forget(nine.value());
    expect(!exists(std::wstring(root) + L"/deadbee5"), "the remnant at the limit is forgotten");
}

// (i) #1634: 落ちた前の process と同じ pid を引いた起動。前の process が自分と同じ pid のフォルダ
// に未保存の退避を残して落ちた所から始める（pid が自分と同じなら、前の process は必ず終わって
// いる）。前の版の形 `<pid>`（番号 1）と、今の形で作成時刻だけが違う `<pid>-<別の時刻>`（番号 2）の
// 2 つを置く。起動は両方を残骸として問い、自分の store と clear は前の退避に触れない。
// 直す前の HEAD（c970e47f）では最初の 3 件が落ちた（残骸が出ない・store が同じ番号の本文を上書き
// する・clear がフォルダごと消す）。
void leave_same_pid_remnants(adapters::Win32FileAdapter &files)
{
    const adapters::ProcessInstance self = adapters::current_process_instance();
    const std::string previous = std::format("{:x}", self.pid);
    const std::string earlier = std::format("{:x}-{:x}", self.pid, self.created + 1U);
    make_folder(std::wstring(previous.begin(), previous.end()));
    make_folder(std::wstring(earlier.begin(), earlier.end()));
    write_list(files, previous, {{AutosaveId{1}, std::nullopt, title_of("無題"), caret_at(1, 1)}});
    write_body(files, previous, 1, "unsaved before the crash");
    write_list(files, earlier, {{AutosaveId{2}, std::nullopt, title_of("無題"), caret_at(1, 1)}});
    write_body(files, earlier, 2, "unsaved in the same form");
}

// 番号 id の残骸の本文（無いか読めなければ空）。
std::string remnant_body(adapters::Win32AutosaveAdapter &autosave,
                         std::span<const AutosaveRemnant> remnants, std::uint64_t id)
{
    const auto remnant = remnant_with(remnants, id);
    if (!remnant.has_value())
    {
        return {};
    }
    const auto bytes = autosave.read(remnant.value());
    return bytes ? text_of(bytes.value()) : std::string{};
}

void verify_reused_process_id(adapters::Win32Worker &worker, adapters::Win32FileAdapter &files)
{
    leave_same_pid_remnants(files);
    {
        adapters::Win32AutosaveAdapter autosave(worker, files, root_path(root_text));
        const auto asked = autosave.remnants().value_or(std::vector<AutosaveRemnant>{});
        expect(remnant_with(asked, 1).has_value(),
               "the folder left by a dead process with the same pid is a remnant at start-up");
        expect(remnant_body(autosave, asked, 2) == "unsaved in the same form",
               "a folder of the same pid with another creation time is a remnant at start-up");
        autosave.store(snapshot(1, std::nullopt, "無題", "this process"));
        autosave.store(snapshot(2, std::nullopt, "無題", "this process"));
        drain(worker);
        expect(remnant_body(autosave, asked, 1) == "unsaved before the crash",
               "a store of the same id does not overwrite the previous process's body");
        expect(own_body(files, 1) == "this process", "the store goes to this start's own folder");
        autosave.clear();
        expect(!exists(own_folder()), "clear removes this start's own folder");
    }
    adapters::Win32AutosaveAdapter next(worker, files, root_path(root_text));
    const auto left = next.remnants().value_or(std::vector<AutosaveRemnant>{});
    expect(remnant_body(next, left, 1) == "unsaved before the crash",
           "a normal close does not remove the previous process's remnant");
    expect(remnant_body(next, left, 2) == "unsaved in the same form",
           "a normal close does not remove a remnant of the same pid in the new form");
    // 一度も store しなかった起動の clear は、自分のフォルダが無いので何も消さない。
    next.clear();
    expect(next.remnants().value_or(std::vector<AutosaveRemnant>{}).size() == 2,
           "clear without a store of its own removes nothing");
    for (const AutosaveRemnant &remnant : left)
    {
        next.forget(remnant);
    }
    const adapters::ProcessInstance self = adapters::current_process_instance();
    expect(!exists(std::format(L"{}/{:x}", root, self.pid)) &&
               !exists(std::format(L"{}/{:x}-{:x}", root, self.pid, self.created + 1U)),
           "forgetting the remnants removes the folders of both forms");
}

// 「pid → 作成時刻」の替え玉。8 は終わった、c は作成時刻 0x100 で生きている、10 は拒否する。
std::expected<std::uint64_t, adapters::ProcessQueryFailure>
scripted_created(std::uint32_t pid) noexcept
{
    if (pid == 0xcU)
    {
        return 0x100U;
    }
    return std::unexpected(pid == 0x10U ? adapters::ProcessQueryFailure::denied
                                        : adapters::ProcessQueryFailure::gone);
}

// 判定の表の 1 行。名前・残骸か・説明。
using NameRow = std::tuple<std::wstring_view, bool, const char *>;

// (j) 残骸の名前の判定（純関数・#1634）。自分は pid 0x20・作成時刻 0x500。
void verify_remnant_names()
{
    constexpr adapters::ProcessInstance self{0x20U, 0x500U};
    const std::array<NameRow, 19> rows{{
        {L"20-500", false, "this start's own folder is not a remnant"},
        {L"20-501", true, "the same pid with another creation time is a remnant"},
        {L"20", true, "the old form of the own pid is a remnant"},
        {L"8", true, "the old form of a gone pid is a remnant"},
        {L"8-1", true, "the new form of a gone pid is a remnant"},
        {L"c-100", false, "a live process with the same creation time is not a remnant"},
        {L"c-101", true, "a live process that reused the pid is a remnant"},
        {L"c", false, "the old form of a live pid is not a remnant"},
        {L"10-5", false, "a denied pid is not a remnant"},
        {L"10", false, "the old form of a denied pid is not a remnant"},
        {L"C-100", false, "upper case is outside the form"},
        {L"08-1", false, "a leading zero in the pid is outside the form"},
        {L"8-01", false, "a leading zero in the creation time is outside the form"},
        {L"8-", false, "an empty creation time is outside the form"},
        {L"-1", false, "an empty pid is outside the form"},
        {L"8-1-1", false, "a second dash is outside the form"},
        {L"100000000-1", false, "a pid over 32 bits is outside the form"},
        {L"8-10000000000000000", false, "a creation time over 64 bits is outside the form"},
        {L"8-1\u00e9", false, "a name with letters outside ASCII is outside the form"},
    }};
    for (const auto &[name, remnant, message] : rows)
    {
        expect(adapters::autosave_remnant_name(name, self, scripted_created) == remnant, message);
    }
    expect(adapters::autosave_folder(path_of("C:/a/autosave"), self) == "C:/a/autosave/20-500",
           "the own folder is named by the pid and the creation time in lower hex");
}

void verify_autosave()
{
    remove_tree(base);
    expect(CreateDirectoryW(base, nullptr) != 0, "the temporary folder is made");
    adapters::Win32Worker worker;
    adapters::Win32FileAdapter files;
    verify_product_limits(worker, files);
    {
        adapters::Win32AutosaveAdapter autosave(worker, files, root_path(root_text), INFINITE,
                                                INFINITE);
        verify_store(worker, files, autosave);
        verify_discard(worker, files, autosave);
        verify_flush(worker, files, autosave);
        verify_flush_limit(worker, files);
        verify_clear(worker, autosave);
    }
    verify_clear_limit(worker, files);
    verify_signals(worker, files);
    verify_failure(worker, files);
    {
        adapters::Win32AutosaveAdapter autosave(worker, files, root_path(root_text));
        verify_remnants(worker, files, autosave);
        verify_read_limit(worker, files);
        verify_read_and_forget(files, autosave);
        verify_remnant_versions(files, autosave);
        verify_shrinking_version_1(files, autosave);
        verify_read_back_at_limit(files, autosave);
        autosave.clear();
        expect(!exists(own_folder()), "clear removes the own folder again");
    }
    verify_reused_process_id(worker, files);
    verify_remnant_names();
    verify_list_versions();
    verify_list_names();
    remove_tree(base);
}
int run_tests(int argc, char **argv)
{
    const std::string_view scope = argc == 2 ? argv[1] : "";
    if (argc > 2 || (argc == 2 && scope != "--autosave"))
    {
        std::fprintf(stderr, "Unknown autosave test scope\n");
        return 1;
    }
    verify_autosave();
    std::printf("Autosave adapter: %zu checks, %zu failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
} // namespace

int main(int argc, char **argv)
{
    const auto directory = nenenib::tests::temporary_test_directory(L"autosave");
    if (!directory.has_value())
    {
        std::fprintf(stderr, "FAIL: the temporary test folder is not made (error %lu)\n",
                     static_cast<unsigned long>(directory.error()));
        return 1;
    }
    const int result = run_tests(argc, argv);
    nenenib::tests::remove_temporary_test_directory(directory.value());
    return result;
}
