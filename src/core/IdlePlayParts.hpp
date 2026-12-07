#pragma once

#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
// 案の絵（IdlePlayPen.cpp・IdlePlayInk.cpp）が分け合う部品（ADR 0203 の決定 4・ARC-001）。乱数・
// 字の升・進みの割り算を案ごとに書かない。時計・乱数・libm に触れない（ARC-003 / ARC-007）。

// 升の固定小数の 1（決定 4）と、不透明の 255。
inline constexpr std::int32_t idle_unit = 256;
inline constexpr std::uint32_t idle_opaque = 255;

// 1 字（Vim の 1 文字の UTF-8・行の文字列を指す）と、行の始まりからの升（全角は 2 升）。
using IdleCell = std::pair<std::string_view, std::int32_t>;
// 字の列と、全部の升の幅。
using IdleCells = std::pair<std::vector<IdleCell>, std::int32_t>;

// 種 seed の index 番目の乱数（mixed32(seed ^ (index × 0x9E3779B9))・決定 4 の形）。
[[nodiscard]] std::uint32_t idle_random(std::uint32_t seed, std::uint32_t index) noexcept;

// text の字を limit 升まで並べる。1 字は Vim の 1 文字（幅 0 の字は前の字に付く・ADR 0053 の
// vim_character_end の 1 本・結合文字の表を別に持たない）で、升は先頭の code point の幅。行頭の
// 孤立した幅 0 の字は 1 升に置く（重ねない・ADR 0203 の 2026-12-07 の追補 4）。
[[nodiscard]] IdleCells idle_cells(std::string_view text, std::int32_t limit);

// 0〜256 の進み（t / span・span が 0 か t が span 以上なら 256）。
[[nodiscard]] std::int32_t idle_progress(std::uint32_t t, std::uint32_t span) noexcept;

// 0〜256 の進みを、出だしと終わりで緩む進みにする（3u² − 2u³・端は 0 と 256 のまま）。
[[nodiscard]] std::int32_t idle_smoothed(std::int32_t progress) noexcept;

// 波（正弦）の値 −256〜256。turn は 1 周を 65,536 とする角度（下位 16 ビットだけを読む）。三角関数
// （libm）を使わず、4 分の 1 周の 17 点の表を線形に補う（決定 4 の「表の線形補間」・C の漂い）。
[[nodiscard]] std::int32_t idle_wave(std::uint32_t turn) noexcept;
} // namespace nenenib::core
