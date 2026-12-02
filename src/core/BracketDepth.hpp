#pragma once

#include "BracketDepthMark.hpp"
#include "ColorSpan.hpp"
#include "SyntaxRole.hpp"

#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// 括弧の色分けの深さ（ADR 0193 の決定 11・#2093）。括弧は MatchPairs.hpp の表 1 つ（`( ) [ ] { }`）
// で、種類を問わず 1 本の深さを数える。spans は lex_line の区間（昇順で重ならない）で、文字列と
// コメント（bracket_skipped_role）の中の括弧は数えない。区間の無い行（plain・`:syntax off`）は全部
// 数える。開きは今の深さで塗って 1 深くし、閉じは 1 浅くしてから塗る。閉じが多くて負になる深さは
// 0 に留める。どれも行を 1 回だけ前へ歩く純関数。

// 見えている最初の行の深さを数える遡りの行数の下限（構文の色の遡りと同じ 1 回の歩きで数える・
// 決定 11）。
inline constexpr std::size_t bracket_backfill_lines = 200;
// 錨の刻み（ADR 0193 の決定 11 の 2026-12-01 の追補）。bracket_backfill_lines より大きい。
inline constexpr std::size_t bracket_anchor_step = 256;

// 見えている最初の行 first の深さを 0 から数え始める行（錨）。first ≤ 201 なら 1、それ
// 以外は 1 + ⌊(first − 201) / 256⌋ × 256 で、first − 錨は 200 以上 456 未満。深さは錨から
// 数えた値と決める（2026-12-01 の追補）ので、同じ本文と同じ first ならどう来ても（下へ
// 送る・上へ戻す・跳ぶ・split のどちらの枠・タブの往復）同じ深さになる。1 行目から数えた本当
// の深さではない（錨より前で開いた括弧は数えない・限界）。
[[nodiscard]] constexpr std::size_t bracket_anchor(std::size_t first) noexcept
{
    constexpr std::size_t near = bracket_backfill_lines + 1;
    return first <= near ? 1 : 1 + (((first - near) / bracket_anchor_step) * bracket_anchor_step);
}

// matchparen（ADR 0164 の決定 3）と同じ「中の括弧を数えない」役割（string と comment）。
[[nodiscard]] bool bracket_skipped_role(SyntaxRole role) noexcept;

// 行 line を深さ depth から歩いた後の深さ（遡りの行・印を作らない）。
[[nodiscard]] std::size_t bracket_depth_after(std::string_view line,
                                              std::span<const ColorSpan> spans,
                                              std::size_t depth) noexcept;

// 行 line を深さ depth から歩き、数えた括弧ごとの印を marks の後ろへ足して、歩いた後の深さを返す。
[[nodiscard]] std::size_t bracket_depth_marks(std::string_view line,
                                              std::span<const ColorSpan> spans, std::size_t depth,
                                              std::vector<BracketDepthMark> &marks);
} // namespace nenenib::core
