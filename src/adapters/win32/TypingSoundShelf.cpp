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
    const std::scoped_lock lock(mutex_);
    arrived_ = std::move(arrived);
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

bool TypingSoundShelf::stored(std::uint64_t serial, TypingSoundDeck::Opened &result)
{
    const std::scoped_lock lock(mutex_);
    if (closed_ || serial_ != serial)
    {
        return false;
    }
    result_ = std::move(result);
    return true;
}

void TypingSoundShelf::deliver(std::uint64_t serial, TypingSoundDeck::Opened result)
{
    if (!stored(serial, result))
    {
        return;
    }
    std::function<void()> arrived;
    {
        const std::scoped_lock lock(mutex_);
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
