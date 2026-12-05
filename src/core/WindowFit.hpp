#pragma once

#include "DefaultWindow.hpp"
#include "FittedWindow.hpp"
#include "ScreenArea.hpp"
#include "WindowPlacement.hpp"

#include <optional>
#include <span>
#include <variant>

namespace nenenib::core
{
// 起動で窓をどこに作るか（ADR 0199 の決定 4）。2 つだけで、読む所は std::visit。
using WindowFit = std::variant<FittedWindow, DefaultWindow>;

// 記録の欄が形として妥当か（座標は ±1,000,000、大きさは 1〜100,000 px、DPI は 24〜2,400）。
// window.v1 の codec と window_fit が同じ 1 本を読む。
[[nodiscard]] bool window_placement_valid(const WindowPlacement &placement) noexcept;

// 記録と画面の列から、記録どおりに置くか初期値に戻すかを決める唯一の判定。寄せ直しはしない。
// 初期値: 記録なし（未記録・覚えない）/ 欄が妥当でない / 大きさをその画面の DPI に比で合わせて、
// 最小の大きさ（minimum_window）以上で作業領域に収まり、かつ上端の帯（title_bar_band_height）が
// 縦に作業領域へ入って横に 160 DIP 以上重なる画面が 1 つも無い。帯をつかめる範囲のはみ出しは
// そのまま戻す。整数演算だけ（std::lround を呼ばない）。
[[nodiscard]] WindowFit window_fit(const std::optional<WindowPlacement> &recorded,
                                   std::span<const ScreenArea> screens) noexcept;
} // namespace nenenib::core
