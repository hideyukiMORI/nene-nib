#pragma once

#include "ExAddress.hpp"
#include "ExAddressKind.hpp"

#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
// Ex の行の範囲（ADR 0168 の決定 1・ADR 0022 の追補 #1526）。番地の列で、`%` は `1,$` の 2 つ。
// 使うのは後ろの 2 つ（1 つなら同じ行・Vim の do_one_cmd）。本文を知らないので行に解くのは
// engine（vim_ex_lines）。値は単独で妥当なので公開 aggregate（CPP-003）。
struct ExRange
{
    std::vector<ExAddress> addresses;
};

// 行の先の範囲と、その長さ（バイト）。番地を `,` `;` で区切って続けて読む（空の番地も Vim と同じに
// 許し、キャレットの行になる）。番地の前・足しの前・区切りの前の空白と Tab は Vim の
// get_address と同じく読み飛ばす（`:1 2d` は 3 行目・`:1 ,3d`・#2019）。範囲が無ければ長さ 0。
// 検索の番地（`/pat/` `?pat?` `\/` `\?` `\&`・#2084）のパターンの中の字は、
// 区切りにも命令にもならない。Ex の行の範囲を読むのはこの 1 本で、
// 命令を切り出す長さ（ExResult の ranged_command）もここから取る。
[[nodiscard]] std::pair<ExRange, std::size_t> parsed_ex_range(std::string_view text);

// 範囲が本文を歩いて解く番地を持つか（検索と `;`・#2084 #2343）。行でない種類では、断るために
// 歩くマークも数える。
// 偽なら番地は互いに独立で、engine は状態を変えずに行へ解く。
[[nodiscard]] bool ex_range_walks(const ExRange &range,
                                  ExAddressKind kind = ExAddressKind::lines) noexcept;

// text の先頭の検索の番地の字の長さ（区切りとパターンと閉じる区切り・`\/` は 2・足しは数えない）。
// 検索でなければ 0。
[[nodiscard]] std::size_t ex_address_search_length(std::string_view text) noexcept;
} // namespace nenenib::core
