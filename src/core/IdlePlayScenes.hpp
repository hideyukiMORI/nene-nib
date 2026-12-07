#pragma once

#include "IdlePlayGrid.hpp"
#include "IdlePlayLine.hpp"
#include "IdlePlayScene.hpp"
#include "IdlePlayView.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace nenenib::core
{
// 起動画面の遊びの演出の絵（ADR 0203 の決定 4）。どれも（種, frame の番号, 格子,
// 字の列）の純関数で、 過去の frame を積んで覚えない（途中の frame から始めても同じ絵・試験が任意の
// frame を直に問える）。 乱数は mixed32 の 1 本、時計・三角関数・libm を使わない（ARC-003 /
// ARC-007）。

// 上限: glyphs は格子の升の数（列 × 行）以下、strokes は idle_play_stroke_limit 以下。字と線は格子
// の中（0〜列 × 256・0〜行 × 256）。ペン先だけは外から飛んで来る frame で外に出てよい（ui
// が本文の帯 で切る）。
inline constexpr std::size_t idle_play_stroke_limit = 64;

// B「ペン先が走る」（段 1）。ペン先が飛んできて、橙の線を引きながら lines の 1 行ずつ（題と一覧の
// 名前）を格子の行に書き、書き終えると去り、間を置いて線と字が後ろから消える。1 行の周期は 118
// frame（約 2 秒）で、同時に生きている行は 4 つまで。行と列の位置は種と行の番号の mixed32
// で決める。 字は text、線は accent、ペン先は text。lines が空か格子が空なら何も描かない。幅 0
// の字は描かない （前の字に付けない・段 1 の残る穴）。行が格子の列に入らなければ入る所までで切る。
[[nodiscard]] IdlePlayScene idle_pen_scene(std::uint32_t seed, std::uint32_t frame,
                                           IdlePlayGrid grid, std::span<const IdlePlayLine> lines);

// 入口（決定 4）。view.kind の閉じた switch が案の関数へ振り、起動画面に掛ける薄さ veil（上限は
// idle_play_veil_percent）と、始まりの約 1 秒の濃くなり（idle_play_fade_frames）と、止めた後の
// 薄れ（left_frame から idle_play_leave_frames）を全部の字・線・ペン先の不透明度に掛ける。
[[nodiscard]] IdlePlayScene idle_play_scene(const IdlePlayView &view, IdlePlayGrid grid,
                                            std::span<const IdlePlayLine> lines);
} // namespace nenenib::core
