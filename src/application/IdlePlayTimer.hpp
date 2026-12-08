#pragma once

#include <cstdint>

namespace nenenib::application
{
// ui に頼む放置の合図のタイマー（ADR 0203 の決定 1・TabTipTimer と同じ形）。start は 30 秒おきの
// タイマーを張る、stop は外す。頼みを立てるのは意図の出口（settle_start_screen）の 1 か所で、
// 「数える場面か」が変わったときだけ。変わらなかった意図は EditorDelivery の idle_play_timer が
// 空で、ui は何もしない。値が増えたら ui の switch が落ちる（CPP-002）。
enum class IdlePlayTimer : std::uint8_t
{
    start,
    stop
};
} // namespace nenenib::application
