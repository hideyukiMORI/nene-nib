#pragma once

#include "CompletionKind.hpp"
#include "CompletionSource.hpp"
#include "OffsetRange.hpp"

#include <string>
#include <vector>

namespace nenenib::application
{
// 補完の面の 1 行の表示値（ADR 0169 の決定 4）。label は候補の名前、detail は右に添える補足（LSP の
// `detail`・訳さない・無ければ空）、source は出どころ、kind は行の頭の種類（ui が
// core::completion_kind_word の短い単語と core::completion_kind_color の色にする・#2337）、hits は
// label
// の中で打った分に当たった字のバイト範囲（core::completion_label_hits・見えている行だけ求める・
// 空は強調しない・#2337）。
struct CompletionRowView
{
    std::string label;
    std::string detail;
    core::CompletionSource source;
    core::CompletionKind kind;
    std::vector<core::OffsetRange> hits;
};
} // namespace nenenib::application
