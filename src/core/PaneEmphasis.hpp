#pragma once

#include "LayoutRect.hpp"
#include "PaneEmphasisRequest.hpp"
#include "PaneSide.hpp"

#include <cstdint>
#include <optional>

namespace nenenib::core
{
// 分割したときに操作中の枠を見分ける印（ADR 0148 の 2026-12-10 の追補・#2233・採用案の案 C
// 「線 ＋ 薄く」）。線は操作中の枠の帯の上端に accent で引き、幕は受け身の本文の枠の帯
// （行番号の欄を含む）に background を veil_alpha（0〜255）で重ねる。
// line と veil は印を描く枠の側で、値なしは描かない。veil が値なしなら veil_alpha は 0。
// 公開 aggregate（CPP-003）。
struct PaneEmphasis
{
    std::optional<PaneSide> line;
    std::optional<PaneSide> veil;
    std::uint8_t veil_alpha = 0;
};

// 試用で変えられる 2 つの値はここだけ（決定 1）。線の太さ（DIP）と幕の濃さ（255 分の 64 = 25%）。
inline constexpr std::int32_t pane_line_dips = 2;
inline constexpr std::uint8_t pane_veil_alpha = 64;

// 何を描くかを決める 1 本（決定 1〜3）。1 枠（layout が none）と全面のプレビューは最初の比較で
// 「何も描かない」を返す（分割していない窓の描く道に仕事を足さない）。線は本文に焦点が在るときだけ
// 操作中の側に、幕はもう 1 つの枠が本文のときだけ（プレビューの枠には掛けない）その側に、焦点を
// 問わず掛ける。
[[nodiscard]] PaneEmphasis pane_emphasis(const PaneEmphasisRequest &request) noexcept;

// 線の矩形（決定 2）。枠の帯 band の上端から太さ pane_line_dips を物理画素に丸めた分（最低 1）。
// 帯より高くしない。
[[nodiscard]] LayoutRect pane_line_rect(const LayoutRect &band, std::uint32_t dpi) noexcept;
} // namespace nenenib::core
