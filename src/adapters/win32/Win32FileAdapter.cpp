#include "Win32FileAdapter.hpp"

#include "AbsolutePath.hpp"
#include "CompleteFileRead.hpp"
#include "FileHandle.hpp"
#include "FileStampAt.hpp"
#include "NativePath.hpp"
#include "PlacementCleanup.hpp"
#include "SymbolicLinks.hpp"
#include "TemporaryFiles.hpp"
#include "Utf16.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
using Failure = application::FileFailure;
using Mode = application::FileWriteMode;
using Stamped = std::expected<std::optional<application::FileStamp>, Failure>;

// WriteFile が 1 回に受け取れるのは DWORD の分まで。上限ではなく分割で書く（決定 6）。
constexpr std::size_t write_chunk_bytes = 32U * 1024U * 1024U;
// 同じ名前が既にあれば（プロセス ID の再利用）連番を進めて試す回数（ADR 0135 の決定 2）。
constexpr std::uint32_t temporary_attempts = 8;

// UTF-8 の経路を Win32 の UTF-16 へ。変換そのものは core::to_utf16 ただ 1 本（CPP-014）。
// 変換できない経路は空になり、呼び出し側が not_found / unwritable で断る（Issue #13）。
[[nodiscard]] std::wstring widen(std::string_view utf8)
{
    return core::to_utf16(utf8).value_or(std::wstring{});
}

[[nodiscard]] Failure failure_of(DWORD error, Failure fallback) noexcept
{
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ||
        error == ERROR_INVALID_NAME)
    {
        return Failure::not_found;
    }
    if (error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION)
    {
        return Failure::access_denied;
    }
    return fallback;
}

