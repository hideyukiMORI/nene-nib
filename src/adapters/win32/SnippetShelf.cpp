#include "SnippetShelf.hpp"

#include <utility>

namespace nenenib::adapters::win32
{
void SnippetShelf::bind(std::function<void()> arrived)
{
    bool waiting = false;
    {
        const std::scoped_lock lock(mutex_);
        arrived_ = arrived;
        waiting = !empty_locked();
    }
    // 結ぶ前に届いていた結果は、結んだときに知らせる（起動の箱で止まっている間に仕事が済む・#2514）。
    if (waiting && arrived)
    {
        arrived();
    }
}

void SnippetShelf::close()
{
    const std::scoped_lock lock(mutex_);
    closed_ = true;
    arrived_ = nullptr;
}

bool SnippetShelf::empty_locked() const noexcept
{
    return !book_.has_value() && opened_.empty();
}

// ロックの外で呼ぶ。合図の中から take が呼ばれても止まらない。
void SnippetShelf::signal(const std::function<void()> &arrived) const
{
    if (arrived)
    {
        arrived();
    }
}

void SnippetShelf::deliver(core::UserSnippetBook book)
{
    std::function<void()> arrived;
    {
        const std::scoped_lock lock(mutex_);
        if (closed_)
        {
            return;
        }
        if (empty_locked())
        {
            arrived = arrived_;
        }
        book_ = std::move(book);
    }
    signal(arrived);
}

void SnippetShelf::deliver_opened(Opened opened)
{
    std::function<void()> arrived;
    {
        const std::scoped_lock lock(mutex_);
        if (closed_)
        {
            return;
        }
        if (empty_locked())
        {
            arrived = arrived_;
        }
        opened_.push_back(opened);
    }
    signal(arrived);
}

std::optional<core::UserSnippetBook> SnippetShelf::take()
{
    const std::scoped_lock lock(mutex_);
    return std::exchange(book_, std::nullopt);
}

std::vector<SnippetShelf::Opened> SnippetShelf::take_opened()
{
    const std::scoped_lock lock(mutex_);
    return std::exchange(opened_, {});
}
} // namespace nenenib::adapters::win32
