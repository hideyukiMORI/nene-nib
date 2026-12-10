#pragma once

#include "IndentShift.hpp"

namespace nenenib::ui::win32
{
// 通常モードの Tab の鍵が送る字下げの向き（#2250・ADR 0196 の 2026-12-10 の追補）。Tab は深く、
// Shift+Tab は浅く（VS Code の Tab と Shift+Tab）。何をするか（Tab の 1 文字・空白・行を動かす）は
// controller が決める。窓を作らずに試せるよう、引く関数をここに置く（nib_window_tests の
// `--completion`）。
[[nodiscard]] constexpr core::IndentShift tab_indent_shift(bool shifted) noexcept
{
    return shifted ? core::IndentShift::shallower : core::IndentShift::deeper;
}
} // namespace nenenib::ui::win32
