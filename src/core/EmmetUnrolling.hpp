#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace nenenib::core
{
// 回数を書いた祖先の 1 つ。今の番号（0 から）・回数の数・数を書いていない `*`（暗黙の回数）か（上流
// の repeater の value・count・implicit）。
using EmmetRound = std::tuple<std::size_t, std::size_t, bool>;

// 回数を広げている途中の値（ADR 0201 の決定 2・2026-12-25 の追補）。上流の ConvertState
// と同じ欄で、 lines は包む本文の行（空なら包まない）、filled
// は空白だけの行を除いた行（暗黙の回数で回す行）、 rounds
// は回数を書いた祖先の並び（外から内へ）、inserted は `$#` か暗黙の回数で包む文字をもう置い
// たか、used は包む文字を 1 度でも引いたか、inserted_bytes は置いた包む文字の合計（上限で断る）、
// count は広げた節の数。EmmetResolve.cpp だけが使う。
struct EmmetUnrolling
{
    std::span<const std::string> lines;
    std::vector<std::string_view> filled;
    std::vector<EmmetRound> rounds;
    bool inserted = false;
    bool used = false;
    std::size_t inserted_bytes = 0;
    std::size_t count = 0;
};
} // namespace nenenib::core