[[nodiscard]] bool directory(const std::wstring &path)
{
    const DWORD attributes = GetFileAttributesW(native_path(path).c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

[[nodiscard]] std::expected<core::SealedBytes, Failure> read_all(const FileHandle &file,
                                                                 std::size_t maximum_bytes)
{
    LARGE_INTEGER size{};
    if (GetFileSizeEx(file.get(), &size) == 0)
    {
        return std::unexpected(Failure::unreadable);
    }
    // 大きさを見てから読む。上限を超えるファイルは 1 バイトも抱えない（決定 12）。
    if (size.QuadPart < 0 || static_cast<unsigned long long>(size.QuadPart) > maximum_bytes)
    {
        return std::unexpected(Failure::too_large);
    }
    const auto requested = static_cast<std::size_t>(size.QuadPart);
    return complete_file_read(
        requested,
        [&file](std::span<char> target) noexcept -> std::expected<std::size_t, Failure>
        {
            DWORD done = 0;
            if (ReadFile(file.get(), target.data(), static_cast<DWORD>(target.size()), &done,
                         nullptr) == 0)
            {
                return std::unexpected(Failure::unreadable);
            }
            return static_cast<std::size_t>(done);
        });
}

[[nodiscard]] std::expected<void, Failure> write_all(const FileHandle &file, std::string_view bytes)
{
    std::size_t written = 0;
    while (written < bytes.size())
    {
        const std::string_view part = bytes.substr(written, write_chunk_bytes);
        DWORD done = 0;
        if (WriteFile(file.get(), part.data(), static_cast<DWORD>(part.size()), &done, nullptr) ==
                0 ||
            done != part.size())
        {
            return std::unexpected(Failure::unwritable);
        }
        written += done;
    }
    return {};
}

[[nodiscard]] std::expected<void, Failure> write_parts(const FileHandle &file,
                                                       std::span<const std::string_view> parts)
{
    for (const std::string_view part : parts)
    {
        const auto written = write_all(file, part);
        if (!written)
        {
            return written;
        }
    }
    // 全断片の後に1回だけ届かせる。置換前なので失敗しても元は残る（ADR 0119）。
    if (FlushFileBuffers(file.get()) == 0)
    {
        return std::unexpected(Failure::unwritable);
    }
    return {};
}

// 作れなかった一時ファイルは自分のものではないので消さない（ADR 0067）。名前が既にあれば
// false を返し、呼び出し側が次の連番で試す（ADR 0135 の決定 2）。
[[nodiscard]] std::expected<bool, Failure> refused_creation(DWORD error) noexcept
{
    if (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS)
    {
        return false;
    }
    return std::unexpected(failure_of(error, Failure::unwritable));
}

// どのモードでも CREATE_NEW・共有 0 で作り、全断片を書いて閉じる（ADR 0135 の決定 2）。
// 書けたら true、名前が既にあれば false。
[[nodiscard]] std::expected<bool, Failure>
written_temporary(const std::wstring &temporary, std::span<const std::string_view> parts)
{
    std::expected<void, Failure> written;
    {
        const FileHandle file(CreateFileW(native_path(temporary).c_str(), GENERIC_WRITE, 0, nullptr,
                                          CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (!file.valid())
        {
            return refused_creation(GetLastError());
        }
        written = write_parts(file, parts);
    }
    if (!written)
    {
        DeleteFileW(native_path(temporary).c_str());
        return std::unexpected(written.error());
    }
    return true;
}

// 既存なら ReplaceFileW が属性と ACL を保ったまま入れ替え、無ければ MoveFileExW で置く（決定 6）。
// 在るかは write の入口で 1 回だけ読んだ答え（#2329）。一時ファイルを書く間に外で消えていたら
// （ERROR_FILE_NOT_FOUND）、前の形（置く直前に在るかを読む）と同じく MoveFileExW で置く。
[[nodiscard]] bool replaced(const std::wstring &target, const std::wstring &temporary, bool present)
{
    const std::wstring native_target = native_path(target);
    const std::wstring native_temporary = native_path(temporary);
    if (present)
    {
        if (ReplaceFileW(native_target.c_str(), native_temporary.c_str(), nullptr,
                         REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr) != 0)
        {
            return true;
        }
        if (GetLastError() != ERROR_FILE_NOT_FOUND)
        {
            return false;
        }
    }
    return MoveFileExW(native_temporary.c_str(), native_target.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}
[[nodiscard]] bool placed(const std::wstring &target, const std::wstring &temporary, Mode mode,
                          bool present)
{
    switch (mode)
    {
    case Mode::replace:
        return replaced(target, temporary, present);
    case Mode::create_new:
        return MoveFileExW(native_path(temporary).c_str(), native_path(target).c_str(),
                           MOVEFILE_WRITE_THROUGH) != 0;
    }
    std::unreachable();
}

[[nodiscard]] Failure placement_failure(DWORD error, Mode mode) noexcept
{
    if (mode == Mode::create_new && (error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS))
    {
        return Failure::already_exists;
    }
    return Failure::unwritable;
}

// 置けなかった後の始末（ADR 0135 の追補・#1689）。新しいバイト列がディスクのどこにも無くなる
// 始末はしない。置き直しが通れば保存は成功、通らなければ一時ファイルを残して失敗を返す。
[[nodiscard]] std::expected<void, Failure> cleaned_after_failure(const std::wstring &target,
                                                                 const std::wstring &temporary,
                                                                 PlacementCleanup cleanup,
                                                                 Failure failure)
{
    switch (cleanup)
    {
    case PlacementCleanup::remove_temporary:
        DeleteFileW(native_path(temporary).c_str());
        return std::unexpected(failure);
    case PlacementCleanup::move_temporary:
        if (MoveFileExW(native_path(temporary).c_str(), native_path(target).c_str(),
                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0)
        {
            return {};
        }
        return std::unexpected(failure);
    case PlacementCleanup::keep_temporary:
        return std::unexpected(failure);
    }
    std::unreachable();
}

// 一時ファイルを保存先の名前へ置く。置けなければ失敗の番号で始末を決める（追補・#1689）。
[[nodiscard]] std::expected<void, Failure>
placed_temporary(const std::wstring &target, const std::wstring &temporary, Mode mode, bool present)
{
    if (!placed(target, temporary, mode, present))
    {
        const DWORD error = GetLastError();
        return cleaned_after_failure(target, temporary, placement_cleanup(error, mode),
                                     placement_failure(error, mode));
    }
    return {};
}

// 前の保存が残した一時ファイルは、置き換えが成功した後に回収する。失敗が続く間は、残した一時
// ファイル（新しいバイト列の写し）を消さない（ADR 0135 の決定 3 と追補・#1689）。成功したら
// 置いたファイルの印を読んで添える（ADR 0202 の決定 1・読めなければ値なしで保存は成功のまま）。
// 回収は置いた経路（リンクなら実体）で、印は保存先の経路で file_stamp_at の 1 本から読む（保存の
// 前の確かめと同じ読み方・#2329）。普通のファイルでは 2 つは同じ経路。
[[nodiscard]] Stamped reclaimed_after_success(std::expected<void, Failure> placement,
                                              const std::wstring &place, const std::wstring &target)
{
    if (!placement)
    {
        return std::unexpected(placement.error());
    }
    reclaim_temporaries_of(place);
    const auto stamp = file_stamp_at(target);
    if (!stamp)
    {
        return std::optional<application::FileStamp>{};
    }
    return std::optional{stamp.value()};
}

// 置く経路（#2329）。シンボリックリンクなら実体の経路、そうでなければ保存先のまま。attributes は
// write の入口で 1 回だけ読んだ保存先の属性。実体を求められなければ空。
[[nodiscard]] std::wstring placement_target(const std::wstring &target, DWORD attributes)
{
    if (!symbolic_link(target, attributes))
    {
        return target;
    }
    return linked_target(target);
}

// 置く経路にファイルが在るか。保存先のままなら入口の答えを使い、OS に問い直さない（リンクの
// 実体だけを読む）。
[[nodiscard]] bool present_at(const std::wstring &place, const std::wstring &target,
                              DWORD attributes)
{
    if (place == target)
    {
        return attributes != INVALID_FILE_ATTRIBUTES;
    }
    return GetFileAttributesW(native_path(place).c_str()) != INVALID_FILE_ATTRIBUTES;
}

// 一時ファイルを書いて置く。名前が既にあれば次の連番で試す（ADR 0135 の決定 2）。置き換えの直前に、
// 一時ファイルがこのプロセスのこの連番のものかを名前で確かめる（決定 4）。
[[nodiscard]] std::expected<void, Failure> written_through(const std::wstring &place,
                                                           std::span<const std::string_view> parts,
                                                           Mode mode, bool present)
{
    for (std::uint32_t attempt = 0; attempt < temporary_attempts; ++attempt)
    {
        const std::uint32_t sequence = next_temporary_sequence();
        const std::wstring temporary = temporary_name(place, sequence);
        const auto written = written_temporary(temporary, parts);
        if (!written)
        {
            return std::unexpected(written.error());
        }
        if (!written.value())
        {
            continue;
        }
        if (!owned_temporary(temporary, place, sequence))
        {
            return std::unexpected(Failure::unwritable);
        }
        return placed_temporary(place, temporary, mode, present);
    }
    return std::unexpected(Failure::unwritable);
}
} // namespace

std::expected<core::SealedBytes, Failure> Win32FileAdapter::read(const core::FilePath &path,
                                                                 std::size_t maximum_bytes)
{
    const std::wstring wide = widen(path.text());
    if (wide.empty())
    {
        return std::unexpected(Failure::not_found);
    }
    // フォルダは CreateFileW が access_denied で断るが、理由としては「読めない」が正しい。
    if (directory(wide))
    {
        return std::unexpected(Failure::unreadable);
    }
    const FileHandle file(CreateFileW(native_path(wide).c_str(), GENERIC_READ, FILE_SHARE_READ,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file.valid())
    {
        return std::unexpected(failure_of(GetLastError(), Failure::unreadable));
    }
    // ディスクのファイルだけを読む（装置・名前付きパイプ・コンソールは読まずに unreadable・画像の
    // 読み ImageFileRead と同じ確かめ・#1869 の段 L1 の再レビュー N2）。Ctrl+O・起動引数・一覧・
    // リンクの開く道の全部に効く。
    if (GetFileType(file.get()) != FILE_TYPE_DISK)
    {
        return std::unexpected(Failure::unreadable);
    }
    return read_all(file, maximum_bytes);
}

Stamped Win32FileAdapter::write(const core::FilePath &path, std::span<const std::string_view> parts,
                                Mode mode)
{
    const std::wstring target = widen(path.text());
    if (target.empty())
    {
        return std::unexpected(Failure::unwritable);
    }
    // 保存先の属性は 1 回だけ読む（新規保存の「既に在る」・置き換えの「在るか」・リンクの見分け）。
    const DWORD attributes = GetFileAttributesW(native_path(target).c_str());
    if (mode == Mode::create_new && attributes != INVALID_FILE_ATTRIBUTES)
    {
        return std::unexpected(Failure::already_exists);
    }
    // シンボリックリンクなら実体を置き換える（#2329）。一時ファイル・回収・印は全部実体の経路で。
    const std::wstring place = placement_target(target, attributes);
    if (place.empty())
    {
        return std::unexpected(Failure::unwritable);
    }
    return reclaimed_after_success(
        written_through(place, parts, mode, present_at(place, target, attributes)), place, target);
}

std::expected<core::FilePath, Failure> Win32FileAdapter::resolve(const core::FilePath &path)
{
    auto absolute = absolute_file_path(widen(path.text()));
    if (!absolute.has_value())
    {
        return std::unexpected(Failure::unwritable);
    }
    return std::move(absolute).value();
}

bool Win32FileAdapter::same_file(const core::FilePath &left, const core::FilePath &right) const
{
    const std::wstring first = widen(left.text());
    const std::wstring second = widen(right.text());
    if (first.empty() || second.empty())
    {
        return false;
    }
    return CompareStringOrdinal(first.c_str(), static_cast<int>(first.size()), second.c_str(),
                                static_cast<int>(second.size()), TRUE) == CSTR_EQUAL;
}

bool Win32FileAdapter::folder_exists(const core::FilePath &folder) const
{
    const std::wstring wide = widen(folder.text());
    if (wide.empty())
    {
        return false;
    }
    const DWORD attributes = GetFileAttributesW(wide.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::expected<application::FileStamp, Failure>
Win32FileAdapter::stamp(const core::FilePath &path) const
{
    return file_stamp_at(widen(path.text()));
}
} // namespace nenenib::adapters::win32
