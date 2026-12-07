#pragma once

#include <cstdint>

namespace nenenib::core
{
// 起動画面の遊びの演出の案（ADR 0203 の決定 4・D135）。段 1 は B「ペン先が走る」の pen だけ。A
// 「インクの雫」（ink）は段 2、C「ほどけて組み直る」（unravel）は段 3 が値と絵の関数を同じ PR で
// 足す（足すと入口 idle_play_scene の switch が落ちる・CPP-002）。
enum class IdlePlayKind : std::uint8_t
{
    pen
};
} // namespace nenenib::core
