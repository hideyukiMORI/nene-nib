#pragma once

#include "Selection.hpp"
#include "VimBlockEdit.hpp"

#include <vector>

namespace nenenib::core
{
// 掴んだ文字を落とした結果（#2186 の段 1）。pieces は今の本文の上の編集の列（始まりの順・移動は
// 消すと入れるの 2 つ・複写は入れる 1 つ）で、controller が 1 回の置き換え（1 つの undo の単位）に
// 畳む。selection は落とした後の本文の上で、落とした文字を前から後ろへ選んだ選択。公開 aggregate
// （CPP-003）。
struct TextDrop
{
    std::vector<VimBlockEdit> pieces;
    Selection selection;
};
} // namespace nenenib::core
