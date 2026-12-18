#pragma once

#include "DisplayForm.hpp"
#include "Language.hpp"
#include "LineEnding.hpp"
#include "TextEncoding.hpp"

namespace nenenib::core
{
// Ex の評価が読む、今の文書の値（#2355・ADR 0207 の 2026-12-18 の追補）。`:set ft?` `ff?` `fenc?`
// `display?` の問いは評価の中でこれから答えるので、`:set ff list` のように問いとほかの設定を 1 行に
// 並べられる。値を置くのは controller の evaluated_ex の 1 か所（ExWindowState.document）。文書を
// 持たない評価（`.nibrc`・候補の判定・試験）は既定値（新しい文書の値）を読む。
struct ExDocumentValues
{
    Language language = Language::plain;
    TextEncoding encoding = TextEncoding::utf8;
    // 保存の改行の形（文書の値 Document.line_ending か、無ければ本文の形）。
    LineEnding line_ending = LineEnding::crlf;
    DisplayForm display = DisplayForm::text;
};
} // namespace nenenib::core
