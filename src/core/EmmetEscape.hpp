#pragma once

#include <string>
#include <string_view>

namespace nenenib::core
{
// 逃がしの印 `\` を外した文字（ADR 0201 の決定 2）。上流の emmet と同じく `\x` は `x` の字で、
// 列の終わりの 1 つだけの `\` は捨てる。読む段（emmet_parsed）は `\x` を残したまま木に置き、番号
// `$` と `{ }` の数えから外す。名前は番号を置いた後（emmet_resolved）、値と文字は書く段
// （emmet_rendered）でこの関数を通る。
[[nodiscard]] std::string emmet_unescaped(std::string_view text);
} // namespace nenenib::core
