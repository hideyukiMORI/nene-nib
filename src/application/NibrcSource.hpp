#pragma once

#include "FilePath.hpp"

#include <string>

namespace nenenib::application
{
// 読んだ `.nibrc` の 1 枚（ADR 0206 の決定 2・#2373）。path は見つかった置き場（シンボリックリンク
// ならリンクの経路のまま）、bytes はファイルのバイト列そのまま（BOM・改行を変えない）。
struct NibrcSource
{
    core::FilePath path;
    std::string bytes;
};
} // namespace nenenib::application
