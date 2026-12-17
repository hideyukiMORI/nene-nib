#include "Win32FileStampAdapter.hpp"

#include "FileFailure.hpp"
#include "FileStampAt.hpp"
#include "FileStampTarget.hpp"
#include "Utf16.hpp"

#include <expected>
#include <memory>
#include <stop_token>
#include <utility>
#include <vector>

namespace nenenib::adapters::win32
{
application::FileStampBatch file_stamps_on_disk(const application::FileStampRequest &request,
                                                const std::stop_token &stop)
{
    application::FileStampBatch batch{request.ticket, {}};
    batch.stamps.reserve(request.targets.size());
    for (const application::FileStampTarget &target : request.targets)
    {
        if (stop.stop_requested())
        {
            break;
        }
        const auto wide = core::to_utf16(target.second.text());
        batch.stamps.emplace_back(
            target.first, wide.has_value() ? file_stamp_at(wide.value())
                                           : std::unexpected(application::FileFailure::unreadable));
    }
    return batch;
}

Win32FileStampAdapter::Win32FileStampAdapter(Win32Worker &worker)
    : worker_(worker), shelf_(std::make_shared<FileStampShelf>())
{
}

// 走っている仕事は棚を持ったまま終わる。合図はもう呼ばない。
Win32FileStampAdapter::~Win32FileStampAdapter()
{
    shelf_->close();
}

void Win32FileStampAdapter::bind(std::function<void()> arrived)
{
    shelf_->bind(std::move(arrived));
}

// 止める合図が来ていれば答えを置かない（窓が閉じていく）。
void Win32FileStampAdapter::check(application::FileStampRequest request)
{
    worker_.post(
        [shelf = shelf_, request = std::move(request)](const std::stop_token &stop)
        {
            auto batch = file_stamps_on_disk(request, stop);
            if (stop.stop_requested())
            {
                return;
            }
            shelf->deliver(std::move(batch));
        });
}

std::vector<application::FileStampBatch> Win32FileStampAdapter::collect()
{
    return shelf_->take();
}
} // namespace nenenib::adapters::win32
