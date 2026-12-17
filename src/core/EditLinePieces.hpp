#pragma once

#include "Edit.hpp"
#include "VimBlockEdit.hpp"

#include <vector>

namespace nenenib::core
{
// 畳んだ 1 つの編集を行ごとの編集の列に読み直す（#2243）。消した本文と入れた本文が同じ数の改行を
// 持つ（行を 1 行ずつその場で書き換えた）ときだけ、i 行目どうしの違う所（頭と尾の同じバイトを
// 除き、コードポイントの境で切る）を 1 つの編集にする。違いの無い行は列に入れない。改行の数が
// 違う・改行を持たない編集は空を返す（読み直さずに畳んだ編集のまま写す）。列の区間は編集の前の
// 本文の上の重ならない区間で、始まりの順に並ぶ（FormattingPieces と同じ形）。もう 1 つの枠を
// 写す所（EditorController::adjust_other_by）だけが読む。
[[nodiscard]] std::vector<VimBlockEdit> edit_line_pieces(const Edit &edit);
} // namespace nenenib::core
