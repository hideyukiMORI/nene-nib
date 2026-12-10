#pragma once

#include <cstdint>

namespace nenenib::application
{
// 文字の掴みの段（#2186 の段 1）。held は選択の上で押しただけ（まだ掴んでいない・離せば今の
// クリック）、dragging は OS のドラッグの距離を越えて掴んだ後。
enum class TextDragPhase : std::uint8_t
{
    held,
    dragging
};
} // namespace nenenib::application
