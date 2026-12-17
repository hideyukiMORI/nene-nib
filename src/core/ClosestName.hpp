#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace nenenib::core
{
// 「〜ですか」の候補の距離の上限（ADR 0206 の決定 6・#2326）。
inline constexpr std::size_t closest_name_distance = 2;

// 打った字にいちばん近い名前（#2326）。距離はバイトの編集の距離（足す・消す・置き換えるが 1）で、
// closest_name_distance 以下のものだけ。同じ距離なら names の順の先。打った字と同じ名前は候補に
// しない（知らない名前を問う口なので）。どれも遠ければ値なし。返す string_view は names
// の要素を指す。
[[nodiscard]] std::optional<std::string_view> closest_name(std::string_view typed,
                                                           std::span<const std::string_view> names);
} // namespace nenenib::core
