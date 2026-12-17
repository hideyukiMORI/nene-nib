#pragma once

#include "Language.hpp"

namespace nenenib::core
{
// `:set filetype=<名前>` `:set ft=<名前>`（ADR 0154 の決定 4）。language は選んだ言語で、置くのは
// 文書を持つ controller。`?` の問いは評価が ExWindowState.document
// から答え、要求にしない（#2355）。
struct ExLanguageRequest
{
    Language language;
};
} // namespace nenenib::core
