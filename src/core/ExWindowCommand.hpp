#pragma once

#include <cstdint>

namespace nenenib::core
{
// Ex の窓（枠）の命令（ADR 0148 の決定 5 と #2191 の追補）。`:only` はもう 1 つの枠を閉じる。
// `:sp[lit]` `:vs[plit]` は分け、`:new` `:vne[w]` は分けて無題の新しいタブを出し、`:clo[se]` は
// 操作中の枠を閉じる（1 枠ならタブ・D199）。2 枠のときの `:q` 系が枠を閉じるかは
// controller が枠の数で決める（core は枠の数を知らない）。
enum class ExWindowCommand : std::uint8_t
{
    only,
    split_horizontal,
    split_vertical,
    new_horizontal,
    new_vertical,
    close
};
} // namespace nenenib::core
