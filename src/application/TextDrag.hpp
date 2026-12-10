#pragma once

#include "AutosaveId.hpp"
#include "OffsetRange.hpp"
#include "TextCaret.hpp"
#include "TextDragPhase.hpp"
#include "TextDropKind.hpp"

#include <cstddef>
#include <optional>

namespace nenenib::application
{
// 文字の掴みの状態（#2186 の段 1）。grabbed は押したときの選択の区間、press は押した点の
// キャレット（掴まずに離したときに置く所）。document と revision は押したときのアクティブな文書と
// 本文の改訂番号で、どちらかが変わった掴みは落とさない。drop は今の落とす位置（掴んだ後で、操作中の
// 枠の上にあるときだけ）、kind は今の Ctrl の状態。公開 aggregate（CPP-003）。
struct TextDrag
{
    TextDragPhase phase;
    core::OffsetRange grabbed;
    core::TextCaret press;
    AutosaveId document;
    std::size_t revision;
    std::optional<core::TextCaret> drop;
    core::TextDropKind kind;
};
} // namespace nenenib::application
