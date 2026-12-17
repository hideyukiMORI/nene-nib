#pragma once

#include <cstdint>

namespace nenenib::application
{
// 押しの VISUAL が始めるか伸ばすか（#2188）。starts はダブルクリック・トリプルクリックの押しで
// vim_pointer_selected（前が VISUAL なら前の選択を覚えて置き直し、INSERT は離れる・#1250）。
// extends はドラッグと Shift+クリックで vim_pointer_extended（VISUAL の間は今の VISUAL の端を
// 動かし、INSERT からは `Ctrl-o` と同じ印を立てて「挿入の VISUAL」に入る）。
enum class PointerReach : std::uint8_t
{
    starts,
    extends
};
} // namespace nenenib::application
