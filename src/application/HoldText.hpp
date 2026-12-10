#pragma once

#include "PointText.hpp"

namespace nenenib::application
{
// 通常モードの本文の 1 回目の押し（Shift なし・#2186 の段 1）。押した点が選択の上で、文字を掴める
// とき（features=dragdrop がオン・変換中でない・全面プレビュー・格子・巨大な行の窓でない）は選択を
// 残したまま「掴みかけ」にする。掴めなければ pointed（collapse・single）をそのまま PointText として
// 受ける（今のクリックと 1 つも変わらない）。使う人の操作なので keeps_tab_walk にも begin_intent
// の表にも書かない。全面プレビューの間は ui が送らず、届いても何もしない。
struct HoldText
{
    PointText pointed;
};
} // namespace nenenib::application
