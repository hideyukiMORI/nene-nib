#pragma once

#include "ExDocumentVerb.hpp"
#include "FilePath.hpp"

#include <optional>

namespace nenenib::core
{
// overwrite は `:w! <file>` `:saveas! <file>` の印で、別のパスに既存のファイルがあっても置き換える
// （ADR 0066 の追補・Issue #738）。引数なしの `:w!` も立て、保存の前の外の変更の問いを飛ばす
// （ADR 0202 の決定 6）。ほかのパスの無い形と `!` の無いときは false。
struct ExDocumentRequest
{
    ExDocumentVerb verb;
    std::optional<FilePath> path;
    bool overwrite;
};
} // namespace nenenib::core
