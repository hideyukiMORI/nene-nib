#pragma once

#include <cstddef>
#include <cstdint>

namespace nenenib::ui::win32
{
// 帯のタブの押しの覚え（ADR 0056 の 2026-12-22 の追補・#2437）。origin は押す前の帯の位置（Esc で
// 戻す先）、at は掴んだタブの今の帯の位置、press_x は押した点の横位置、x は最後に見た点の横位置
// （帯の端の外で送り続けるタイマーが読む）、dragging はしきい値（SM_CXDRAG）を越えてドラッグが
// 始まったか。窓だけが持つ見た目に出ない値なので application の状態にしない（決定 9 の押しの覚えと
// 同じ）。どの欄も単独で妥当な値なので公開 aggregate（CPP-003）。
struct TabGrab
{
    std::size_t origin;
    std::size_t at;
    std::int32_t press_x;
    std::int32_t x;
    bool dragging;
};
} // namespace nenenib::ui::win32
