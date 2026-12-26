#include "Win32TypingSound.hpp"
#include "TypingSoundMaterial.hpp"

#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <utility>

namespace nenenib::adapters::win32
{
using application::TypingSoundState;

Win32TypingSound::Win32TypingSound(Win32Worker &worker, TypingSoundSource source)
    : worker_(worker), source_(source), shelf_(std::make_shared<TypingSoundShelf>())
{
}

// 合図はもう呼ばない。手元と棚の箱は、ここ（持ち主の UI スレッド）で壊れる。走っている仕事は棚を
// 持ったまま終わり、持っている箱を worker で壊す。まだ走っていない仕事の箱は ~Win32Worker が
// 壊す（ADR 0211 の決定 3）。
Win32TypingSound::~Win32TypingSound()
{
    shelf_->close();
}

void Win32TypingSound::bind(std::function<void()> arrived)
{
    shelf_->bind(std::move(arrived));
}

void Win32TypingSound::retire()
{
    resting_ = false;
    discard(shelf_->expect(++serial_));
    discard(std::exchange(deck_, nullptr));
}

void Win32TypingSound::discard(std::unique_ptr<TypingSoundDeck> deck)
{
    if (deck != nullptr)
    {
        worker_.post([old = std::move(deck)](const std::stop_token &) mutable { old.reset(); });
    }
}

// 前の箱を壊す仕事が先に載るので、engine は 1 度に 1 個。
TypingSoundState Win32TypingSound::prepare(core::TypingSoundKind kind)
{
    if (source_.material() == core::TypingSoundMaterial::absent)
    {
        return TypingSoundState::no_material;
    }
    retire();
    asked_ = false;
    absence_ = TypingSoundState::preparing;
    worker_.post(
        [shelf = shelf_, source = source_, serial = serial_, kind](const std::stop_token &stop)
        {
            // 待っている間に次の頼みが来ていれば作らない。
            if (stop.stop_requested() || !shelf->expects(serial))
            {
                return;
            }
            const auto waves = source.waves(kind);
            shelf->deliver(serial, waves.has_value() ? TypingSoundDeck::open(waves.value())
                                                     : std::unexpected(TypingSoundState::failed));
        });
    return absence_;
}

TypingSoundState Win32TypingSound::play(core::TypingSound sound)
{
    asked_ = true;
    if (deck_ == nullptr)
    {
        return absence_;
    }
    // 休んだ後の最初の 1 打は鳴らさずに起こす（StartEngine は 10 ms 近く掛かる・段 S0 の実測）。
    if (resting_)
    {
        resume();
        return absence_;
    }
    const TypingSoundState answer = deck_->play(sound);
    if (answer != TypingSoundState::ready)
    {
        retire();
        absence_ = answer;
    }
    return answer;
}

void Win32TypingSound::rest()
{
    if (!std::exchange(asked_, false) && deck_ != nullptr && !resting_)
    {
        pause();
    }
}

void Win32TypingSound::pause()
{
    resting_ = true;
    absence_ = TypingSoundState::preparing;
    worker_.post(
        [shelf = shelf_, serial = serial_, deck = std::move(deck_)](const std::stop_token &) mutable
        {
            deck->pause();
            shelf->deliver(serial, std::move(deck));
        });
}

void Win32TypingSound::resume()
{
    resting_ = false;
    absence_ = TypingSoundState::preparing;
    worker_.post(
        [shelf = shelf_, serial = serial_, deck = std::move(deck_)](const std::stop_token &) mutable
        {
            if (deck->resume())
            {
                shelf->deliver(serial, std::move(deck));
                return;
            }
            deck.reset();
            shelf->deliver(serial, std::unexpected(TypingSoundState::failed));
        });
}

std::optional<TypingSoundState> Win32TypingSound::collect()
{
    auto result = shelf_->take();
    if (!result.has_value())
    {
        return std::nullopt;
    }
    if (!result.value().has_value())
    {
        absence_ = result.value().error();
        return absence_;
    }
    deck_ = std::move(result.value().value());
    return TypingSoundState::ready;
}

void Win32TypingSound::release()
{
    retire();
    asked_ = false;
    absence_ = TypingSoundState::no_material;
}
} // namespace nenenib::adapters::win32
