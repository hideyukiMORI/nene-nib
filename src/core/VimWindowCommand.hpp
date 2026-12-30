#pragma once

#include <cstdint>

namespace nenenib::core
{
// Vim の `Ctrl-w` の 2 打鍵目が名指す窓の命令の閉じた一覧（ADR 0148 の決定 7）。engine は枠の数を
// 知らないので、この値を効果として返すだけで、「既に 2 枠」などの判断は controller がする。
// 2 打鍵目の鍵 → 命令の表は VimKeyTable.cpp の 1 つ（ADR 0042 の決定 6）。
enum class VimWindowCommand : std::uint8_t
{
    split_horizontal,
    split_vertical,
    next,
    left,
    down,
    up,
    right,
    // `Ctrl-w c`（`:close` と同じ・1 枠ならタブを閉じるか E444・#2535）。
    close,
    // `Ctrl-w q` `Ctrl-w Ctrl-q`（操作中の枠を閉じ、1 枠では何もしない）。
    quit,
    only,
    // `Ctrl-w n` `Ctrl-w Ctrl-n`（上下に分けて無題の新しいタブ・Vim の `:new`・#2191）。
    new_pane,
    // `Ctrl-w x` `Ctrl-w Ctrl-x`（2 つの枠の中身を入れ替え、操作中の枠の側は変えない・#2191）。
    exchange
};
} // namespace nenenib::core
