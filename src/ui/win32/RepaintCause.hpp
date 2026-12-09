#pragma once

#include <cstdint>
#include <optional>
#include <utility>

namespace nenenib::ui::win32
{
// 次の描き直しを積んだ理由（ADR 0203 の 2026-12-09 の追補の決定 2・#2205）。窓が無効化のたびに
// 積み（merged_cause）、WM_PAINT で 1
// 回読んで空に戻す。積んだ全部が動きの合図（CaretMotionTick）のときだけ motion_signal
// で、ほかの意図・寸法・DPI・作り直し・OS が起こした描き直しは other。値が増えたら
// frame_backdrop_wanted の比べを見直す。
enum class RepaintCause : std::uint8_t
{
    motion_signal,
    other,
};

// 前の WM_PAINT から積んだ理由 held に、新しく積む理由を合わせる（#2205 のレビュー m2）。1 つでも
// other なら other で、積んだ全部が motion_signal のときだけ motion_signal。held が無ければ（前の
// WM_PAINT の後で最初の積み）新しい理由のまま。無効化の要求の成否には依らない。
[[nodiscard]] constexpr RepaintCause merged_cause(std::optional<RepaintCause> held,
                                                  RepaintCause incoming) noexcept
{
    if (!held.has_value())
    {
        return incoming;
    }
    switch (held.value())
    {
    case RepaintCause::motion_signal:
        return incoming;
    case RepaintCause::other:
        return RepaintCause::other;
    }
    std::unreachable();
}
} // namespace nenenib::ui::win32
