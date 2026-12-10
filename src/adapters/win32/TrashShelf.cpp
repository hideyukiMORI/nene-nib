#include "TrashShelf.hpp"

#include <functional>
#include <mutex>
#include <utility>
#include <vector>

namespace nenenib::adapters::win32
{
void TrashShelf::bind(std::function<void()> arrived)
{
    const std::scoped_lock lock(mutex_);
    arrived_ = std::move(arrived);
}

void TrashShelf::close()
{
    const std::scoped_lock lock(mutex_);
    closed_ = true;
    arrived_ = nullptr;
}

void TrashShelf::deliver(Result result)
{
    std::function<void()> arrived;
    {
        const std::scoped_lock lock(mutex_);
        if (closed_)
        {
            return;
        }
        if (results_.empty())
        {
            arrived = arrived_;
        }
        results_.push_back(std::move(result));
    }
    // ロックの外で呼ぶ。合図の中から collect が呼ばれても止まらない。
    if (arrived)
    {
        arrived();
    }
}

std::vector<TrashShelf::Result> TrashShelf::take()
{
    const std::scoped_lock lock(mutex_);
    return std::exchange(results_, {});
}
} // namespace nenenib::adapters::win32
