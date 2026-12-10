#pragma once

#include "EntryNameProblem.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// 1 つの名前（経路の 1 段）の長さの上限。Windows の名前の上限は UTF-16 で 255 単位。
inline constexpr std::size_t entry_name_limit = 255;

// エクスプローラーで作る・名前を変えるときの新しい名前の検査（ADR 0204 の決定 4）。検査はこの 1 本
// で、使える名前なら値なし。見るのは名前の形だけで、ファイルが在るかは見ない（作る・名前を変える
// ときの OS の答えで決める）。理由が 2 つ以上あるときは EntryNameProblem の並びの先の値。
[[nodiscard]] std::optional<EntryNameProblem> entry_name_problem(std::string_view name) noexcept;
} // namespace nenenib::core
