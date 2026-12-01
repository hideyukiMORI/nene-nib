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

// 見えている最初の行の深さを数える遡りの行数の下限（構文の色の遡り max(first − 200, 1) と同じ
// 1 回の歩きで数える・決定 11）。言語の遡り（syntax_backfill_lines）がこれより短い言語は、色分けが
// オンのときだけこの行数まで遡る。
inline constexpr std::size_t bracket_backfill_lines = 200;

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
