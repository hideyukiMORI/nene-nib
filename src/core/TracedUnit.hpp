#pragma once

#include "EditTrace.hpp"
#include "HistoryUnit.hpp"

#include <memory>

namespace nenenib::core
{
// 列の形 trace を持つ履歴の件（#2384）。列の単位（整形・列の編集・Vim の矩形と Ex
// の行の命令）だけが この型で 1 回の make_shared で作られ、ふつうの件は HistoryUnit
// のまま（大きさを増やさない）。基底の traced が真の件だけがこの型で、EditHistory
// が基底から引き戻して列を読む（仮想関数は持たない）。列は
// 不変で、件の写しでは参照だけが写る。前の単位へ畳んだ件はこの型で作らない。
struct TracedUnit : HistoryUnit
{
    std::shared_ptr<const EditTrace> trace;
};
} // namespace nenenib::core
