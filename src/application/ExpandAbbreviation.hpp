#pragma once

namespace nenenib::application
{
// Emmet の省略記法を展開する（#2138・ADR 0201 の決定 6）。展開する列はキャレットの左から controller が
// 切り出すので中身は無い。使う人の操作なので keeps_tab_walk にも begin_intent の表にも書かない。本文を
// 書くので全面のプレビューの間は通さない（passes_full_preview に書かない）。
struct ExpandAbbreviation
{
};
} // namespace nenenib::application
