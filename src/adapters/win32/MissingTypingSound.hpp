#pragma once

#include "TypingSound.hpp"
#include "TypingSoundKind.hpp"
#include "TypingSoundPort.hpp"
#include "TypingSoundState.hpp"

namespace nenenib::adapters::win32
{
// 音の入っていないビルドのタイプライターの音（ADR 0211・#2249 の段 S1）。available が偽なので
// controller はほかの口を呼ばない。音を鳴らす実装は段 S2 で足す。
class MissingTypingSound final : public application::TypingSoundPort
{
  public:
    [[nodiscard]] bool available() const noexcept override
    {
        return false;
    }
    [[nodiscard]] application::TypingSoundState prepare(core::TypingSoundKind /*kind*/) override
    {
        return application::TypingSoundState::no_material;
    }
    [[nodiscard]] application::TypingSoundState play(core::TypingSound /*sound*/) override
    {
        return application::TypingSoundState::no_material;
    }
    void release() override {}
};
} // namespace nenenib::adapters::win32
