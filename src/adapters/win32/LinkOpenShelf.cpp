#include "LinkOpenShelf.hpp"

#include <functional>
#include <mutex>
#include <utility>
#include <vector>

namespace nenenib::adapters::win32
{
void LinkOpenShelf::bind(std::function<void()> arrived)
{
    bool waiting = false;
    {
        const std::scoped_lock lock(mutex_);
        arrived_ = arrived;
        waiting = !results_.empty();
    }
    // 結ぶ前に届いていた結果は、結んだときに知らせる（起動の箱で止まっている間に仕事が済む・#2514）。
    if (waiting && arrived)
    {
        arrived();
    }
}

void LinkOpenShelf::close()
{
    const std::scoped_lock lock(mutex_);
    closed_ = true;
    arrived_ = nullptr;
}

void LinkOpenShelf::deliver(Result result)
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
        results_.push_back(result);
    }
    // ロックの外で呼ぶ。合図の中から collect が呼ばれても止まらない。
    if (arrived)
    {
        arrived();
    }
}

std::vector<LinkOpenShelf::Result> LinkOpenShelf::take()
{
    const std::scoped_lock lock(mutex_);
    return std::exchange(results_, {});
}
} // namespace nenenib::adapters::win32
