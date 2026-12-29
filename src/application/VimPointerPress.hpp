#pragma once

#include "Offset.hpp"
#include "PaneSide.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace nenenib::application
{
// Vim のモードの本文の押しが覚える物（#2188 のレビュー 1・3）。character は押した点の下の字で、
// その後の動きの錨と「動いたか」の比べる相手。word_origin はダブルクリックで選んだ字（後の
// ドラッグが語の単位で伸ばす起点）。本文の改訂・タブの切り替えの回数・操作中の枠が押したときと
// 違えば、覚えた位置はもう使わない。eaten は VISUAL の次の 1
// キーの待ちに食べられた押し（#2501）で、 次の押しまでの動きは選択を伸ばさない。
struct VimPointerPress
{
    core::Offset character;
    std::optional<core::Offset> word_origin;
    std::size_t revision;
    std::uint64_t tab_switches;
    core::PaneSide side;
    bool eaten = false;
};
} // namespace nenenib::application
