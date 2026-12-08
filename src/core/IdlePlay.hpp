#pragma once

#include "IdlePlayGate.hpp"
#include "IdleSurroundings.hpp"
#include "IdleWait.hpp"
#include "IdleWaitStep.hpp"
#include "IdleWatch.hpp"

#include <cstdint>

namespace nenenib::core
{
// 起動画面を放置したときの遊びの演出の数えと決まった値（ADR 0203 の決定 1〜3・6・D135）。時計・
// 乱数・OS に触れない（ARC-007）。値は合図が運び、ここは等しいかと回数だけを見る。

// 始まるまでの時間（D135 の (3) の 5 分・この 1 つが正本）と、確かめの合図の間隔（30 秒）。放置して
// から始まるまでは 5 分〜5 分 30 秒（決定 1）。
inline constexpr std::uint32_t idle_play_wait_seconds = 300;
inline constexpr std::uint32_t idle_play_tick_seconds = 30;
// 始めるのに要る「入力の番号が変わらなかった合図」の回数（10 回）。
inline constexpr std::uint16_t idle_play_quiet_ticks =
    static_cast<std::uint16_t>(idle_play_wait_seconds / idle_play_tick_seconds);
static_assert(idle_play_wait_seconds % idle_play_tick_seconds == 0,
              "the wait is a whole number of ticks");

// frame の番号は経過 ms から 1 秒に 60 の割り算で作る（決定 3）。描いた回数では数えない。
inline constexpr std::uint32_t idle_play_frames_per_second = 60;
// 起動画面が薄くなり演出が濃くなるまでの frame の数（約 1 秒・採用案 §2.1）。
inline constexpr std::uint32_t idle_play_fade_frames = 60;
// 止めてから元の起動画面に戻るまでの frame の数（9・約 0.15 秒・採用案 §2.4）。
inline constexpr std::uint32_t idle_play_leave_frames = 9;
// 起動画面に掛ける本文の地の色の薄さの上限（百分率・仮の値 75・hide が段 1 の試用で見る）。
inline constexpr std::uint32_t idle_play_veil_percent = 75;
// ペン先の高さ（本文の行の高さに対する百分率・hide の決め 2026-12-07 の 1.0 倍）。
inline constexpr std::uint32_t idle_nib_height_percent = 100;
// B の橙の線の太さ（DIP・D135 の (2)）。
inline constexpr float idle_pen_stroke_dips = 2.0F;

// 始めない条件を 1 値に畳む（決定 2）。先に当たった理由を返す（順は hidden → still → remote →
// fullscreen → battery）。visible は Nib の窓が見えていて前に出ているか、animated は OS の
// 「アニメーション効果」がオンか。
[[nodiscard]] IdlePlayGate idle_play_gate(IdleSurroundings surroundings, bool visible,
                                          bool animated) noexcept;

// 合図 1 回を数える（決定 1）。場面でない・gate が open でない・入力の番号が前と違う、のどれかなら
// quiet を 0 にして番号を覚え直す。同じなら quiet を 1 つ進め（idle_play_quiet_ticks で止める）、
// 達したら reached。番号は等しいかだけで比べる（大小・差・時刻とは比べない）。
[[nodiscard]] IdleWaitStep idle_wait_followed(IdleWait wait, IdleWatch watch) noexcept;

// 経過 ms の frame の番号（elapsed × 60 / 1000・整数）。
[[nodiscard]] std::uint32_t idle_play_frame(std::uint32_t elapsed_ms) noexcept;

// 演出の種（決定 3）。始めた合図の入力の番号と、始まるたびに進む番号を混ぜる（mixed32）。
[[nodiscard]] std::uint32_t idle_play_seed(std::uint32_t input, std::uint32_t serial) noexcept;
} // namespace nenenib::core
