#pragma once

#include "EditorSettings.hpp"
#include "TypingSoundCue.hpp"
#include "TypingSoundKind.hpp"
#include "VimKey.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace nenenib::core
{
// タイプライターの音の純関数（ADR 0211・#2249 の段 S1）。時計と乱数を読まない（ARC-007）。

// `features=` の名前（決定 6・設定の鍵を足さない）。音のスイッチと、2 番目からの種類。
// 1 番目の種類は名前を持たない（どの種類の名前も無ければ 1 番目）。
// 製品に音を鳴らす実装が無い間（段 S2 まで）は機能の表 feature_costs に載せない（設定の画面と
// `:set` に出さない）。
inline constexpr std::string_view typewriter_name = "typewriter";
inline constexpr std::array<std::pair<TypingSoundKind, std::string_view>, 3>
    typing_sound_kind_names{{{TypingSoundKind::portable, ""},
                             {TypingSoundKind::office, "typewriter_office"},
                             {TypingSoundKind::electric, "typewriter_electric"}}};
static_assert(std::to_underlying(TypingSoundKind::electric) + 1U == typing_sound_kind_names.size(),
              "typing_sound_kind_names has one row per TypingSoundKind");

// 選んでいる種類（オン・オフは見ない）。2 つ以上の名前が書いてあれば表の順で先の種類。
[[nodiscard]] TypingSoundKind typewriter_kind_of(const EditorSettings &settings) noexcept;
// 鳴らす種類。オフ（既定）なら値なし。
[[nodiscard]] std::optional<TypingSoundKind>
typewriter_sound_of(const EditorSettings &settings) noexcept;
// オン・オフを置いた設定。選んでいる種類は変えない。
[[nodiscard]] EditorSettings typewriter_switched(EditorSettings settings, bool on);
// 種類を 1 つ選んだ設定。ほかの種類の名前は消す。オン・オフは変えない。
[[nodiscard]] EditorSettings typewriter_kind_chosen(EditorSettings settings, TypingSoundKind kind);

// 合図の種類ごとの音の数（決定 5）。打鍵は同じ音が続かないよう 4 つ、消しと改行は 1 つ。
[[nodiscard]] std::uint8_t typing_sound_variants(TypingSoundCue cue) noexcept;
// serial 番目に鳴らす音の番号。serial の整数の混ぜ（mixed32）で選び、直前に鳴らした番号 last と同じ
// なら次の番号へずらす。
[[nodiscard]] std::uint8_t typing_sound_variant(TypingSoundCue cue, std::uint32_t serial,
                                                std::optional<std::uint8_t> last) noexcept;

// Vim の INSERT で打った鍵が、本文を変えたら鳴らす合図（決定 4）。字と Tab は key、Enter と `<NL>`
// は line_break、Backspace・Delete・`Ctrl-w`・`Ctrl-u` は erase。ほかの鍵（動くだけの鍵・字下げの
// `Ctrl-t` `Ctrl-d`・補完・レジスタ）は値なし。
[[nodiscard]] std::optional<TypingSoundCue> vim_typing_cue(const VimKey &key) noexcept;
} // namespace nenenib::core
