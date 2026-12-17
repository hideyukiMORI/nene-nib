#pragma once

#include <cstdint>

namespace nenenib::core
{
// Zen の状態（ADR 0208 の決定 1）。application の EditorController が 1 つ持ち、frame に写す。
// 設定にもセッションにも保存しない（起動はいつも off）。値を足したら落ちた switch を直す
// （CPP-002）。
enum class ZenMode : std::uint8_t
{
    off,
    on
};
} // namespace nenenib::core
