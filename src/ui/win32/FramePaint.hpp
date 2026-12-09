#pragma once

#include <cstdint>
#include <utility>

namespace nenenib::ui::win32
{
// 1 回の描き直しの描き方（ADR 0203 の 2026-12-09 の追補・#2205）。whole は今の道で窓の全部を描く。
// over_backdrop は演出の無い窓の絵の写し（FrameBackdrop）を描く先へ写し、演出とその上の札・面を
// 重ねる。renderer の prepare_frame が決め、窓が render にそのまま渡す（既定値なし）。
enum class FramePaint : std::uint8_t
{
    whole,
    over_backdrop,
};

// 窓の全部を描くか（本文の文字組みの保持の frame を回すか・写しを使う frame は保持に触らない）。
[[nodiscard]] constexpr bool paints_whole(FramePaint paint) noexcept
{
    switch (paint)
    {
    case FramePaint::whole:
        return true;
    case FramePaint::over_backdrop:
        return false;
    }
    std::unreachable();
}
} // namespace nenenib::ui::win32
