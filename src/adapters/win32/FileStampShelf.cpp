#include "FileStampShelf.hpp"

#include <functional>
#include <mutex>
#include <utility>
#include <vector>

namespace nenenib::adapters::win32
{
void FileStampShelf::bind(std::function<void()> arrived)
{
    const std::scoped_lock lock(mutex_);
    arrived_ = std::move(arrived);
}

void FileStampShelf::close()
{
    const std::scoped_lock lock(mutex_);
    closed_ = true;
    arrived_ = nullptr;
}

void FileStampShelf::deliver(application::FileStampBatch batch)
{
    std::function<void()> arrived;
    {
        const std::scoped_lock lock(mutex_);
        if (closed_)
        {
            return;
        }
        if (batches_.empty())
        {
            arrived = arrived_;
        }
        batches_.push_back(std::move(batch));
    }
    // ロックの外で呼ぶ。合図の中から collect が呼ばれても止まらない。
    if (arrived)
    {
        arrived();
    }
}

std::vector<application::FileStampBatch> FileStampShelf::take()
{
    const std::scoped_lock lock(mutex_);
    return std::exchange(batches_, {});
}
} // namespace nenenib::adapters::win32
