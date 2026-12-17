#pragma once

namespace nenenib::application
{
// 補完の面で選んでいる行が落ち着いた合図（#2347・ADR 0200 の 2026-12-17 の追補）。選んでいる行が
// 変わるたびに controller が EditorDelivery.completion_note_timer で 1 回のタイマーを張り直させ、
// ui は切れたらこれを 1 回送る（矢印を押し続ける間は張り直しが続いて送らない）。時刻は運ばない。
// controller はそのとき選んでいる行だけの `completionItem/resolve` を頼む。TabTipTick
// と同じく使う人 の操作ではないので、歩き・知らせ・変換・入力行・Vim の待ちの状態・記録・undo
// の単位を 1 つも 動かさない（is_signal の 1 本に載る）。
struct CompletionNoteTick
{
};
} // namespace nenenib::application
