#pragma once

#include <string>

namespace nenenib::core
{
// `</` で補う名前（#2128 の段 2・ADR 0209 の決定 1）。text（`div>`・後ろに `>` が在れば
// `div` だけ）をキャレットに入れ、キャレットは入れた字の終わりに置く。
struct ClosingTagName
{
    std::string text;
};
} // namespace nenenib::core
