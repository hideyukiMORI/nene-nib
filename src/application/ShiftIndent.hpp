#pragma once

#include "IndentShift.hpp"

namespace nenenib::application
{
// 通常モードの Tab / Shift+Tab の鍵（#2250・ADR 0196 の 2026-12-10 の追補 #2250）。選択なしの
// Tab は次の字下げの位置まで（Tab で字下げなら Tab の 1 文字・今のまま）、複数の行の選択の Tab と
// Shift+Tab は選んだ行を 1 段動かす。どれをするかはキャレットと選択から controller が決める。
// 使う人の操作なので keeps_tab_walk にも begin_intent の表にも書かない。本文を書くので全面の
// プレビューの間は通さない（passes_full_preview に書かない）。
struct ShiftIndent
{
    core::IndentShift shift;
};
} // namespace nenenib::application
