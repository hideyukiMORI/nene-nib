#pragma once

#include <string>

namespace nenenib::core
{
// `>` で入れる閉じタグ（#2128 の段 2・ADR 0209 の決定 1）。text（`</div>`）をキャレットに入れ、
// キャレットは入れた字の頭（閉じタグの前）に置く。
struct ClosingTagClose
{
    std::string text;
};
} // namespace nenenib::core
