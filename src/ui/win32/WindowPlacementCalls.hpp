#pragma once

#include "FittedWindow.hpp"
#include "ScreenArea.hpp"
#include "WindowFit.hpp"
#include "WindowPlacement.hpp"

#include <windows.h>

#include <optional>
#include <vector>

namespace nenenib::ui::win32
{
// 窓の位置と大きさの OS の読み（ADR 0199 の決定 5・7）。窓の系の状態なので ui/win32 に置く
// （ARC-007 の「adapters だけ」は時刻・乱数・ロケール・環境・プロセス状態）。

// 画面ごとの作業領域と DPI（EnumDisplayMonitors・GetMonitorInfoW・GetDpiForMonitor）。起動で
// 窓を作る前に 1 回だけ呼ぶ。DPI が読めない画面は 96 として扱う。
[[nodiscard]] std::vector<core::ScreenArea> screen_areas();

// 閉じていく窓の通常時の位置と大きさ（決定 7）。通常は GetWindowRect、最大化・最小化のときは
// GetWindowPlacement の rcNormalPosition（作業領域の座標なので、その画面の rcWork と rcMonitor
// の差を足して画面座標へ直す）。最小化のまま閉じたら最小化の前が最大化だったか
// （WPF_RESTORETOMAXIMIZED）を写す。DPI は GetDpiForWindow。読めなければ空。
[[nodiscard]] std::optional<core::WindowPlacement> window_placement_of(HWND window);

// 判定の答えが「記録どおり」ならその値。
[[nodiscard]] std::optional<core::FittedWindow> fitted_window(const core::WindowFit &fit) noexcept;
// 最大化で見せるか（どちらの答えも記録の最大化を引き継ぐ）。
[[nodiscard]] bool shown_maximized(const core::WindowFit &fit) noexcept;
} // namespace nenenib::ui::win32
