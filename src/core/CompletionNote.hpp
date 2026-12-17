#pragma once

#include "CompletionFaceLayout.hpp"
#include "CompletionNoteLayout.hpp"
#include "LayoutRect.hpp"

#include <cstdint>
#include <optional>

namespace nenenib::core
{
// 補完の面の説明の欄の寸法（DIP・#2337・D176 の (1) の絵）。幅は補足つきの面と同じ 360、面との
// 空き 8、上下の内側の空き 12・左右 14、説明の文の 1 行の高さ 20。高さは面の行の数に縛らず中身に
// 合わせ、上限 240（bounds の中まで）。右に置くのは最小の幅 200
// が入るとき。最小の高さは内側の空きと 1 行。
inline constexpr std::int32_t completion_note_width_dips = 360;
inline constexpr std::int32_t completion_note_least_width_dips = 200;
inline constexpr std::int32_t completion_note_gap_dips = 8;
inline constexpr std::int32_t completion_note_padding_x_dips = 14;
inline constexpr std::int32_t completion_note_padding_y_dips = 12;
inline constexpr std::int32_t completion_note_line_dips = 20;
inline constexpr std::int32_t completion_note_height_dips = 240;
// 署名と説明の間の区切り（上下の空き 8・線 1）。
inline constexpr std::int32_t completion_note_rule_gap_dips = 8;

// 欄の置き場（純関数）。面 face の右に最小の幅が bounds の中に入れば右（幅は最大 360・高さは
// 上限 240 まで）、入らなければ面のキャレットと反対の側（面がキャレットの下なら
// 下・上なら上）に面と同じ左端（bounds の中へ寄せる）で、そこにも最小の幅と最小の高さが入らなければ
// 値なし（出さない）。どの置き場もキャレットの行に掛からない（面がキャレットの上なら欄は上へ伸びる）。
[[nodiscard]] std::optional<CompletionNoteLayout>
completion_note_layout(const CompletionFaceLayout &face, const LayoutRect &bounds) noexcept;

// 中身の高さ content（物理画素・内側の空きを除く）に合わせた欄の矩形。area の高さで切り、最小の
// 高さより低くしない（面が 1〜2 行でも説明の行が読める）。描画と窓の当たりがこの矩形を読む。
[[nodiscard]] LayoutRect completion_note_panel(const CompletionNoteLayout &layout,
                                               std::int32_t content) noexcept;

// 欄の矩形 panel の内側（文字を置く矩形）。
[[nodiscard]] LayoutRect completion_note_inner(const LayoutRect &panel, std::uint32_t dpi) noexcept;
} // namespace nenenib::core
