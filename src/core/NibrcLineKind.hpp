#pragma once

#include <cstdint>

namespace nenenib::core
{
// `.nibrc` の 1 行の種類（ADR 0206 の決定 4・#2326）。空の行（空白だけの行も）と、行の頭（空白の
// 後）の `"` のコメントは飛ばす。行の頭の `#` はコメントの書き間違いとして誤りにする（`"` だけに
// 固定する・D175）。ほかは Ex の行として評価する。
enum class NibrcLineKind : std::uint8_t
{
    blank,
    comment,
    hash_comment,
    command
};
} // namespace nenenib::core
