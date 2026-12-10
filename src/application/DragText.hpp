#pragma once

#include "PointText.hpp"
#include "TextDropKind.hpp"

#include <optional>

namespace nenenib::application
{
// 掴みかけた押しが OS のドラッグの距離を越えた後の動き（#2186 の段 1）。最初の 1 つで「掴んだ」に
// なり、落とす位置を pointed（anchoring と clicks は読まない）から引き直す。pointed が無いのは
// 操作中の枠の外（もう 1 つの枠・帯・ステータスバー）で、落とす位置を消す。kind は今の Ctrl の
// 状態（印の欄に載せるだけ・落とすときは DropText の kind）。掴んでいなければ何もしない。使う人の
// 操作なので keeps_tab_walk にも begin_intent の表にも書かない。
struct DragText
{
    std::optional<PointText> pointed;
    core::TextDropKind kind;
};
} // namespace nenenib::application
