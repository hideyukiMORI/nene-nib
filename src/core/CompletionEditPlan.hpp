#pragma once

#include "Offset.hpp"
#include "VimBlockEdit.hpp"

#include <vector>

namespace nenenib::core
{
// 補完の確定で当てる編集の列（ADR 0200 の 2026-12-11 の追補・段 3 の自動の import・#2266）。pieces
// は本体の編集と `additionalTextEdits` を今の本文の位置の順に並べた列（重ならない・文書の改行の
// 形）で、controller の apply_edits_per_piece が 1 回の置き換え（1 つの undo の単位）に畳む。
// main_at は当てた後の本文で本体の字が始まる位置（手前の追加の編集の長さの差だけずれる・キャレット
// と穴埋めの場所はここから数える）。公開 aggregate（CPP-003）。
struct CompletionEditPlan
{
    std::vector<VimBlockEdit> pieces;
    Offset main_at;
};
} // namespace nenenib::core
