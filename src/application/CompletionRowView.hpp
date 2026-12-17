#pragma once

#include "CompletionSource.hpp"
#include "OffsetRange.hpp"

#include <string>
#include <vector>

namespace nenenib::application
{
// 補完の面の 1 行の表示値（ADR 0169 の決定 4）。label は候補の名前、detail は右に添える補足（LSP の
// `detail`・訳さない・無ければ空）、source は出どころ（ui が core::completion_source_mark
// の印にする）、matched は打った分が label
// に当たった字のバイト範囲（core::completion_fuzzy_ranges・
// 前から順・当たらなければ空・#2328）。matched を描く道はまだ無い（ADR 0200 の 2026-12-17 の追補の
// 決定 6・描画は面の見た目の案と一緒に足す）。
struct CompletionRowView
{
    std::string label;
    std::string detail;
    core::CompletionSource source;
    std::vector<core::OffsetRange> matched = {};
};
} // namespace nenenib::application
