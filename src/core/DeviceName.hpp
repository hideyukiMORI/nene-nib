#pragma once

#include <string_view>

namespace nenenib::core
{
// 経路の最後の段 name が Windows の装置の予約名か（CON PRN AUX NUL CONIN$ CONOUT$ と、COM / LPT の
// 後ろに 1 字の数字か上付きの ¹ ² ³）。比べるのは最初の `.` か `:` より前で末尾の空白を落とした
// 部分（Windows は最後の段の末尾の `:` と空白を落として装置に写す・NativePath.cpp）で、ASCII の
// 大小は畳む。`nul.txt` も予約名として数える（Windows のエクスプローラーと同じく断る側）。
// 表はこの 1 つで、リンクの宛先（LinkDestination）とエクスプローラーの名前の検査（EntryName・
// ADR 0204 の決定 4）が読む。
[[nodiscard]] bool device_name(std::string_view name) noexcept;
} // namespace nenenib::core
