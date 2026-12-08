#pragma once

#include <cstdint>

namespace nenenib::core
{
// 起動画面の遊びの演出を始めてよいか（ADR 0203 の決定 2・D135 の (4) の (d)）。open のほかはどれも
// 「始めない・最中なら止める」で、理由を分けるのは試験と記録のため。hidden は Nib
// の窓が見えていない （最小化・隠れた・前に出ていない・Nib
// 自身の箱が前に居る・モニターの電源が切れた）、still は OS の 「アニメーション効果」がオフ、remote
// はリモートの画面、fullscreen は全画面のアプリ・発表の形、 battery
// は電池で動いている。値が増えたら写す側の switch が落ちる（CPP-002）。
enum class IdlePlayGate : std::uint8_t
{
    open,
    battery,
    fullscreen,
    remote,
    hidden,
    still
};
} // namespace nenenib::core
