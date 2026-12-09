#pragma once

#include <cstdint>

namespace nenenib::ui::win32
{
// 次の描き直しを積んだ理由（ADR 0203 の 2026-12-09 の追補の決定 2・#2205）。窓が無効化のたびに
// 積み、WM_PAINT で 1 回読んで other に戻す。積んだ全部が動きの合図（CaretMotionTick）のときだけ
// motion_signal で、ほかの意図・寸法・DPI・作り直し・OS が起こした描き直しは other。値が増えたら
// frame_backdrop_wanted の比べを見直す。
enum class RepaintCause : std::uint8_t
{
    motion_signal,
    other,
};
} // namespace nenenib::ui::win32
