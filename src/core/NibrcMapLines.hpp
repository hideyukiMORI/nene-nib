#pragma once

#include "ExMapRequest.hpp"
#include "NibrcChange.hpp"
#include "NibrcReplacement.hpp"

#include <cstddef>
#include <set>
#include <string_view>
#include <vector>

namespace nenenib::core::detail
{
// 前に書けなかった残りに key が在り、行の値がそのときの held のままか（変わっていれば、後から変えた
// 方を残して当て直さない・D173）。
[[nodiscard]] bool nibrc_still_pending(const NibrcChange &change, std::string_view key,
                                       std::string_view held);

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
