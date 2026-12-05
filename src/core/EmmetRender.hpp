#pragma once

#include "EmmetExpansion.hpp"
#include "EmmetNode.hpp"
#include "EmmetRequest.hpp"

namespace nenenib::core
{
// 解いた木（emmet_resolved の答え）を本文に書く（ADR 0201 の決定 3・5）。改行と字下げの決まりは
// 上流の emmet 2.4.11 の HTML の書き方（行内の要素は同じ行・3 つ以上続く行内の要素は行を分ける・
// `html` の子は字下げしない・空の `body` は中に空の行を置く）と同じ。request の abbreviation は
// 読まない。
[[nodiscard]] EmmetExpansion emmet_rendered(const EmmetNode &root, const EmmetRequest &request);
} // namespace nenenib::core
