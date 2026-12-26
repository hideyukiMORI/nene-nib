#pragma once

#include "TypingSoundCue.hpp"

#include <cstddef>
#include <utility>

namespace nenenib::adapters::win32
{
// 同時に鳴る 4 音の割り当て（ADR 0211 の決定 5）。打鍵と消しは 3 本を順に回し（いちばん前に鳴らした
// 物から止まる）、改行は専用の 1 本を使う（ベルが次の打鍵で切れない）。
inline constexpr std::size_t typing_key_voices = 3;
inline constexpr std::size_t typing_voice_count = typing_key_voices + 1;

class TypingVoiceTurn final
{
  public:
    // この合図を鳴らす voice の番号。
    [[nodiscard]] constexpr std::size_t next(core::TypingSoundCue cue) noexcept
    {
        switch (cue)
        {
        case core::TypingSoundCue::key:
        case core::TypingSoundCue::erase:
            return std::exchange(next_, (next_ + 1U) % typing_key_voices);
        case core::TypingSoundCue::line_break:
            return typing_key_voices;
        }
        std::unreachable();
    }

  private:
    std::size_t next_ = 0;
};
} // namespace nenenib::adapters::win32
