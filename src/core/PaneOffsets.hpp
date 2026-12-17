#pragma once

#include "Edit.hpp"
#include "Offset.hpp"
#include "TextBuffer.hpp"
#include "VimBlockEdit.hpp"

#include <span>

namespace nenenib::core
{
// もう 1 つの枠の位置を、編集の列で写す（#2243・ADR 0148 の決定 9 の 2026-12-17 の追補）。操作中の
// 枠と列の無い道は offset_after_edit のまま。列の 1 つの置き換え [b, e) と入れた本文 ins では、
// 手前の位置は動かさない（手前の置き換えの差だけずらす）・消す本文がある置き換えの始まりの位置は
// 始まりのまま・区間の中の位置は区間の頭からの相対の位置を保ち、入れた本文の長さを越えたら入れた
// 本文の最後の字の頭で止める（どちらも Vim の 1 文字の頭へ寄せ、コードポイントと結合文字の途中に
// 置かない）・後ろの位置は差だけずらす・消す本文の無い挿入の始まりの位置は挿入の後ろ。長さの
// 変わらない置き換えは、写して戻すと元の位置に戻る（字のバイトの長さが変わらない限り）。

// 編集の前の本文の上の重ならない列（始まりの順・utf8 は文書の改行の形）で at を写す。
[[nodiscard]] Offset offset_after_pieces(std::span<const VimBlockEdit> pieces, Offset at);

// 畳んだ 1 つの編集を行ごとの置き換えとして at を写す。before と after の行の数が同じ（行を 1 行
// ずつその場で書き換えた形）で at が消した区間の中にあるときだけ、at の載る行の消した本文と入れた
// 本文の違う所（頭と尾の同じバイトを除く）を 1 つの置き換えとして上の規則で写す。読むのはその
// 1 行だけ（改行の索引で引く）。ほかは offset_after_edit と同じ。before は編集の前の本文、after は後。
[[nodiscard]] Offset offset_after_line_edit(const TextBuffer &before, const TextBuffer &after,
                                            const Edit &edit, Offset at);
} // namespace nenenib::core
