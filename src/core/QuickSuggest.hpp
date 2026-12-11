#pragma once

#include "ColorSpan.hpp"
#include "Column.hpp"

#include <cstddef>
#include <span>
#include <string_view>

namespace nenenib::core
{
// 名前の打ち始めで補完の面を開く（ADR 0200 の決定 7・段 2・#2257）。語の頭から何字目で要求を出すか
// （Vim の 1 文字の数・vim_character_end）。値はこの 1 か所。
inline constexpr std::size_t quick_suggest_threshold = 1;

// 打ち始めかを見るためにキャレットの手前から読むバイト数。閾値の字数より十分に長く、語の頭が窓の外
// にあれば語は閾値より長い（打ち始めではない）。1 打鍵ごとに行や語の全体を写さない。
inline constexpr std::size_t quick_suggest_window = 64;

// content（正しい UTF-8・キャレットの手前の窓で、キャレットで終わる）の終わりの語が、打った字 typed
// でちょうど閾値の字数に届いたか。語の字の決め方は補完の接頭辞の 1 本（completion_prefix_start）。
// whole は content が本文の頭から始まること（偽なら、窓の頭まで語の字が続く語は閾値より長いと
// 読む）。typed が語の中に収まらない（語の字でない字を含む・空）・語の 1 字目が ASCII の数字（`123`
// では開かない）なら偽。
[[nodiscard]] bool quick_suggest_reached(std::string_view content, bool whole,
                                         std::string_view typed) noexcept;

// 1 行の色の区間 spans（ColorSpan の桁）で、桁 at の字がコメントか文字列の中か（字句器の役割で決め
// る・構文の色の表と同じ判定）。閉じていない引用符（字句器が行末まで error で塗る）も文字列の中と
// 読む。区間の無い所は偽。
[[nodiscard]] bool quick_suggest_quiet(std::span<const ColorSpan> spans, Column at) noexcept;
} // namespace nenenib::core
