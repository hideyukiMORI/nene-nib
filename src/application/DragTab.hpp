#pragma once

#include <cstddef>

namespace nenenib::application
{
// 帯の上でタブを掴んで動かした（ADR 0056 の 2026-12-22 の追補・#2437）。帯の位置 tab のタブを帯の
// 位置 position へ動かす。動かすのは tab がアクティブなタブのときだけで（押したときに切り替えて
// いる・`:tabmove` と同じ with_tab_moved の 1 本）、違えば何もしない（読みを待っている・途中で
// ほかのタブへ移った）。最近使った順は変えない。落ちる位置は ui が core の tab_drag_destination
// で決める。使う人の操作なので keeps_tab_walk にも begin_intent の表にも書かない（is_signal にも
// 載せない）。
struct DragTab
{
    std::size_t tab;
    std::size_t position;
};
} // namespace nenenib::application
