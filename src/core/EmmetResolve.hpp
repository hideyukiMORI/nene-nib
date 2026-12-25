#pragma once

#include "EmmetFailure.hpp"
#include "EmmetNode.hpp"

#include <expected>
#include <span>
#include <string>

namespace nenenib::core
{
// 読んだ木を出力する形へ解く（ADR 0201 の決定 2）。上流の emmet と同じ順で、(1) 回数 `*N` を広げて
// 番号 `$`（`$$` は 0 で埋めた 2 桁・修飾 `@-` は逆順・`@N` は N から・`@^`
// は上った祖先の番号を足す）を置き、組を親へ開く、(2) 別名（EmmetSnippets の表）を解く、 (3)
// 名前を省いた要素に名前を付け（EmmetTags）、同じ名前の属性を 1 つにまとめる（class は空白で
// つなぎ、ほかは後の値）。wrapped は包む本文の行（空なら包まない・#2473）で、(1) の間に `$#` の
// 所・数の無い `*` の写しごとの一番深い節・どちらも無ければ最後の一番深い節に置く。要素の数が
// emmet_node_limit を越えれば too_large。
[[nodiscard]] std::expected<EmmetNode, EmmetFailure>
emmet_resolved(const EmmetNode &root, std::span<const std::string> wrapped);
} // namespace nenenib::core
