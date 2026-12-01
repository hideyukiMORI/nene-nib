#pragma once

#include "EditorState.hpp"
#include "GridColorRange.hpp"
#include "Language.hpp"
#include "LexState.hpp"
#include "LineView.hpp"
#include "LineWalk.hpp"
#include "SyntaxStateCache.hpp"
#include "TextBuffer.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace nenenib::application
{
// ADR 0156 の決定 8・9:
// 見えている行の色の区間を、見えている最初の行の手前から字句器を走らせて作る。 frame が枠ごとに 1
// 回だけ呼ぶ。字句器を持たない言語（core::has_lexer）では呼ばない（決定 14）。
// ADR 0193 の決定 11（#2093）: 括弧の色分けの深さは、同じ 1 回の遡りの歩きに相乗りして数える
// （遡りを 2 本にしない）。

// 覚えから続けてよい距離。これより先へ飛んだら遡りで作り直す。
inline constexpr std::size_t syntax_cache_reach = 4096;

// 見えている最初の行 key.line の行頭の字句の状態と括弧の深さ。key.language は歩く
// 言語（構文の色がオフの文書は呼び手が plain にする）、key.brackets に値があれば括弧を
// 数える（値は使わない）。字句器を持たない言語で括弧を数えないなら何もせず値なしで、
// cache にも触れない。cache が key と同じ文書・言語で、手前の syntax_cache_reach 行
// 以内にあり、括弧を数えるなら錨の合う数え（BracketAnchors）を持つときはそこから続ける。
// 無ければ字句器の遡り（core::syntax_backfill_lines(言語)）の始まりと、括弧を数えるなら
// 錨（core::bracket_anchor(key.line)）の早い方から 1 本で歩く。字句器は区間を作らずに
// 状態だけを進め、括弧を数えるなら区間を作って文字列とコメントの外の括弧を錨から 0 で
// 数える（深さは本文と key.line だけで決まり、どう来たかに依らない・ADR 0193 の決定 11
// の 2026-12-01 の追補。錨より前で開いた括弧は数えない・限界）。cache を (key.line の
// 行頭の状態と数え) で置き換える。lexed に字句器へ通した行の数を足す。
[[nodiscard]] LineWalk line_walk_begin(const core::TextBuffer &text, const SyntaxStateCache &key,
                                       std::optional<SyntaxStateCache> &cache, std::size_t &lexed);

// 歩く言語（構文の色がオンなら文書の言語、`:syntax off` なら plain）。
[[nodiscard]] core::Language walked_language(const EditorState &state) noexcept;

// 枠の見えている最初の行 where.line（文書は where.tab）の歩きの始まり（visible_lines の
// 入口）。字句器を持つ言語だけ字句の状態を覚えか遡りから求め、持たない言語と
// `:syntax off` の文書（ADR 0156 の追補）は字句器も覚えも触らない。括弧の色分けが
// オンなら同じ 1 回の歩きで深さも数え、構文の色の無い文書は plain として歩く（ADR 0193
// の決定 11）。オフなら真偽の読み 1 つだけ（決定 6）。
[[nodiscard]] LineWalk visible_walk_begin(const EditorState &state, const SyntaxStateCache &where,
                                          std::optional<SyntaxStateCache> &cache,
                                          std::size_t &lexed);

// line_walk_begin の字句の状態だけ（括弧を数えない・格子の道）。
[[nodiscard]] std::optional<core::LexState> syntax_begin(const core::TextBuffer &text,
                                                         const SyntaxStateCache &key,
                                                         std::optional<SyntaxStateCache> &cache,
                                                         std::size_t &lexed);

// 見えている 1 行の区間を view.colors に、括弧の深さの印を view.bracket_depths に置き、次の行へ渡す
// 値を返す（in の欄が値なしならその欄は何もせず値なし）。字句器へ通したら lexed に 1 を足す。巨大な
// 行の窓は区間も印も付けず、行の全体を読まずに字句の状態を plain へ戻し、深さはそのまま渡す
// （限界）。IME の差し込み行は本文の区間を差し込みの位置で割り、後ろを差し込んだ code point の数
// だけずらす（差し込みの範囲は色なし・#839）。差し込み行に括弧の印は付けず、深さだけを本文で進める
// （ADR 0193 の決定 14）。
[[nodiscard]] LineWalk walked_line(core::Language language, const LineWalk &in, LineView &view,
                                   std::size_t &lexed);

// 格子の 1 行（#839・ADR 0156 の追補）。行の区間を本文の位置へ写して colors に置き、次の行へ渡す
// 状態を返す（in が nullopt なら何もせず nullopt・呼び手は in があるとき字句器へ通した行を 1
// 数える）。 言語は state の文書の言語。巨大な行は walked_line の窓と同じく区間を付けず plain
// へ戻す。
[[nodiscard]] std::optional<core::LexState>
grid_colored_line(const EditorState &state, const std::optional<core::LexState> &in,
                  core::LineNumber line, std::vector<GridColorRange> &colors);
} // namespace nenenib::application
