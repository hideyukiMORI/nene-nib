#pragma once

#include <cstdint>

namespace nenenib::application
{
// window.v1 の読み書きの失敗（ADR 0199 の決定 2）。どれも起動と終了を止めない（読めなければ
// 初期値で開き、書けなければ何も出さずに閉じる）。
enum class WindowPlacementFailure : std::uint8_t
{
    location_unavailable,
    unreadable,
    too_large,
    malformed,
    unsupported_version,
    unwritable
};
} // namespace nenenib::application
