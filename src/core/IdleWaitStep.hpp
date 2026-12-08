#pragma once

#include "IdleWait.hpp"

namespace nenenib::core
{
// 合図 1 回を数えた結果（ADR 0203 の決定 1）。wait は次の覚え（wait.quiet が 0 なら数え直した・
// 演出の最中なら止める）、reached は始めるのに要る回数に達したか。公開 aggregate（CPP-003）。
struct IdleWaitStep
{
    IdleWait wait;
    bool reached = false;
};
} // namespace nenenib::core
