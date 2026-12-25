#pragma once

#include "LayoutRect.hpp"
#include "VimKeysColumns.hpp"
#include "VimKeysLayout.hpp"
#include "VimKeysLayoutRequest.hpp"
#include "VimKeysPart.hpp"

#include <cstddef>
#include <cstdint>

namespace nenenib::core
{
// 行の字の上下の余白（DIP）。
inline constexpr std::int32_t vim_keys_row_padding_dips = 5;

// 中身の幅。key_width は鍵の列の字のいちばん広い幅（物理画素）で、列は text の 1/3 より広げない。
[[nodiscard]] VimKeysColumns vim_keys_columns(const LayoutRect &area, std::uint32_t dpi,
                                              std::int32_t key_width) noexcept;

// 面の配置（ADR 0210 の決定 6）。カードは帯の中央で、帯に収まらない高さなら帯の高さまで縮め、
// ×とボタンは残して表を送れるようにする。ボタンは横に並び、並ばない幅なら縦に積む。
[[nodiscard]] VimKeysLayout vim_keys_layout(const VimKeysLayoutRequest &request) noexcept;

// 表の行 row（header か rows の 1 つ）の column 列目（0 鍵・1 Vim・2 Windows）の字の箱。
[[nodiscard]] LayoutRect vim_keys_cell(const VimKeysLayout &layout, const LayoutRect &row,
                                       std::size_t column) noexcept;

// 点の下の部品。
[[nodiscard]] VimKeysPart vim_keys_hit(const VimKeysLayout &layout, std::int32_t x,
                                       std::int32_t y) noexcept;

// from から lines 行（負は上）送った送り。0 と scroll_limit の間に収める。
[[nodiscard]] std::int32_t vim_keys_scrolled(const VimKeysLayout &layout, std::int32_t from,
                                             std::int32_t lines) noexcept;
// clip の高さの 1 画面ぶん送った送り（PageUp / PageDown）。
[[nodiscard]] std::int32_t vim_keys_paged(const VimKeysLayout &layout, std::int32_t from,
                                          bool down) noexcept;
} // namespace nenenib::core
