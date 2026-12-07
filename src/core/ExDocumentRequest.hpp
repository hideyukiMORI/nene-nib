#pragma once

#include "ExDocumentVerb.hpp"
#include "FilePath.hpp"

#include <optional>

namespace nenenib::core
{
// overwrite は `:w! <file>` `:saveas! <file>` の印で、別のパスに既存のファイルがあっても置き換える
// （ADR 0066 の追補・Issue #738）。引数なしの `:w!` `:wq!` `:x!` `:up!` も立て、保存の前の外の
// 変更の問いを飛ばす（ADR 0202 の決定 6 と 2026-12-07 の追補・`saves_current`）。ほかのパスの無い
// 形と `!` の無いときは false。
struct ExDocumentRequest
{
    ExDocumentVerb verb;
    std::optional<FilePath> path;
    bool overwrite;
};
} // namespace nenenib::core
