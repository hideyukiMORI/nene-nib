#pragma once

#include "LexState.hpp"

#include <cstddef>
#include <optional>

namespace nenenib::application
{
// 見えている行を上から歩くときに次の行へ渡す値（ADR 0156 の決定 8・ADR 0193 の
// 決定 11・#2093）。lex は構文の色の字句の状態（字句器を持たない言語・
// `:syntax off` では値なし）、depth は括弧の色分けの深さ
// （`features=bracketcolors` がオフでは値なし）。どちらも値なしなら何もしない。
// 公開 aggregate（CPP-003）。
struct LineWalk
{
    std::optional<core::LexState> lex = std::nullopt;
    std::optional<std::size_t> depth = std::nullopt;
};
} // namespace nenenib::application
