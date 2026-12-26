#pragma once

#include <cstdint>

namespace nenenib::application
{
// 押した鍵が、押しっぱなしの自動の繰り返しか（WM_KEYDOWN の前の状態のビット）。Zen を出る数え
// （ADR 0208 の決定 7）は繰り返しの Esc だけを、タイプライターの音（ADR 0211 の決定 4）は繰り返しの
// 全部を間引く。
enum class KeyPress : std::uint8_t
{
    first,
    repeated,
    repeated_escape
};
} // namespace nenenib::application
