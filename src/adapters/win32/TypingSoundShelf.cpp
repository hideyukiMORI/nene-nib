#include "TypingSoundShelf.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace nenenib::adapters::win32
{
void TypingSoundShelf::bind(std::function<void()> arrived)
{
    bool waiting = false;
    {
        const std::scoped_lock lock(mutex_);
        arrived_ = arrived;
        waiting = result_.has_value();
    }
    // 結ぶ前に届いていた結果は、結んだときに知らせる（起動の箱で止まっている間に準備が済む）。
    if (waiting && arrived)
    {
        arrived();
    }
}

void TypingSoundShelf::close()
{
    // 置いてあった箱はロックの外で壊す。
    std::optional<TypingSoundDeck::Opened> left;
    const std::scoped_lock lock(mutex_);
    closed_ = true;
    arrived_ = nullptr;
    left = std::exchange(result_, std::nullopt);
}

std::unique_ptr<TypingSoundDeck> TypingSoundShelf::expect(std::uint64_t serial)
{
    const std::scoped_lock lock(mutex_);
    serial_ = serial;
    auto left = std::exchange(result_, std::nullopt);
    return left.has_value() && left.value().has_value() ? std::move(left.value().value()) : nullptr;
}

bool TypingSoundShelf::expects(std::uint64_t serial)
{
    const std::scoped_lock lock(mutex_);
    return !closed_ && serial_ == serial;
}

void TypingSoundShelf::deliver(std::uint64_t serial, TypingSoundDeck::Opened result)
{
    std::function<void()> arrived;
    {
        // 置くのと合図を読むのは同じロックの中（間に bind が入ると 2 回知らせる）。受けない箱は
        // 引数のまま、ロックの外で壊れる。
        const std::scoped_lock lock(mutex_);
        if (closed_ || serial_ != serial)
        {
            return;
        }
        result_ = std::move(result);
        arrived = arrived_;
    }
    // ロックの外で呼ぶ。合図の中から collect が呼ばれても止まらない。
    if (arrived)
    {
        arrived();
    }
}

std::optional<TypingSoundDeck::Opened> TypingSoundShelf::take()
{
    const std::scoped_lock lock(mutex_);
    return std::exchange(result_, std::nullopt);
}
} // namespace nenenib::adapters::win32
