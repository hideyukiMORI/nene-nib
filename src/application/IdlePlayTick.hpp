#pragma once

#include "IdlePlayGate.hpp"

#include <cstdint>

namespace nenenib::application
{
// 起動画面の放置の合図（ADR 0203 の決定 1・2）。ui の窓のタイマー（30 秒おき・数える場面の間だけ）
// が送り、OS
// の最後の入力の番号（IdleWatchPort::input_serial・等しいかだけで比べる）と、始めない条件 を 1
// 値に畳んだ gate を運ぶ。演出の最中は、マウスが動いた・窓が隠れた・押しを捨てたときにも ui が
// 送る。controller は idle_wait_followed で数え、10 回変わらなければ演出を始め、変わった・gate が
// open でない・場面でないなら止める。AutosaveTick
// と同じく使う人の操作ではないので、歩き・知らせ・変換・ 入力行・Vim の待ちの状態・記録・undo
// の単位を 1 つも動かさない（is_signal の 1 本に載る）。
struct IdlePlayTick
{
    std::uint32_t input = 0;
    core::IdlePlayGate gate = core::IdlePlayGate::open;
};
} // namespace nenenib::application
