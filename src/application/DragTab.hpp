#pragma once

#include "AutosaveId.hpp"

#include <cstddef>

namespace nenenib::application
{
// 帯の上でタブを掴んで動かした（ADR 0056 の 2026-12-22 の追補・#2437）。退避番号 tab のタブを帯の
// 位置 position へ動かす。タブは帯の位置ではなく番号で名指しする（ドラッグの途中に掴んだタブが
// 閉じると、右隣が同じ位置に入る・#2439 のレビュー）。動かすのはそのタブがアクティブなときだけで
// （押したときに切り替えている・`:tabmove` と同じ with_tab_moved の 1 本）、違えば・居なければ
// 何もしない。最近使った順は変えない。落ちる位置は ui が core の tab_drag_destination で決める。
// 使う人の操作なので keeps_tab_walk にも begin_intent の表にも書かない（is_signal にも載せない）。
struct DragTab
{
    AutosaveId tab;
    std::size_t position;
};
} // namespace nenenib::application
