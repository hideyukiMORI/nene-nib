#pragma once

#include <cstdint>

namespace nenenib::core
{
// 編集の列の単位（履歴の件の列の形 EditTrace）を当てる・戻すときの、操作中の枠の窓の先頭
// （#2243・#2384 で application から core へ移した）。kept は窓の先頭の行より上で足した・減らした
// 行の数だけ先頭を送り、見ている本文を動かさない（整形と通常モードの列の編集・#2269）。unmoved は
// 先頭の行番号を動かさない（Vim の矩形と Ex の行の命令・Vim の mark_adjust は操作中の窓の topline
// を直さない）。もう 1 つの枠はどちらも編集ごとに写す。
enum class PiecesTop : std::uint8_t
{
    kept,
    unmoved
};
} // namespace nenenib::core
