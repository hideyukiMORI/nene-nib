#pragma once

#include <windows.h>

#include <optional>

namespace nenenib::ui::win32
{
// 起動の窓を活性化せずに見せ、最初の frame の後に前へ出す（ADR 0013 の追補 2026-12-16・#895）。
// 判定は純関数に置き、窓は OS から読んだ値を渡して答えに従うだけ。

// 最初の ShowWindow の命令。最大化は SW_SHOWMAXIMIZED のまま（活性化しない最大化の命令が無い）。
// 起こし手が STARTUPINFO で通常の表示（SW_SHOWNORMAL・SW_SHOW・SW_SHOWDEFAULT）以外を名指し
// していれば、今日どおり SW_SHOW を渡して OS にその値へ読み替えさせる（最小化・最大化・
// 活性化しない表示の名指しを変えない）。それ以外は SW_SHOWNOACTIVATE。
// requested は STARTF_USESHOWWINDOW が立っているときの wShowWindow（無ければ空）。
[[nodiscard]] int first_show_command(bool maximized, std::optional<WORD> requested) noexcept;

// 最初の frame の後に SetForegroundWindow を呼ぶか。この起動で活性化せずに見せた窓だけ真。
// 許すかは OS の前面化の判定に任せる（前面の窓での条件は付けない。起動元がすぐ消える形で前へ
// 出なくなった・ADR 0013 の追補 2026-12-16 の 5）。
[[nodiscard]] bool activates_after_first_frame(int shown) noexcept;
} // namespace nenenib::ui::win32
