#pragma once

#include "ExRange.hpp"
#include "FilePath.hpp"

#include <optional>

namespace nenenib::core
{
// `:[line]r[ead] {file}` の 1 命令（#2320・#2193 の段 3）。evaluate_ex
// が字面だけを読んだ値で、range は範囲の字面（空なら今の行・0 は 1 行目の上・Vim の
// EX_ZEROR）、path は打ったファイル名 （ex_document_path の答え・解いて絶対のパスにするのは
// controller）。ファイルを読んで復号するのは controller で、行を入れるのは engine の
// vim_lines_read。どの値も単独で妥当なので公開 aggregate （CPP-003）。
struct ExReadRequest
{
    std::optional<ExRange> range;
    FilePath path;
};
} // namespace nenenib::core
