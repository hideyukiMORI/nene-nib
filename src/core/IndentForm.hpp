#pragma once

#include <cstdint>

namespace nenenib::core
{
// F1 の操作「字下げを空白にする」「字下げを Tab にする」の行き先の形（#2231・ADR 0196 の
// 2026-12-09 の追補）。spaces は見た目の桁を保つ空白、tabs は字下げの幅で割った段の Tab と余りの
// 空白。閉じた enum なので、形が増えたら作り直しの switch が落ちる（CPP-002）。
enum class IndentForm : std::uint8_t
{
    spaces,
    tabs
};
} // namespace nenenib::core
