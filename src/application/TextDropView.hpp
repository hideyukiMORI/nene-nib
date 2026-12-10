#pragma once

#include "CaretAffinity.hpp"
#include "TextDropKind.hpp"
#include "TextPosition.hpp"

namespace nenenib::application
{
// 落とす位置の印の表示値（#2186 の段 1）。文字を掴んで操作中の枠の上を動かしている間だけ frame に
// 載る。renderer は操作中の枠の position の行に縦の線を描き、kind は ui のマウスの形（移動 /
// 複写）にも使う。公開 aggregate（CPP-003）。
struct TextDropView
{
    core::TextPosition position;
    core::CaretAffinity affinity;
    core::TextDropKind kind;
};
} // namespace nenenib::application
