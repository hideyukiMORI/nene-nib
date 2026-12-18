#pragma once

#include <cstdint>

namespace nenenib::application
{
// 編集の列の単位（FormattedUnit）を当てる・戻すときの、操作中の枠の窓の先頭（#2243）。kept は
// 窓の先頭の行より上で足した・減らした行の数だけ先頭を送り、見ている本文を動かさない（整形と
// 通常モードの列の編集・#2269）。unmoved は先頭の行番号を動かさない（Vim の矩形と Ex の行の命令・
// Vim の mark_adjust は操作中の窓の topline を直さない）。もう 1 つの枠はどちらも編集ごとに写す。
enum class PiecesTop : std::uint8_t
{
    kept,
    unmoved
};
} // namespace nenenib::application
