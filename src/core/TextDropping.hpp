#pragma once

#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "TextDrop.hpp"
#include "TextDropKind.hpp"

#include <optional>
#include <string_view>

namespace nenenib::core
{
// 掴んだ文字を落とす編集（#2186 の段 1・純関数）。grabbed は掴んだ選択の区間、moved はその区間の
// 本文のバイト列（grabbed の長さと同じ）、drop は落とす位置（今の本文の上のキャレットの境目）。
// 区間の中か端（始まり・終わりを含む）へ落とすなら何も変えない（値なし）。空の区間も値なし。
// 移動は区間を消して drop へ入れ、複写は drop へ入れるだけ。落とした後は入れた文字を選ぶ。
[[nodiscard]] std::optional<TextDrop> text_dropped(OffsetRange grabbed, std::string_view moved,
                                                   Offset drop, TextDropKind kind);
} // namespace nenenib::core
