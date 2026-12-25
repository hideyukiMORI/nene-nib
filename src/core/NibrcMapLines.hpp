#pragma once

#include "ExMapRequest.hpp"
#include "NibrcChange.hpp"
#include "OffsetRange.hpp"

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace nenenib::core::detail
{
// 書き直しの 1 か所: 行の番号・ファイルの先頭からの範囲・新しい字。字が無ければ、変えた値を決めて
// いるのに書き直せない行。option の書き直し（NibrcRewrite.cpp）と map の行が同じ形で返す。
using NibrcReplacement = std::tuple<std::size_t, OffsetRange, std::optional<std::string>>;

// `map` 系と `let mapleader` の行の書き直し（#2200 の段 4・D173・D175 の (1)）。モードと左辺ごとに
// 最後に決めている行（errors の行は除く）の、その行が受け持つモードの割り当てが全部同じ新しい
// 割り当てになったときだけ、右辺（と noremap の別が変われば命令の名前）を替える。
[[nodiscard]] std::vector<NibrcReplacement>
nibrc_map_replacements(std::string_view bytes, const std::set<std::size_t> &errors,
                       const NibrcChange &change);

// 要求のモードと左辺の割り当てを決めている行の番号（足す行だけ・無ければ 0）。`:unmap` を断るのに
// 読む（採用案 §3.2）。
[[nodiscard]] std::size_t nibrc_mapping_line_of(std::string_view bytes,
                                                const std::set<std::size_t> &errors,
                                                const ExMapRequest &request);
} // namespace nenenib::core::detail
