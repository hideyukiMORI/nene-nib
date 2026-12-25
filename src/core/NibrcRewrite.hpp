#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <string>

namespace nenenib::core
{
// `.nibrc` の行の書き直しの答え（ADR 0206 の決定 8・#2200 の段 4）。bytes
// は書き直した本文（書き直す 行が無ければ元のまま）。rewritten は書き直した最初の行の番号、kept
// は今度変えた値を決めているのに 書き直せない最初の行の番号（`.nibrc`
// に書き方が無い値・行が受け持つモードの一部だけを変えた map・長さの上限）、fresh
// は書き直した行のうち今度変えた値の最初の行（前の残りの当て直しだけなら 0・知らせを 1
// 回にする）で、どれも無ければ 0。pending は書き直した値の鍵と、読んだ行にあった値:
// 置けなかったときに NibrcChange::pending へ写す。
struct NibrcRewrite
{
    std::string bytes;
    std::size_t rewritten = 0;
    std::size_t kept = 0;
    std::size_t fresh = 0;
    std::map<std::string, std::string, std::less<>> pending{};
};
} // namespace nenenib::core
