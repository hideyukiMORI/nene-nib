#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// キャレットの左の省略記法の始まり（ADR 0201 の決定 4）。before は行頭（か controller が切った窓の
// 頭）からキャレットまでの文字で、答えは before の中の位置。上流の emmet の extract と同じ考えで、
// キャレットから左へ、省略記法に使える文字（ASCII の英数字と `# . * : $ - _ ! @ % ^ + > /`）と、
// 対応の取れた `( )` `[ ]` `{ }`（`[ ]` `{ }` の中はどの文字でも）が続く限り読み、HTML のタグの
// 終わりの `>`（`<div>ul>li` の `>`）で止まる。頭の演算子 `* + > ^` は外す。読めなければ値なし。
[[nodiscard]] std::optional<std::size_t> emmet_abbreviation_start(std::string_view before);
} // namespace nenenib::core
