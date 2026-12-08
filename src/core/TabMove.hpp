#pragma once

#include "ExTabMove.hpp"

#include <cstddef>
#include <optional>

namespace nenenib::core
{
// `:tabmove` が今のタブを置く帯の位置（0 始まり・#2191）。active は今の位置、tab_count は本数。
// 値なしは Vim の E475（Vim 9.1 の実測・依頼書の報告に写した）。
// - after N: N 番目（1 始まり）のタブの後ろ。N は動かす前に数える（今のタブより右なら 1
// つ詰める）。
//   0 は先頭。N が本数より大きければ失敗。
// - right N / left N: N 個右・左。0 と帯の外は失敗（`+0` `-0` も E475）。
// - last: 末尾。
[[nodiscard]] std::optional<std::size_t> tab_moved_to(const ExTabMove &move, std::size_t active,
                                                      std::size_t tab_count) noexcept;
} // namespace nenenib::core
