#pragma once

namespace nenenib::application
{
// 掴みかけ・掴んだ押しをやめる（#2186 の段 1・Esc と捕まえを失ったとき）。本文も選択も変えない。
// 掴んでいなければ何もしない。使う人の操作なので keeps_tab_walk にも begin_intent
// の表にも書かない。
struct CancelTextDrag
{
};
} // namespace nenenib::application
