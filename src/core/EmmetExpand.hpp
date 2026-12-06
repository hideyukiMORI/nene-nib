#pragma once

#include "EmmetExpansion.hpp"
#include "EmmetFailure.hpp"
#include "EmmetRequest.hpp"

#include <cstddef>
#include <expected>

namespace nenenib::core
{
// 省略記法のバイト数の上限（ADR 0201 の決定 1）。controller はキャレットの左のこの長さの窓だけを読
// む。
inline constexpr std::size_t emmet_abbreviation_limit = 4096;

// Emmet の省略記法を展開した本文と最初の跳び先（ADR 0201 の決定 1）。入口はこの 1 本で、読む
// （emmet_parsed）・解く（emmet_resolved）・書く（emmet_rendered）の順に流し、読んだ木の出力の下限
// （emmet_output_floor）が emmet_output_limit を越えれば解く前に断る。時刻・OS・スレッド・
// ロケールに触れない純関数。出力は上流の emmet 2.4.11 の expand と同じ（段 1 の記法の範囲で・試験が
// 上流の出力を期待値に縛る）。
[[nodiscard]] std::expected<EmmetExpansion, EmmetFailure>
emmet_expanded(const EmmetRequest &request);
} // namespace nenenib::core
