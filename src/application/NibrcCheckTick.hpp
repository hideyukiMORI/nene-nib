#pragma once

namespace nenenib::application
{
// `.nibrc` のタブの本文が落ち着いた合図（#2443・ADR 0206 の 2026-12-23 の追補）。`.nibrc` のタブの
// 本文が変わった意図の出口で controller が EditorDelivery.nibrc_check_timer で 1 回のタイマーを
// 張り直させ、ui は切れたらこれを 1
// 回送る（打ち続ける間は張り直しが続いて送らない）。時刻は運ばない。 controller はそのとき `.nibrc`
// の検査を 1 回やり直す。CompletionNoteTick と同じく使う人の操作では
// ないので、歩き・知らせ・変換・入力行・Vim の待ちの状態・記録・undo の単位を 1 つも動かさない
// （is_signal の 1 本に載る）。
struct NibrcCheckTick
{
};
} // namespace nenenib::application
