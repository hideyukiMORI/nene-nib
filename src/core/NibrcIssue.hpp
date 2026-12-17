#pragma once

#include "DiagnosticSeverity.hpp"
#include "NibrcProblem.hpp"
#include "OffsetRange.hpp"

#include <cstddef>

namespace nenenib::core
{
// `.nibrc` の行つきの問題（ADR 0206 の決定 6・#2326）。line は 1 から数える行の番号（ファイル全体の
// 問題は 0）、range は波線を引くファイルの先頭からのバイトの範囲。
struct NibrcIssue
{
    std::size_t line;
    OffsetRange range;
    DiagnosticSeverity severity;
    NibrcProblem problem;
};
} // namespace nenenib::core
