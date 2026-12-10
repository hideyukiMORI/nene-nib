#pragma once

#include "DefaultWindow.hpp"
#include "FittedWindow.hpp"
#include "LayoutRect.hpp"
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
// 例外は最大化の記録だけ（2026-12-06 の追補）: 大きさが収まらなくても帯が掛かる画面があれば、
// その画面で最大化する（通常時の矩形はその画面の default_window_bounds）。無ければ初期値で最大化。
// 置ける画面が 2 つ以上あれば（拡大率の違う画面をまたいだ窓）、DPI が記録の DPI と同じ画面を
// 先に採り（2 つ以上なら記録の矩形が最も広く重なる画面）、無ければ記録の矩形が最も広く重なる
// 画面。広さが同じなら列の順で先（#2207）。最大化の例外の画面も同じ選び方。
[[nodiscard]] WindowFit window_fit(const std::optional<WindowPlacement> &recorded,
                                   std::span<const ScreenArea> screens) noexcept;

// 全画面表示をやめるときの戻り先（#2234・ADR 0199 の 2026-12-10 の追補の決定 4）。entered は入る前
// の置き方（window_placement_of・通常時の矩形と最大化か）、screens は今の画面の列、current は今
// 窓の居る画面。起動と同じ window_fit の規則で、入る前の置き方がそのまま置けるなら空（入る前の
// 矩形へそのまま戻す）。置けなければ置き直す先: window_fit が別の画面へ寄せた矩形か、それも無ければ
// current の既定の矩形（default_window_bounds）。どちらも最大化は入る前の値を引き継ぐ。入る前の
// モニターが外れた・解像度が下がった後に、窓が画面の外へ戻らないための 1 本。
[[nodiscard]] std::optional<FittedWindow> fullscreen_return(const WindowPlacement &entered,
                                                            std::span<const ScreenArea> screens,
                                                            const ScreenArea &current) noexcept;

// 今日の既定の窓（640 × 360 DIP を画面の DPI に合わせ、作業領域の中央・作業領域より大きければ
// 左上を作業領域の左上に揃える）。初期値の窓を置く ui と、最大化の記録の例外が同じ 1 本を読む。
[[nodiscard]] LayoutRect default_window_bounds(const ScreenArea &screen) noexcept;
} // namespace nenenib::core
