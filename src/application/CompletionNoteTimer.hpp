#pragma once

#include <cstdint>

namespace nenenib::application
{
// ui に頼む補完の説明の落ち着きの待ちのタイマー（#2347・ADR 0200 の 2026-12-17 の追補）。start は
// 落ち着きの長さ・1 回を張る（張っていれば張り直して数え直す）、stop は外す。意図が選んでいる行を
// 変えなかったときは EditorDelivery の completion_note_timer が空で、ui は何もしない。値が増えたら
// ui の switch が落ちる（CPP-002）。
enum class CompletionNoteTimer : std::uint8_t
{
    start,
    stop
};
} // namespace nenenib::application
