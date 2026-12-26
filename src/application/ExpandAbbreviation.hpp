#pragma once

#include "OperationOrigin.hpp"

namespace nenenib::application
{
// Emmet の省略記法を展開する（#2138・ADR 0201 の決定 6）。展開する列はキャレットの左から controller
// が切り出すので中身は無い。使う人の操作なので keeps_tab_walk にも begin_intent の表にも書かない。
// 本文を書くので全面のプレビューの間は通さない（passes_full_preview に書かない）。origin は一覧から
// 選んだかキーを押したかで、Vim の INSERT のキーだけが `Ctrl+Y ,` と同じ断り方になる（D189）。
struct ExpandAbbreviation
{
    OperationOrigin origin = OperationOrigin::list;
};
} // namespace nenenib::application
