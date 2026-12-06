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
// 節を書かずに too_large で断る（`p{4,000 字}*9999` の 40 MB を作ってから断らない）。
inline constexpr std::size_t emmet_output_limit = std::size_t{1} << 20U;

// 解いた木（emmet_resolved の答え）を本文に書く（ADR 0201 の決定 3・5）。改行と字下げの決まりは
// 上流の emmet 2.4.11 の HTML の書き方（行内の要素は同じ行・3 つ以上続く行内の要素は行を分ける・
// `html` の子は字下げしない・空の `body` は中に空の行を置く）と同じ。request の abbreviation は
// 読まない。本文が emmet_output_limit を越えれば too_large。
[[nodiscard]] std::expected<EmmetExpansion, EmmetFailure> emmet_rendered(const EmmetNode &root,
                                                                         const EmmetRequest &request);
} // namespace nenenib::core
