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
// で決める。 字は text、線は accent、ペン先は text。lines が空か格子が空なら何も描かない。1 字は
// Vim の 1 文字（幅 0
// の字は前の字に付く・idle_cells）。行が格子の列に入らなければ入る所までで切る。
[[nodiscard]] IdlePlayScene idle_pen_scene(std::uint32_t seed, std::uint32_t frame,
                                           IdlePlayGrid grid, std::span<const IdlePlayLine> lines);

// A「インクの雫」（段 2）。ペン先が上の行（上から 2.2 行）を左から右へなぞり（5 frame で 1 升・行の
// 終わりで緩んで戻る）、lines の名前を種で決めた所から 2 升の間を空けて行の幅（左右に 2 升を残し
// 最大 44 升）に詰めた字が、ペン先の下で 5 frame に 1 つ雫になって 46 frame で底の行（下から 2
// 行目） へ落ちる。落ちている字は accent で上に accent の尾、溜まった字は 26 frame で accent から
// text へ 替わる。行が埋まると溜まった行が 1 行上がり、5.5 行上がるまでに薄れて消える。底の行の下の
// accent の線は今の行が埋まった分だけ伸びる。ペン先は text で真下を向く。lines
// が空（どの名前も空）か格子 が空なら何も描かない。終わらない（止めるまで続く・採用案 §2.3）。
[[nodiscard]] IdlePlayScene idle_ink_scene(std::uint32_t seed, std::uint32_t frame,
                                           IdlePlayGrid grid, std::span<const IdlePlayLine> lines);

// C「ほどけて組み直る」（段 3）。lines の 1 行ずつを、その home（起動画面で行が在る位置）から 1 字
// （Vim の 1 文字）ずつ升に並べた字が、760 frame の 1
// 周で、ほどけて格子の升へ漂い（上の行ほど早く・ 100 frame
// で離れる）、左から順に（左の端から右の端まで 110 frame の遅れ）乱れた字（DecodeNoise） を経て 76
// frame で home へ戻り、戻った先頭の字は 22 frame だけ accent。字はどれも text。1 周の始め の 60
// frame で veil（起動画面を隠す本文の地・上限は 100%）と home の字が濃くなり、650 frame から 50
// frame で両方が薄れ、700 frame から周の終わりまでは何も描かない（veil 0・字 0 ＝ 演出の無い起動
// 画面のまま）。home が格子の外の行と、格子の右に入らない字は描かない。漂う字は格子の中に留まる。
// lines が空（どの名前も空）か格子が空なら何も描かない（veil
// 0）。終わらない（止めるまで繰り返す）。
[[nodiscard]] IdlePlayScene idle_unravel_scene(std::uint32_t seed, std::uint32_t frame,
                                               IdlePlayGrid grid,
                                               std::span<const IdlePlayLine> lines);

// 入口（決定 4）。view.kind の閉じた switch が案の関数へ振り、起動画面に掛ける薄さ veil（A と B は
// idle_play_veil_percent・C は C の絵が決めた値で上限 100%）と、始まりの約 1
// 秒の濃くなり（idle_play_fade_frames）と、止めた後の 薄れ（left_frame から
// idle_play_leave_frames）を全部の字・線・ペン先の不透明度に掛ける。
[[nodiscard]] IdlePlayScene idle_play_scene(const IdlePlayView &view, IdlePlayGrid grid,
                                            std::span<const IdlePlayLine> lines);
} // namespace nenenib::core
