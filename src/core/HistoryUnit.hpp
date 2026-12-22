#pragma once

#include "Edit.hpp"
#include "EditTrace.hpp"
#include "VimChange.hpp"

#include <memory>

namespace nenenib::core
{
// 履歴の 1 件（ADR 0181 の決定 3・4）。edit が空（removed も inserted も空）の件は本文に触れない
// 「空の単位」で、戻り先（restore）だけが意味を持つ。change は本文を変えたと数える単位か（Vim の
// UH_CHANGED と同じ答え）で、saved_only の件は保存時点からの距離（content_position）を進めない。
// 通常モードの編集はどれも changed。trace は単位を組んだ編集の列の形（列の単位だけが持ち、ふつうの
// 単位は空・#2384）で、件と一緒に共有して写さない。前の単位へ畳んだ件は持たない（列が畳んだ 1
// 区間と 合わなくなる）。EditHistory だけが作り、外へは edit と trace だけを返す。
struct HistoryUnit
{
    Edit edit;
    VimChange change;
    std::shared_ptr<const EditTrace> trace;
};
} // namespace nenenib::core
