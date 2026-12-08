#pragma once

namespace nenenib::core
{
// adapter が OS から読む演出の周りの様子（ADR 0203 の決定 2）。on_battery は電池で動いている
// （AC の状態が不明なら偽）、fullscreen_busy は全画面のアプリか発表の形が前に居る、remote は
// リモートの画面。どの欄も単独で妥当な値なので公開 aggregate（CPP-003）。
struct IdleSurroundings
{
    bool on_battery = false;
    bool fullscreen_busy = false;
    bool remote = false;
};
} // namespace nenenib::core
