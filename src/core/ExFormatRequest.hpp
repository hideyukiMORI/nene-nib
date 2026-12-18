#pragma once

#include "DocumentFormat.hpp"
#include "DocumentFormatKind.hpp"

namespace nenenib::core
{
// `:set fileencoding=<名前>` `:set fenc=<名前>` `:set fileformat=<名前>` `:set ff=<名前>`（ADR 0010
// の追補 #1049 の決定 2 の (b)）。chosen は選んだ値で、置くのは文書を持つ controller。`?` の問いは
// 評価が ExWindowState.document から答え、要求にしない（#2355）。
struct ExFormatRequest
{
    DocumentFormatKind kind;
    DocumentFormat chosen;
};
} // namespace nenenib::core
