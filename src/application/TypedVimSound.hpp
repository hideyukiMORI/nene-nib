#pragma once

#include "TypingSoundCue.hpp"

#include <cstddef>

namespace nenenib::application
{
// Vim の INSERT で打った鍵の合図と、engine へ流す前の本文の形。
// 流した後の本文と比べて、鳴らすかを決める（ADR 0211 の決定 4）。
struct TypedVimSound
{
    core::TypingSoundCue cue = core::TypingSoundCue::key;
    std::size_t revision = 0;
    std::size_t bytes = 0;
    std::size_t lines = 0;
};
} // namespace nenenib::application
