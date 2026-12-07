#pragma once

#include <cstdint>

namespace nenenib::core
{
// 起動画面の遊びの演出の案（ADR 0203 の決定 4・D135）。A「インクの雫」（ink・段 2）と B「ペン先が
// 走る」（pen・段 1）。C「ほどけて組み直る」（unravel）は段 3 が値と絵の関数を同じ PR
// で足す（足すと 入口 idle_play_scene の switch・案の機能の名前 idle_play_feature の
// switch・案の並び idle_play_kind_order の static_assert が落ちる・CPP-002）。
enum class IdlePlayKind : std::uint8_t
{
    ink,
    pen
};
} // namespace nenenib::core
