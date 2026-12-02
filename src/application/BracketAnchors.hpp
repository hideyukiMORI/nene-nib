#pragma once

#include <cstddef>
#include <optional>

namespace nenenib::application
{
// 覚えの行の行頭の括弧の深さ（ADR 0193 の決定 11 の 2026-12-01 の追補・#2093）。深さは錨
// （core::bracket_anchor）から 0 で数えた値で、depth は錨 anchor から、next は次の錨
// anchor + core::bracket_anchor_step から数えた値（その錨の行をまだ通っていなければ値なし）。
// 下へ送って次の錨に移ったら next を depth として続けるので、覚えの鎖を使っても深さは見えて
// いる最初の行と本文だけで決まる。公開 aggregate（CPP-003）。
struct BracketAnchors
{
    std::size_t anchor = 1;
    std::optional<std::size_t> depth = std::nullopt;
    std::optional<std::size_t> next = std::nullopt;
};
} // namespace nenenib::application
