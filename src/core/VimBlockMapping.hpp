#pragma once

#include <cstdint>

namespace nenenib::core
{
// 行ごとの編集の列（VimReplaceBlock）を、マークともう 1 つの枠へどう写すか（#2150 のレビュー m3・
// ADR 0165 の追補 A3）。folded は今までの矩形の道（畳んだ 1 区間でもう 1 つの枠を写す）。per_edit
// は 整形の道（FormattingPieces）と同じく編集ごとに写し、`u` と `Ctrl-r` も同じ列で写す。今
// per_edit を 選ぶのは `gc` と `:retab`（#2231）。controller の写し先は apply_edits_per_piece の
// 1 本。
enum class VimBlockMapping : std::uint8_t
{
    folded,
    per_edit
};
} // namespace nenenib::core
