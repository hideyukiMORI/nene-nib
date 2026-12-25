#pragma once

#include "TypingSoundCue.hpp"

#include <cstdint>

namespace nenenib::core
{
// 鳴らす音 1 つ（合図の種類と、その種類の中の何番目の音か）。
struct TypingSound
{
    TypingSoundCue cue = TypingSoundCue::key;
    std::uint8_t variant = 0;
};
} // namespace nenenib::core
