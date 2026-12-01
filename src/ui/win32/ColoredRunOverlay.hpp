#pragma once
#include "ColoredRun.hpp"

#include <algorithm>
#include <cstddef>
#include <d2d1.h>
#include <dwrite.h>
#include <iterator>
#include <span>
#include <vector>

namespace nenenib::ui::win32
{
// 本文の色の区間に上の区間を重ねる（ADR 0193 の決定 11・#2093）。base は構文の色の区間、
// over は括弧の色分けの 1 字の区間で、どちらも描く layout の UTF-16 の範囲で前から順に
// 重ならない。over の範囲は over の色（括弧の色は構文の色より上）、base の残りは base の
// 色で、返す列も前から順に重ならない（字形 run を切る道 glyph_pieces と tint_runs が
// そのまま読む）。どちらにも入らない所は本文の色のまま。base と over の長さの和に比例する
// 1 回の歩き。

[[nodiscard]] inline UINT32 run_end(const ColoredRun &run) noexcept
{
    return run.range.startPosition + run.range.length;
}

// base の 1 区間 run から over[first..] の重なる所を抜いた残りを pieces の後ろへ足す。
inline void cut_run(const ColoredRun &run, std::span<const ColoredRun> over, std::size_t first,
                    std::vector<ColoredRun> &pieces)
{
    UINT32 cursor = run.range.startPosition;
    const UINT32 stop = run_end(run);
    for (std::size_t index = first; index < over.size() && over[index].range.startPosition < stop;
         ++index)
    {
        const UINT32 begin = std::max(cursor, over[index].range.startPosition);
        if (begin > cursor)
        {
            pieces.push_back(ColoredRun{DWRITE_TEXT_RANGE{cursor, begin - cursor}, run.color});
        }
        cursor = std::max(cursor, std::min(stop, run_end(over[index])));
    }
    if (stop > cursor)
    {
        pieces.push_back(ColoredRun{DWRITE_TEXT_RANGE{cursor, stop - cursor}, run.color});
    }
}

[[nodiscard]] inline std::vector<ColoredRun> overlaid_runs(std::span<const ColoredRun> base,
                                                           std::span<const ColoredRun> over)
{
    std::vector<ColoredRun> pieces;
    pieces.reserve(base.size() + over.size());
    std::size_t first = 0;
    for (const auto &run : base)
    {
        while (first < over.size() && run_end(over[first]) <= run.range.startPosition)
        {
            ++first;
        }
        cut_run(run, over, first, pieces);
    }
    std::vector<ColoredRun> merged;
    merged.reserve(pieces.size() + over.size());
    std::ranges::merge(pieces, over, std::back_inserter(merged),
                       [](const ColoredRun &left, const ColoredRun &right) noexcept
                       { return left.range.startPosition < right.range.startPosition; });
    return merged;
}
} // namespace nenenib::ui::win32
