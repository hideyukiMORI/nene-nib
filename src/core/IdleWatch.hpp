#pragma once

#include "IdlePlayGate.hpp"

#include <cstdint>

namespace nenenib::core
{
// 30 秒の合図 1 回の見え（ADR 0203 の決定 1）。input と gate は合図が運ぶ値、ground は controller
// が決める「数える場面か」（起動画面が出ていて面も入力行も開いていない・idleplay がオン）。公開
// aggregate（CPP-003）。
struct IdleWatch
{
    std::uint32_t input = 0;
    IdlePlayGate gate = IdlePlayGate::open;
    bool ground = false;
};
} // namespace nenenib::core
