#pragma once

#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "TypingSoundCue.hpp"
#include "TypingSoundKind.hpp"
#include "VimKey.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace nenenib::core
{
// タイプライターの音の純関数（ADR 0211・#2249）。時計と乱数を読まない（ARC-007）。

// 種類と、それを選ぶ機能の行（決定 6・設定の鍵を足さない）。1
// 番目の種類は名前を持たない（どの種類の 名前も無ければ 1 番目）。設定の面の選ぶ欄もこの順に並ぶ。
inline constexpr std::array<std::pair<TypingSoundKind, std::optional<EditorFeature>>, 3>
    typing_sound_kinds{{{TypingSoundKind::portable, std::nullopt},
                        {TypingSoundKind::office, EditorFeature::typewriter_office},
                        {TypingSoundKind::electric, EditorFeature::typewriter_electric}}};
static_assert(std::to_underlying(TypingSoundKind::electric) + 1U == typing_sound_kinds.size(),
              "typing_sound_kinds has one row per TypingSoundKind");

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

// 押しっぱなしの打鍵と消しの音の間（ms・D191）。繰り返しが約 33 ms の PC では 2 回に 1 回になる。
inline constexpr std::uint32_t held_typing_sound_gap = 50;
// 押しっぱなしの繰り返しのキーが、時刻 pressed_at に合図を出してよいか。打鍵と消しは、前に打鍵か
// 消しの合図を出したキーの時刻 sounded_at から held_typing_sound_gap 以上たっていれば出す（まだ
// 出していなければ出す）。改行は出さない。時刻は 32 bit で巡る ms なので、符号なしの差で比べる。
[[nodiscard]] bool held_typing_sound_due(TypingSoundCue cue, std::uint32_t pressed_at,
                                         std::optional<std::uint32_t> sounded_at) noexcept;

// Vim の INSERT で打った鍵が、本文を変えたら鳴らす合図（決定 4）。字と Tab は key、Enter と `<NL>`
// は line_break、Backspace・Delete・`Ctrl-w`・`Ctrl-u` は erase。ほかの鍵（動くだけの鍵・字下げの
// `Ctrl-t` `Ctrl-d`・補完・レジスタ）は値なし。
[[nodiscard]] std::optional<TypingSoundCue> vim_typing_cue(const VimKey &key) noexcept;
} // namespace nenenib::core
