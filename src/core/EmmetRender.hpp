#pragma once

#include "EmmetExpansion.hpp"
#include "EmmetFailure.hpp"
#include "EmmetNode.hpp"
#include "EmmetRequest.hpp"

#include <cstddef>
#include <expected>

namespace nenenib::core
{
// 展開した本文のバイト数の上限（1 MiB・ADR 0201 の決定 1）。書く段が書きながら数え、越えたら残りの
// 節を書かずに too_large で断る。解く段の前にも emmet_output_floor がこの値を越えれば断る
// （`p{4,000 字}*9999` の 40 MB の写しを作ってから断らない）。
inline constexpr std::size_t emmet_output_limit = std::size_t{1} << 20U;

// 読んだ木（emmet_parsed の答え）を展開すると必ず書かれるバイト数の下限。文字 `{ }` のうち跳び先・
// 番号・逃がしで消えたり変わったりし得る字（`\` `$` `{` `}` `:` と数字）を除いた字の数に回数を掛けて
// 足す（組の文字・属性・タグは数えない）。実際の本文より大きくならないので、これで断る列は書く段でも
// 断られる。emmet_output_limit + 1 で頭打ち。
[[nodiscard]] std::size_t emmet_output_floor(const EmmetNode &parsed) noexcept;

// 解いた木（emmet_resolved の答え）を本文に書く（ADR 0201 の決定 3・5）。改行と字下げの決まりは
// 上流の emmet 2.4.11 の HTML の書き方（行内の要素は同じ行・3 つ以上続く行内の要素は行を分ける・
// `html` の子は字下げしない・空の `body` は中に空の行を置く）と同じ。request の abbreviation は
// 読まない。本文が emmet_output_limit を越えれば too_large。
[[nodiscard]] std::expected<EmmetExpansion, EmmetFailure> emmet_rendered(const EmmetNode &root,
                                                                         const EmmetRequest &request);
} // namespace nenenib::core
