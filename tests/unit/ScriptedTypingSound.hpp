#pragma once

#include "TypingSound.hpp"
#include "TypingSoundKind.hpp"
#include "TypingSoundPort.hpp"
#include "TypingSoundState.hpp"

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace nenenib::tests
{
// タイプライターの音の替え玉（ADR 0211）。音を出さず、準備の種類・鳴らした音・放した回数を覚える。
// 音は入っている側で始まる（設定が既定のオフなら controller はどの口も呼ばない）。
class ScriptedTypingSound final : public nenenib::application::TypingSoundPort
{
  public:
    [[nodiscard]] bool available() const noexcept override
    {
        ++asked_;
        return available_;
    }
    [[nodiscard]] nenenib::application::TypingSoundState
    prepare(nenenib::core::TypingSoundKind kind) override
    {
        prepared_.push_back(kind);
        arrived_.reset();
        return nenenib::application::TypingSoundState::preparing;
    }
    [[nodiscard]] nenenib::application::TypingSoundState
    play(nenenib::core::TypingSound sound) override
    {
        played_.push_back(sound);
        return answer_;
    }
    void rest() override
    {
        ++rested_;
    }
    [[nodiscard]] std::optional<nenenib::application::TypingSoundState> collect() override
    {
        ++collected_;
        return std::exchange(arrived_, std::nullopt);
    }
    void release() override
    {
        ++released_;
    }

    // 音の入っていないビルドにする。
    void take_material() noexcept
    {
        available_ = false;
    }
    // 裏の仕事の結果を届ける（次の WorkCompleted の collect が返す）。
    void arrive(nenenib::application::TypingSoundState state) noexcept
    {
        arrived_ = state;
    }
    // これからの play の答え。
    void answer(nenenib::application::TypingSoundState state) noexcept
    {
        answer_ = state;
    }
    // 前に読んでから鳴らした音（読んだら空にする）。
    [[nodiscard]] std::vector<nenenib::core::TypingSound> take_played()
    {
        return std::exchange(played_, {});
    }
    [[nodiscard]] const std::vector<nenenib::core::TypingSoundKind> &prepared() const noexcept
    {
        return prepared_;
    }
    [[nodiscard]] std::size_t released() const noexcept
    {
        return released_;
    }
    [[nodiscard]] std::size_t rested() const noexcept
    {
        return rested_;
    }
    // port を呼んだ回数の和（verify_quiet_paths が読む）。
    [[nodiscard]] std::size_t touches() const noexcept
    {
        return asked_ + prepared_.size() + played_.size() + released_ + rested_ + collected_;
    }

  private:
    std::vector<nenenib::core::TypingSoundKind> prepared_;
    std::vector<nenenib::core::TypingSound> played_;
    mutable std::size_t asked_ = 0;
    std::size_t released_ = 0;
    std::size_t rested_ = 0;
    std::size_t collected_ = 0;
    std::optional<nenenib::application::TypingSoundState> arrived_;
    nenenib::application::TypingSoundState answer_ = nenenib::application::TypingSoundState::ready;
    bool available_ = true;
};
} // namespace nenenib::tests
