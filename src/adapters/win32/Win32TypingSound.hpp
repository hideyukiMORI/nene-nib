#pragma once

#include "TypingSound.hpp"
#include "TypingSoundDeck.hpp"
#include "TypingSoundKind.hpp"
#include "TypingSoundPort.hpp"
#include "TypingSoundShelf.hpp"
#include "TypingSoundSource.hpp"
#include "TypingSoundState.hpp"
#include "Win32Worker.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

namespace nenenib::adapters::win32
{
// タイプライターの音を鳴らす本物（ADR 0211・#2249 の段 S2）。準備・休み・再開・破棄は worker
// の仕事で（破棄だけは、オンのまま終わるとき UI スレッド）、鳴らす呼び出しだけを UI
// スレッドがする。engine の箱はいつもどちらか一方のスレッドだけが持ち、仕事に
// 渡している間の音は捨てる（待たない・ためない）。音の入っていないビルドでは、仕事も DLL
// の読み込みも 1 つも起こさない。
class Win32TypingSound final : public application::TypingSoundPort
{
  public:
    Win32TypingSound(Win32Worker &worker, TypingSoundSource source);
    ~Win32TypingSound() override;
    Win32TypingSound(const Win32TypingSound &) = delete;
    Win32TypingSound(Win32TypingSound &&) = delete;
    Win32TypingSound &operator=(const Win32TypingSound &) = delete;
    Win32TypingSound &operator=(Win32TypingSound &&) = delete;

    // 合図は worker のスレッドから、準備・休み・再開の結果が届くたびに呼ばれる。結ぶ前に
    // 届いていた結果があれば、bind の中から 1 回呼ぶ。
    void bind(std::function<void()> arrived);
    [[nodiscard]] application::TypingSoundState prepare(core::TypingSoundKind kind) override;
    [[nodiscard]] application::TypingSoundState play(core::TypingSound sound) override;
    void rest() override;
    [[nodiscard]] std::optional<application::TypingSoundState> collect() override;
    void release() override;

  private:
    // 手元と棚の箱を worker に渡して壊し、待つ頼みを新しい番号に替える。
    void retire();
    void discard(std::unique_ptr<TypingSoundDeck> deck);
    void pause();
    void resume();

    Win32Worker &worker_;
    TypingSoundSource source_;
    std::shared_ptr<TypingSoundShelf> shelf_;
    std::unique_ptr<TypingSoundDeck> deck_;
    // 箱が手元に無い間の答え（準備の途中・仕事に渡している・開けなかった）。
    application::TypingSoundState absence_ = application::TypingSoundState::no_material;
    std::uint64_t serial_ = 0;
    // 箱の engine は止まっているか（止まっていても鳴らす呼び出しは成功を返すので、ここで覚える）。
    bool resting_ = false;
    // 前の rest の後に鳴らす頼みがあったか。
    bool asked_ = false;
};
} // namespace nenenib::adapters::win32
