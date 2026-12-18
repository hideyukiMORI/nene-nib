#include "Win32DocumentReader.hpp"

#include "BytesReservation.hpp"
#include "DocumentChunkRead.hpp"
#include "DocumentReadFinished.hpp"
#include "DocumentReadThread.hpp"
#include "FileFailure.hpp"
#include "FileHandle.hpp"
#include "FileStampAt.hpp"
#include "NativePath.hpp"
#include "OutsideDocumentRead.hpp"
#include "Utf16.hpp"

#include <windows.h>

#include <expected>
#include <new>
#include <stop_token>
#include <string>
#include <utility>
#include <variant>

namespace nenenib::adapters::win32
{
namespace
{
// 開いたハンドルの大きさ（同期の読みと同じく
// GetFileSizeEx・見てから開くまでに伸びた末尾を欠かない）。
// 見られなければ値なしで、同期の道が今の規則で断る。
[[nodiscard]] std::optional<std::uint64_t> opened_size(const FileHandle &file)
{
    LARGE_INTEGER size{};
    if (!file.valid() || GetFileSizeEx(file.get(), &size) == 0 || size.QuadPart < 0)
    {
        return std::nullopt;
    }
    return static_cast<std::uint64_t>(size.QuadPart);
}

// 揃った読みに印と実体の名前を添える（ADR 0202 の決定 1・ADR 0056 の 2026-12-18 の追補）。失敗と
// 進み具合には添えない。
[[nodiscard]] application::DocumentReadOutcome
stamped(application::DocumentReadOutcome outcome, std::optional<application::FileStamp> stamp,
        std::optional<application::FileIdentity> identity)
{
    auto *const finished = std::get_if<application::DocumentReadFinished>(&outcome);
    if (finished != nullptr && finished->document.has_value())
    {
        finished->document.value().stamp = stamp;
        finished->document.value().identity = std::move(identity);
    }
    return outcome;
}
// ディスクのファイルのハンドルだけから実体の名前を読む（ADR 0056 の 2026-12-18 の追補）。
[[nodiscard]] std::optional<application::FileIdentity> disk_identity(bool disk,
                                                                     const FileHandle &file)
{
    return disk ? file_identity_of(file) : std::nullopt;
}
} // namespace

Win32DocumentReader::Win32DocumentReader(Win32Worker &worker, application::FilePort &files,
                                         application::CodePagePort &code_pages,
                                         std::size_t synchronous_bytes, std::size_t chunk_bytes)
    : worker_(worker), code_pages_(code_pages), synchronous_(files, code_pages),
      synchronous_bytes_(synchronous_bytes), chunk_bytes_(chunk_bytes == 0 ? 1 : chunk_bytes),
      shelf_(std::make_shared<DocumentReadShelf>())
{
}

// 走っている塊は棚を持ったまま、次の塊で止める合図と知って戻る。合図はもう呼ばない。
Win32DocumentReader::~Win32DocumentReader()
{
    shelf_->close();
}

void Win32DocumentReader::bind(std::function<void()> arrived)
{
    shelf_->bind(std::move(arrived));
}

// 確保の失敗は呼んだスレッドの仕事の中で受けて値に変える（決定 6・#817 の形）。
application::DocumentReadOutcome
Win32DocumentReader::synchronous(const application::DocumentReadRequest &request)
{
    try
    {
        auto outcome = synchronous_.request(request);
        if (outcome.has_value())
        {
            return std::move(outcome).value();
        }
    }
    catch (const std::bad_alloc &)
    {
    }
    return application::DocumentReadFinished{
        request.ticket, std::unexpected(application::FileFailure::insufficient_memory)};
}

std::optional<application::DocumentReadOutcome>
Win32DocumentReader::request(application::DocumentReadRequest request)
{
    if (request.thread == application::DocumentReadThread::worker)
    {
        outside(std::move(request));
        return std::nullopt;
    }
    const std::wstring wide = core::to_utf16(request.path.text()).value_or(std::wstring{});
    if (wide.empty())
    {
        return synchronous(request);
    }
    // 開いたハンドルの大きさで同期か裏かを決める。開けない（無い・フォルダ・拒否）・大きさを
    // 見られない・小さい・上限を超えるファイルは、ハンドルを閉じて同期の道が今の規則で揃える。
    auto file = std::make_unique<FileHandle>(CreateFileW(native_path(wide).c_str(), GENERIC_READ,
                                                         FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                                         FILE_ATTRIBUTE_NORMAL, nullptr));
    // ディスクのファイルでなければ裏で読まない（同期の道の Win32FileAdapter::read が unreadable で
    // 断る・#1869 の段 L1 の再レビュー N2）。
    const bool disk = file->valid() && GetFileType(file->get()) == FILE_TYPE_DISK;
    const auto size = disk ? opened_size(*file) : std::nullopt;
    // 印は中身を読む前に同じハンドルで読む（ADR 0202 の決定 1）。同期の道は閉じて開き直すので、
    // 間に外で書かれると印は古く中身は新しい組になり、次の確かめで比べ直す側（安全な向き）へ外れる。
    const auto stamp = disk ? file_stamp_of(*file) : std::nullopt;
    // 実体の名前も同じハンドルで読む（ADR 0056 の 2026-12-18 の追補・開く回数を増やさない）。
    auto identity = disk_identity(disk, *file);
    const bool small = size.has_value() && size.value() <= synchronous_bytes_;
    if (!size.has_value() || small || size.value() > request.maximum_bytes)
    {
        file.reset();
        return stamped(synchronous(request), stamp, std::move(identity));
    }
    // 予約は UI スレッドで 1 回だけ（ADR 0141 の追補 10）。足りなければ頼まずに値で返す。
    std::optional<core::BytesReservation> reservation;
    try
    {
        reservation.emplace(
            core::BytesReservation::reserve(static_cast<std::size_t>(size.value())));
    }
    catch (const std::bad_alloc &)
    {
        return application::DocumentReadFinished{
            request.ticket, std::unexpected(application::FileFailure::insufficient_memory)};
    }
    shelf_->start(request.ticket);
    remember_marks(request.ticket, stamp, std::move(identity));
    worker_.post([job = DocumentChunkRead(shelf_, worker_, code_pages_, std::move(file),
                                          std::move(reservation).value(), request.ticket,
                                          size.value(), chunk_bytes_)](
                     const std::stop_token &stop) mutable { job.run(stop); });
    return std::nullopt;
}

// 外の変更の比べの読み（ADR 0202 の決定 4 と追補 4）。開くところから worker で行い、呼んだ
// スレッドではファイルに触れない。取り消された券と止める合図の後は読まない。
void Win32DocumentReader::outside(application::DocumentReadRequest request)
{
    shelf_->start(request.ticket);
    worker_.post(
        [shelf = shelf_, &code_pages = code_pages_,
         request = std::move(request)](const std::stop_token &stop)
        {
            if (stop.stop_requested() || !shelf->wanted(request.ticket))
            {
                return;
            }
            shelf->finish(outside_document_read(request, code_pages));
        });
}

// 裏で読む券の印と実体の名前を覚える（collect が添えて外す）。
void Win32DocumentReader::remember_marks(std::uint64_t ticket,
                                         std::optional<application::FileStamp> stamp,
                                         std::optional<application::FileIdentity> identity)
{
    if (stamp.has_value())
    {
        stamps_.insert_or_assign(ticket, stamp.value());
    }
    if (identity.has_value())
    {
        identities_.insert_or_assign(ticket, std::move(identity).value());
    }
}

void Win32DocumentReader::cancel(std::uint64_t ticket)
{
    shelf_->cancel(ticket);
    stamps_.erase(ticket);
    identities_.erase(ticket);
}

// 裏で揃った読みには、頼んだときにハンドルから読んだ印と実体の名前を添える（ADR 0202 の決定 1・
// ADR 0056 の 2026-12-18 の追補）。
std::vector<application::DocumentReadOutcome> Win32DocumentReader::collect()
{
    auto outcomes = shelf_->take();
    for (auto &outcome : outcomes)
    {
        const auto *const finished = std::get_if<application::DocumentReadFinished>(&outcome);
        if (finished == nullptr)
        {
            continue;
        }
        const std::uint64_t ticket = finished->ticket;
        const auto stamp = stamps_.extract(ticket);
        auto identity = identities_.extract(ticket);
        if (stamp.empty() && identity.empty())
        {
            continue;
        }
        outcome = stamped(
            std::move(outcome), stamp.empty() ? std::nullopt : std::optional{stamp.mapped()},
            identity.empty() ? std::nullopt : std::optional{std::move(identity.mapped())});
    }
    return outcomes;
}
} // namespace nenenib::adapters::win32
