#pragma once

#include "ExTabMove.hpp"
#include "ExTabVerb.hpp"
#include "FilePath.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace nenenib::core
{
// Ex のタブの命令と引数（ADR 0057 の決定 4 と #2191 の追補）。number は `:tabnext N`
// `:tabprevious N` `:bprevious N` の N で、ほかの命令では空。範囲の外かどうかは本数を知っている
// controller が tab_destination で決める。path は `:tabedit {file}` `:tabnew {file}` のファイル
// （controller が解いて open_document で開く）。forced は `:tabonly!` `:bdelete!` の `!`。move は
// `:tabmove` の読めた引数で、読めない引数（`:tabmove x`）は値なしのまま argument に打った字を残し、
// controller が Vim の E475 で断る（文言に引数を添える）。
struct ExTabRequest
{
    ExTabVerb verb;
    std::optional<std::size_t> number;
    std::optional<FilePath> path = std::nullopt;
    bool forced = false;
    std::optional<ExTabMove> move = std::nullopt;
    std::string argument = {};
};
} // namespace nenenib::core
