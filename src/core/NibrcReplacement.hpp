#pragma once

#include "OffsetRange.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace nenenib::core::detail
{
// 書き直しの 1 か所: 行の番号・ファイルの先頭からの範囲・新しい字（無ければ、値を決めているのに
// 書き直せない行）。key は値の鍵、held は読んだ行にあった値、fresh は今度変えた値か（偽は前に
// 書けなかった残り）。option の書き直し（NibrcRewrite.cpp）と map の行が同じ形で返す。
struct NibrcReplacement
{
    std::size_t line;
    OffsetRange range;
    std::optional<std::string> text;
    std::string key;
    std::string held;
    bool fresh;
};
} // namespace nenenib::core::detail
