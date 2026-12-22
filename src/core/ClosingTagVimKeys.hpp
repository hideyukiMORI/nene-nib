#pragma once

#include "ClosingTagInsert.hpp"
#include "VimKey.hpp"

#include <vector>

namespace nenenib::core
{
// 閉じタグを Vim の INSERT へ流す鍵の列（#2128 の段 4・#2429・D181 の 1 と 2・採用案 §4.1 の
// 案 A と §4.3 の案 U1）。`<C-g>u` で単位を切り、入れる字を 1 字ずつ、`>` の閉じタグなら入れた
// Vim の 1 文字（vim_character_end）ごとに `<C-g>U<Left>` でキャレットを閉じタグの頭へ戻し、
// 最後にもう 1 回 `<C-g>u`。本物の Vim で打っても同じ本文・同じキャレット・同じ undo の単位に
// なる列で、録画にはこの列をそのまま足す（D110 と同じ書き手 vim_macro_typed）。
[[nodiscard]] std::vector<VimKey> closing_tag_vim_keys(const ClosingTagInsert &insert);
} // namespace nenenib::core
