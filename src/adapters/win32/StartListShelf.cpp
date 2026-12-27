#include "StartListShelf.hpp"

#include <utility>

namespace nenenib::adapters::win32
{
void StartListShelf::bind(std::function<void()> arrived)
{
    bool waiting = false;
    {
        const std::scoped_lock lock(mutex_);
        arrived_ = arrived;
        waiting = lists_.has_value();
    }
    // 結ぶ前に届いていた結果は、結んだときに知らせる（起動の箱で止まっている間に仕事が済む・#2514）。
    if (waiting && arrived)
    {
        arrived();
    }
}

void StartListShelf::close()
{
    const std::scoped_lock lock(mutex_);
    closed_ = true;
    arrived_ = nullptr;
}

void StartListShelf::deliver(application::StartLists lists)
{
    std::function<void()> arrived;
    {
        const std::scoped_lock lock(mutex_);
        if (closed_)
        {
            return;
        }
        if (!lists_.has_value())
        {
            arrived = arrived_;
        }
        lists_ = std::move(lists);
    }
    // ロックの外で呼ぶ。合図の中から collect が呼ばれても止まらない。
    if (arrived)
    {
        arrived();
    }
}

std::optional<application::StartLists> StartListShelf::take()
{
    const std::scoped_lock lock(mutex_);
    return std::exchange(lists_, std::nullopt);
}
} // namespace nenenib::adapters::win32
