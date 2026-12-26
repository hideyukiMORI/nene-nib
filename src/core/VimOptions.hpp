#pragma once

#include "TypingSoundMaterial.hpp"
#include "VimOptionRow.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// `:set` の名前の表 vim_option_table を引く 1 本（#2336・ADR 0207）。

// 長い名前か短い名前の行。表に無ければ値なし（`features=` の名前は表に無い）。
[[nodiscard]] std::optional<VimOptionRow> vim_option_named(std::string_view name) noexcept;

// `:set` が名前として知っているか（表の行か `features=` の名前・`no` `inv` は落とさない）。
[[nodiscard]] bool vim_option_known(std::string_view name) noexcept;

// 「〜ですか」の候補に並べる名前（効く物と予約の長い名前と短い名前、真偽の `no` の形、
// `features=` の名前・#2336 の決め）。音の入っていないビルドでは音の名前を並べない（ADR 0211）。
[[nodiscard]] std::vector<std::string>
vim_option_suggestions(TypingSoundMaterial material = TypingSoundMaterial::absent);
} // namespace nenenib::core
