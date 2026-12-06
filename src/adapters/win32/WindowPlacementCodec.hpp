#pragma once

#include "WindowMemory.hpp"
#include "WindowPlacementFailure.hpp"

#include <cstddef>
#include <expected>
#include <string>
#include <string_view>

namespace nenenib::adapters::win32
{
// window.v1 の上限（ADR 0199 の決定 2）。越えたものは読まずに全体を拒む。
inline constexpr std::size_t maximum_window_placement_bytes = 1024U;

// 形式（UTF-8・書きは LF・読みは CRLF と BOM も受ける・鍵は閉じる）:
//   version=1
//   restore=on|off
//   placed=yes|no
//   x=<十進> y=<十進> width=<十進> height=<十進> dpi=<十進> maximized=yes|no  ← placed=yes
//   のときだけ
//                                                                                （1 行 1 鍵）
// 未知の版・未知の鍵・重複・欠落・範囲外（core::window_placement_valid）は全体を拒む。
[[nodiscard]] std::expected<application::WindowMemory, application::WindowPlacementFailure>
decode_window_memory(std::string_view bytes);
[[nodiscard]] std::string encode_window_memory(const application::WindowMemory &memory);
} // namespace nenenib::adapters::win32
