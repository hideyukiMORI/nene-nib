#pragma once

#include <string_view>

namespace nenenib::core
{
// 外でも変わっていて未保存の変更があるタブ（ADR 0202 の決定 7・diverged）の題名の前の印。未保存の
// 「● 」と別の形で、色は本文のテーマの warning（renderer が塗る）。印の後の空白 1 つまでが印の幅。
inline constexpr std::string_view tab_outside_mark =
    "\xE2\x96\xB3 "; // U+25B3 WHITE UP-POINTING TRIANGLE
} // namespace nenenib::core
