#pragma once

#include "LspSnippetStop.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace nenenib::core
{
// 展開した本文と最初の跳び先（ADR 0201 の決定 5）。跳び先は text の中のバイトの区間 [jump_begin,
// jump_end) で、空の属性の値・空の要素の中は空の区間、雛形の仮の値（`input` の `text`）はその文字の
// 区間。跳び先の無い展開（`br`）は text の終わりの空の区間。stops は跳び先の列（ADR 0201 の
// 2026-12-17 の追補・#2321 の段 2a）で、回る順（上流の番号の小さい順・最後は番号 0 の最後の
// 場所）。最後の場所は VS Code の addFinalTabStop と同じで、最大の番号の跳び先が仮の値を持たな
// ければその跳び先、持つなら text の終わり。同じ番号の跳び先は最初に書いた 1 つだけ（ほかは字の
// まま・スニペットの穴埋めと同じ限界）。列が lsp_snippet_stop_limit を越えるなら空。最初の要素は
// jump_begin と jump_end と同じ区間。blank は、空の行を包んだ（包む行が空の 1 行だけ）ときの、
// 包む文字を置いて空になった最初の要素の中の位置（#2509・#2551・上流はそこに跳び先を置かない）。
// 跳び先がそれより手前にあるか、属性などの跳び先のときは値なし。
struct EmmetExpansion
{
    std::string text;
    std::size_t jump_begin;
    std::size_t jump_end;
    std::vector<LspSnippetStop> stops;
    std::optional<std::size_t> blank = std::nullopt;
};
} // namespace nenenib::core
