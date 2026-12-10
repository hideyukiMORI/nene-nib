#pragma once

#include "PointText.hpp"
#include "TextDropKind.hpp"

#include <optional>

namespace nenenib::application
{
// 掴みかけ・掴んだ押しの離し（#2186 の段 1）。掴みかけのまま（ドラッグの距離を越えずに）離したら、
// 今のクリックと同じく押した所へキャレットを置き、pointed（extend）まで伸ばす。掴んでいたら pointed
// の所へ kind（離した瞬間の Ctrl）で落とす。pointed が無い（操作中の枠の外）・選択の中か端・掴んだ
// 後に本文や選択が変わったときは何も変えない。使う人の操作なので keeps_tab_walk にも begin_intent
// の表にも書かない。
struct DropText
{
    std::optional<PointText> pointed;
    core::TextDropKind kind;
};
} // namespace nenenib::application
