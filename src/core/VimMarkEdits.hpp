#pragma once

#include "Edit.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "Selection.hpp"
#include "TextBuffer.hpp"
#include "VimBlockEdit.hpp"
#include "VimLastVisual.hpp"
#include "VimMarkPosition.hpp"
#include "VimMarks.hpp"
#include "VimRepeatFailure.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <span>

namespace nenenib::core
{
// マークを読み書きする純関数（ADR 0152）。engine は `m` と飛ぶ鍵で、controller は編集と鍵の終わりで
// 呼ぶ。マークの意味を決めるのはこの 1 か所だけ（ARC-001）。

// 本文の位置 → マークの位置（行と行頭からのバイトの桁）。
[[nodiscard]] VimMarkPosition vim_mark_position_of(const TextBuffer &text, Offset at);

// マークの位置 → 本文の位置。行が本文の外なら nullopt（Vim の E19）。桁は行の内容の終わりまで
// 寄せ、文字の途中なら文字の先頭へ（Vim の check_cursor・NORMAL の寄せは呼び手）。
[[nodiscard]] std::optional<Offset> vim_mark_offset(const TextBuffer &text,
                                                    const VimMarkPosition &position);

// 前の選択 → 選び直す選択（`gv`・ADR 0018 の追補 #1039）。始めの端の行が本文の外なら nullopt
// （Vim の nv_gv のビープ）。キャレットの端の行は最後の行へ寄せ、桁はどちらも行の内容の終わりまで
// （Vim の check_cursor）。`gv` と、VISUAL から開いた `:` の入力行の間に描く選択（#1572）が
// この 1 本を通る。
[[nodiscard]] std::optional<Selection> vim_last_visual_selection(const TextBuffer &text,
                                                                 const VimLastVisual &visual);

// 読む名前 → マーク（決定 3）。a〜z は名前つき、`'` と `` ` `` は直前の位置、`.` は最後の変更。
// ほかの名前は refused、置いていないマークは not_found（Vim の E20）。
[[nodiscard]] std::expected<VimMarkPosition, VimRepeatFailure> vim_mark_named(const VimMarks &marks,
                                                                              char32_t name);

// `m{name}` のあと（決定 3）。a〜z と `'` `` ` `` は置き、Vim が受けてもこの版が持たない名前
// （A〜Z・0〜9・`"` `[` `]` `<` `>`）は何も変えない（失敗にもしない）。それ以外は refused。
[[nodiscard]] std::expected<VimMarks, VimRepeatFailure>
vim_mark_set(const VimMarks &marks, char32_t name, const VimMarkPosition &at);

// 開いた文書のマーク（ADR 0152 の追補 #1116 / #1124）。普通に起動した Vim と同じに、開いた位置を
// `m'` と同じ vim_mark_set でジャンプの列に 1 項積む。開く道と引数なしの起動の無題は 1 行目の桁 0、
// 前回のタブと自動退避から戻した文書は戻したキャレット（viminfo の `'"` で位置を戻した Vim の列の
// 1 項）。新しいタブ（Ctrl+T・`:tabnew`）は使わない（Vim の新しいバッファは自分の項を持たない）。
[[nodiscard]] VimMarks vim_marks_opened(const VimMarkPosition &at);

// 飛ぶ鍵の前の位置を置く（決定 4・Vim の setpcmark）。前の値は prior_context に退ける。
[[nodiscard]] VimMarks vim_marks_jumped(const VimMarks &marks, const VimMarkPosition &from);

// 鍵 1 つの終わり（決定 5・Vim の checkpcmark）。飛ぶ鍵が置いた直前の位置が今のキャレットと同じか
// 消えていたら、退けた値へ戻す。prior_context は消す。
[[nodiscard]] VimMarks vim_marks_checked(const VimMarks &marks, const VimMarkPosition &caret);

// 編集で行がずれたマークを直す（決定 6・Vim の mark_adjust）。消えた行のマークは消し、下の行の
// マークは挿入・削除した行数ぶん動かし、行の中の編集では桁を動かさない。before は編集の前の本文。
[[nodiscard]] VimMarks marks_adjusted(const VimMarks &marks, const TextBuffer &before,
                                      const Edit &edit);

// 矩形の編集でマークを直す（決定 6 の追補・#1361）。Vim の矩形のオペレータ（op_shift の
// shift_block・op_delete と op_change の矩形・op_insert の block_insert・op_replace・op_tilde）は
// 行の中だけを書き換えて mark_adjust を呼ばないので、上の行から下の行までを覆う 1 つの Edit では
// なく行ごとの置き換え（上から順）を下の行から marks_adjusted に通す。改行を含まない行の
// 置き換えはマークを動かさず、本文の終わりに足した行（矩形の貼付）だけが行を足す。
[[nodiscard]] VimMarks marks_block_adjusted(const VimMarks &marks, const TextBuffer &before,
                                            std::span<const VimBlockEdit> edits);

// 行を足し引きせずに書き直した後で、範囲の終わりの行を減らした（`:sort u`・#2435）マークを直す
// （Vim の mark_adjust(first, last, MAXLNUM, -lifted)）。[first, last]
// の行のマークは消し（前の選択の 端とジャンプの列と変更の列は first へ寄せる）、last
// より下の行のマークは lifted 行だけ上げる。 ほかの行は動かさない。lifted が 0 なら何も変えない。
[[nodiscard]] VimMarks marks_lines_dropped(const VimMarks &marks, LineNumber first, LineNumber last,
                                           std::size_t lifted);

// Lines rearranged without changing their count (`:m` and `:g/{pat}/m0`, #2193). Vim's do_move
// calls mark_adjust so that a mark follows its line: the i-th line of the block that starts at
// first (before the edit) moves to line relined[i] (after the edit) and keeps its column. Lines
// outside the block do not move.
[[nodiscard]] VimMarks marks_relined(const VimMarks &marks, LineNumber first,
                                     std::span<const std::size_t> relined);

// 編集が置く最後の変更の位置（決定 7・Vim の changed_lines / changed_bytes が置く `'.`）。
// before は編集の前の本文。
[[nodiscard]] VimMarkPosition vim_last_change_of(const TextBuffer &before, const Edit &edit);
} // namespace nenenib::core
