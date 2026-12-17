#pragma once

#include "PointerReach.hpp"
#include "Selection.hpp"
#include "VimMode.hpp"

namespace nenenib::application
{
// 本文のダブルクリック・トリプルクリック・ドラッグ・Shift+クリックが Vim の engine に置く VISUAL
// （#1250・#2188）。selection は VISUAL の選択（caret は含む側の端）、mode は VISUAL の種類。鍵では
// ないので engine は vim_pointer_selected で受け、`.` とマクロの記録に積まない。reach は始めるか
// （押し）伸ばすか（ドラッグと Shift+クリック）。どの値も単独で妥当な公開 aggregate。
struct PointerSelection
{
    core::Selection selection;
    core::VimMode mode;
    PointerReach reach = PointerReach::starts;
};
} // namespace nenenib::application
