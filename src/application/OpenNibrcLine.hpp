#pragma once

#include <cstddef>

namespace nenenib::application
{
// 設定の面の `.nibrc:12` の札を押した（ADR 0206 の段 4 の追補・D176 の (3)）。面を閉じて（変えた
// 設定はここで書く）、札を読んだ `.nibrc` を開き、行 line へキャレットを置く。使う人の操作。
struct OpenNibrcLine
{
    std::size_t line;
};
} // namespace nenenib::application
