#include "FileStampShelf.hpp"

#include <functional>
#include <mutex>
#include <utility>
#include <vector>

namespace nenenib::adapters::win32
{
void FileStampShelf::bind(std::function<void()> arrived)
{
    bool waiting = false;
    {
        const std::scoped_lock lock(mutex_);
        arrived_ = arrived;
        waiting = !batches_.empty();
    }
    // 結ぶ前に届いていた結果は、結んだときに知らせる（起動の箱で止まっている間に仕事が済む・#2514）。
    if (waiting && arrived)
    {
        arrived();
    }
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
