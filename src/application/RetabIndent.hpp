#pragma once

#include "IndentForm.hpp"

namespace nenenib::application
{
// 操作「字下げを空白にする」「字下げを Tab にする」（#2231・ADR 0196 の 2026-12-09
// の追補）。鍵なしで F1 の一覧から。選択があれば選択の掛かる行、無ければ文書の全部の行頭の字下げを
// form に作り直す。 使う人の操作なので keeps_tab_walk にも begin_intent
// の表にも書かない。本文を書くので全面の プレビューの間は通さない（passes_full_preview
// に書かない）。
struct RetabIndent
{
    core::IndentForm form;
};
} // namespace nenenib::application
