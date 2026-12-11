#pragma once

#include "CompletionEditPlan.hpp"
#include "CompletionEditRequest.hpp"
#include "LspPositionEncoding.hpp"
#include "LspTextEdit.hpp"
#include "Offset.hpp"
#include "TextBuffer.hpp"
#include "VimBlockEdit.hpp"

#include <cstddef>
#include <optional>
#include <span>

namespace nenenib::core
{
// 補完の確定の本体と `additionalTextEdits` の列（CompletionEditRequest）を 1
// つの編集の列に組む（ADR 0200 の 2026-12-11 の追補・#2266）。OS に触れない純関数。 次のどれか 1
// つでも外れたら値なし（呼び手は追加の編集を全部捨てて本体だけを当てる）:
// - 範囲が文書の中に在る（LSP の位置を lsp_range_to_offsets で写し、写した位置が同じ LSP の位置へ
//   戻る。行や桁を行末・本文の末尾へ切り詰めた位置は外）。
// - 追加の編集どうしも、本体とも重ならない。LSP 3.17 の「must not overlap (including the same
//   insert position) with the main edit nor with themselves」のとおり、中が重なる範囲と、始まりが
//   同じ範囲（同じ位置への挿入を含む）を重なりと読む。端が接するだけ（rust-analyzer の後置の補完
//   の `x.` を消す編集と本体の `if`）は重ならない。
// - 本体より後ろの編集は fresh_from 以降に在る（答えを頼んだ版の位置のままと言える所・値なしなら
//   本体より後ろは全部外）。
// - 当てた後の本文が limit バイトに収まる（共用の edits_fit）。
[[nodiscard]] std::optional<CompletionEditPlan>
completion_edit_plan(const TextBuffer &text, const CompletionEditRequest &request);

// 編集の列 pieces（今の本文の位置の順・重ならない）を当てた後の本文で、位置 at がどこへ動くか。at
// までに終わる編集（終わりが at と同じもの・at への空の挿入を含む）の長さの差だけずらし、終わりが
// at より後ろの最初の編集で止まる（at を中に含む編集と at から始まる空でない編集は数えない）。
// 純関数。
[[nodiscard]] Offset offset_after_edits(std::span<const VimBlockEdit> pieces, Offset at) noexcept;
} // namespace nenenib::core
