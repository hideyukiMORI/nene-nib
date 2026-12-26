#pragma once

#include "TypingSoundDeck.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>

namespace nenenib::adapters::win32
{
// タイプライターの音の仕事と UI スレッドが engine の箱を受け渡す棚（ADR 0211 の決定 3・RevealShelf
// と 同じ形）。ロックを持つのは値の出し入れの間だけで、engine
// の呼び出しの間は持たない。頼みには通し
// 番号が付き、いまの番号でない結果は受け取らない（箱は渡した仕事のスレッドで壊れる）。仕事が
// shared_ptr で持つので、adapter が先に壊れても残る。
class TypingSoundShelf final
{
  public:
    TypingSoundShelf() = default;

    void bind(std::function<void()> arrived);
    // 以後の結果を受けず、合図も呼ばない（adapter が壊れるとき）。
    void close();
    // 待つ頼みを serial に替える。前の頼みの取り残しの箱があれば返す（呼ぶ側が worker で壊す）。
    [[nodiscard]] std::unique_ptr<TypingSoundDeck> expect(std::uint64_t serial);
    // serial の頼みをまだ待っているか。
    [[nodiscard]] bool expects(std::uint64_t serial);
    // 結果を置いて合図を呼ぶ。待っていない頼みの結果は置かずに壊す。
    void deliver(std::uint64_t serial, TypingSoundDeck::Opened result);
    [[nodiscard]] std::optional<TypingSoundDeck::Opened> take();

  private:
    [[nodiscard]] bool stored(std::uint64_t serial, TypingSoundDeck::Opened &result);

    std::mutex mutex_;
    bool closed_ = false;
    std::uint64_t serial_ = 0;
    std::optional<TypingSoundDeck::Opened> result_;
    std::function<void()> arrived_;
};
} // namespace nenenib::adapters::win32
