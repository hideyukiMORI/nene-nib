#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <tuple>

namespace nenenib::core
{
// 値（属性の値・文字）の中の跳び先の印 `${N}` `${N:仮の値}`（上流の Field）。`$` の位置・番号・閉じ
// る `}` の位置。
using EmmetField = std::tuple<std::size_t, std::size_t, std::size_t>;

// mark（`$` の位置）からの跳び先の印。印でなければ値なし。
[[nodiscard]] std::optional<EmmetField> emmet_field_at(std::string_view text, std::size_t mark);
// 逃がしていない最初の跳び先の印。
[[nodiscard]] std::optional<EmmetField> emmet_first_field(std::string_view text);
// from から数えて、入れ子の `{ }` を数えた閉じる `}` の位置（無ければ npos）。逃がした `\{` `\}` は
// 数えない。
[[nodiscard]] std::size_t emmet_closing_brace(std::string_view text, std::size_t from) noexcept;
} // namespace nenenib::core
